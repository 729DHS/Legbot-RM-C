#!/usr/bin/env python3
"""
Encoder calibration: dynamic read + point-by-point sampling.
Manually move joints, snap encoder values at each height.
"""

import struct
import subprocess
import re
import sys
import os
import json
import time
import select


ELFFILE = os.path.expanduser(
    "~/桌面/Projects/Legbot-RM-C/build-joint-test/zephyr/zephyr.elf")

# g_dm4310.motor[i] addresses for joint_test firmware (g_dm4310 @ 0x20000000)
# motor[0] @ 0x20000058, motor[1] @ 0x20000070, etc.
MOTOR_ADDR = {
    1: 0x20000064,  2: 0x2000007C,
    3: 0x20000094,  4: 0x200000AC,
}


def oc_read(*addrs):
    """Read 32-bit words from memory via OpenOCD. Returns list of ints."""
    cmds = ["init", "halt"]
    for a in addrs:
        cmds.append("mdw 0x{:08x} 1".format(a))
    cmds.extend(["resume", "exit"])

    cmd = "openocd -f interface/cmsis-dap.cfg -f target/stm32f4x.cfg -c " \
          + " -c ".join('"' + c + '"' for c in cmds)

    try:
        r = subprocess.run(cmd, shell=True, capture_output=True,
                           text=True, timeout=12)
        out = r.stdout + r.stderr
    except subprocess.TimeoutExpired:
        return None

    hex_vals = re.findall(r"0x[0-9a-fA-F]+: ([0-9a-fA-F]+)", out)
    if len(hex_vals) < len(addrs):
        return None
    return [int(v, 16) for v in hex_vals]


def read_positions():
    """Read all 4 motor position floats. Returns [pos1_rad, ...] or None."""
    vals = oc_read(*[MOTOR_ADDR[m] for m in [1, 2, 3, 4]])
    if vals is None:
        return None
    return [struct.unpack("<f", struct.pack("<I", v))[0] for v in vals]


def fmt_pos(rad):
    return "{:+.4f}rad {:+.1f}deg".format(rad, rad * 57.2958)


def calib_session():
    """Main calibration: dynamic display + point-by-point snapshots."""
    samples = []

    print("=" * 55)
    print("  关节编码器标定 — 动态读取 + 逐点采样")
    print("=" * 55)
    print()
    print("操作方式:")
    print("  手动摇动关节 → 观察实时编码器变化")
    print("  → 调到目标高度并测量 → 输入高度值采样")
    print("  → 重复覆盖全范围 → 输入 'fit' 拟合")
    print()
    print("命令:  <高度mm>  采样当前点")
    print("       fit       拟合并计算目标")
    print("       list      查看已采样点")
    print("       del       删除最后一个采样点")
    print("       quit      退出")
    print()

    # Continuous display loop with command input
    while True:
        # Read encoders
        pos = read_positions()
        if pos is None:
            print("[读取失败]")
            time.sleep(0.5)
            continue

        # Display live values
        line = " | ".join("M{}: {}".format(i + 1, fmt_pos(pos[i]))
                          for i in range(4))
        sys.stdout.write("\r  " + line + "   ")
        sys.stdout.flush()

        # Check for keyboard input (non-blocking)
        if select.select([sys.stdin], [], [], 0.3)[0]:
            cmd = sys.stdin.readline().strip()

            if cmd.lower() == "quit":
                break
            elif cmd.lower() == "fit":
                if len(samples) < 3:
                    print("\n[需要至少3个采样点]")
                else:
                    do_fit(samples)
                print("\n继续采样 (输入高度mm / quit):")
            elif cmd.lower() == "list":
                print()
                print("已采样点:")
                print("  {:>6s} {:>12s} {:>12s} {:>12s} {:>12s}".format(
                    "H(mm)", "M1(rad)", "M2(rad)", "M3(rad)", "M4(rad)"))
                for s in samples:
                    print("  {:>6.1f} {:>12.4f} {:>12.4f} {:>12.4f} {:>12.4f}".format(
                        s["h"], s["m1"], s["m2"], s["m3"], s["m4"]))
                print()
            elif cmd.lower() == "del":
                if samples:
                    removed = samples.pop()
                    print("\n  已删除: h={:.1f}mm".format(removed["h"]))
                else:
                    print("\n  [无采样点]")
            else:
                try:
                    h = float(cmd)
                except ValueError:
                    print("\n  [无效命令: {}]".format(cmd))
                    continue

                sample = {"h": h, "m1": round(pos[0], 6),
                          "m2": round(pos[1], 6),
                          "m3": round(pos[2], 6),
                          "m4": round(pos[3], 6)}
                samples.append(sample)
                sys.stdout.write(
                    "\r  [OK] #{:d} h={:.1f}mm  ".format(len(samples), h)
                    + " | ".join("M{}: {:.1f}deg".format(
                        i + 1, pos[i] * 57.2958) for i in range(4))
                    + "          \n")
                sys.stdout.flush()

    # Save on exit
    if samples:
        save_path = os.path.expanduser(
            "~/桌面/Projects/Legbot-RM-C/tools/calibration_data.json")
        with open(save_path, "w") as f:
            json.dump({"samples": samples}, f, indent=2)
        print("\n已保存 {} 个采样点到 {}".format(len(samples), save_path))


def do_fit(samples):
    """Fit mapping functions and compute target height motor positions."""
    print("\n" + "=" * 55)
    print("  拟合分析")
    print("=" * 55)

    heights = [s["h"] for s in samples]

    # Single-variable linear regression for each motor
    fits = {}
    best_m, best_r2 = None, -1
    for mi, motor_key in enumerate(["m1", "m2", "m3", "m4"]):
        xs = [s[motor_key] for s in samples]
        n = len(xs)
        sx, sy, sxy, sx2 = sum(xs), sum(heights), sum(
            x * y for x, y in zip(xs, heights)), sum(x * x for x in xs)
        denom = n * sx2 - sx * sx
        a = (n * sxy - sx * sy) / denom if abs(denom) > 1e-12 else 0
        b = (sy - a * sx) / n
        y_mean = sy / n
        ss_res = sum((yi - (a * xi + b)) ** 2 for xi, yi in zip(xs, heights))
        ss_tot = sum((yi - y_mean) ** 2 for yi in heights)
        r2 = 1 - ss_res / ss_tot if ss_tot > 1e-12 else 0
        fits[motor_key] = {"a": a, "b": b, "r2": r2}
        if r2 > best_r2:
            best_r2, best_m = r2, motor_key

    # Print fits
    print("\n单变量线性拟合  H = a * pos + b:")
    print("  {:>6s} {:>10s} {:>10s} {:>10s}".format("Motor", "a", "b", "R²"))
    for mk, f in fits.items():
        marker = " <" if mk == best_m else ""
        print("  {:>6s} {:>10.2f} {:>10.2f} {:>10.6f}{}".format(
            mk.upper(), f["a"], f["b"], f["r2"], marker))

    # Multi-variable fit
    X = [[s["m1"], s["m2"], s["m3"], s["m4"], 1.0] for s in samples]
    nv, ns = 5, len(samples)
    # Normal equation: (X^T X) c = X^T y
    M = [[sum(X[k][i] * X[k][j] for k in range(ns)) for j in range(nv)] + [
        sum(X[k][i] * heights[k] for k in range(ns))] for i in range(nv)]
    # Gaussian elimination
    for col in range(nv):
        pivot = max(range(col, nv), key=lambda r: abs(M[r][col]))
        M[col], M[pivot] = M[pivot], M[col]
        for row in range(col + 1, nv):
            f = M[row][col] / M[col][col] if abs(M[col][col]) > 1e-12 else 0
            for j in range(col, nv + 1):
                M[row][j] -= f * M[col][j]
    coeffs = [0.0] * nv
    for i in range(nv - 1, -1, -1):
        s = M[i][nv]
        for j in range(i + 1, nv):
            s -= M[i][j] * coeffs[j]
        coeffs[i] = s / M[i][i] if abs(M[i][i]) > 1e-12 else 0

    print("\n多元线性拟合:")
    print("  H = {:.2f}*M1 + {:.2f}*M2 + {:.2f}*M3 + {:.2f}*M4 + {:.2f}".format(
        coeffs[0], coeffs[1], coeffs[2], coeffs[3], coeffs[4]))

    # Target height
    h_min, h_max = min(heights), max(heights)
    print("\n采样范围: {:.1f} ~ {:.1f} mm".format(h_min, h_max))
    try:
        target = float(input("目标站立高度 (mm): ").strip())
    except (ValueError, EOFError):
        return

    print("\n目标高度 {:.1f}mm 对应电机位置:".format(target))
    print("  方法1 — 最佳单变量 ({}):".format(best_m.upper()))
    f = fits[best_m]
    tp = (target - f["b"]) / f["a"] if abs(f["a"]) > 0.001 else 0
    print("    pos = {:.4f} rad = {:.1f} deg".format(tp, tp * 57.2958))

    print("  方法2 — 各电机独立反推:")
    for mk in ["m1", "m2", "m3", "m4"]:
        f = fits[mk]
        if abs(f["a"]) > 0.001:
            tp = (target - f["b"]) / f["a"]
            print("    {}: {:.4f} rad ({:.1f} deg)".format(
                mk.upper(), tp, tp * 57.2958))
        else:
            print("    {}: 斜率接近零，无法反推".format(mk.upper()))

    # Save
    save_path = os.path.expanduser(
        "~/桌面/Projects/Legbot-RM-C/tools/calibration_data.json")
    data = {
        "samples": samples,
        "fit_single": {mk: {"a": round(f["a"], 4),
                             "b": round(f["b"], 4),
                             "r2": round(f["r2"], 6)}
                        for mk, f in fits.items()},
        "fit_multi": [round(c, 4) for c in coeffs],
    }
    with open(save_path, "w") as f:
        json.dump(data, f, indent=2)
    print("\n拟合结果已保存: {}".format(save_path))


if __name__ == "__main__":
    calib_session()
