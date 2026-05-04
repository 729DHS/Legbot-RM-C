#!/usr/bin/env python3
"""Joint motor encoder calibration: map motor positions to physical height."""

import struct
import subprocess
import re
import time
import os
import json
import math


ELF = os.path.expanduser("~/桌面/Projects/Legbot-RM-C/build-joint-test/zephyr/zephyr.elf")
OPENOCD_CFG = "interface/cmsis-dap.cfg"
TARGET_CFG = "target/stm32f4x.cfg"

MOTOR_ADDRS = {
    1: {"pos": 0x20000064, "vel": 0x20000068},
    2: {"pos": 0x2000007C, "vel": 0x20000080},
    3: {"pos": 0x20000094, "vel": 0x20000098},
    4: {"pos": 0x200000AC, "vel": 0x200000B0},
}


def read_motors():
    """Read all 4 motor positions via OpenOCD. Returns dict or None."""
    cmds = ["init", "halt"]
    for m in MOTOR_ADDRS.values():
        cmds.append("mdw 0x{:08x} 1".format(m["pos"]))
        cmds.append("mdw 0x{:08x} 1".format(m["vel"]))
    cmds.append("resume")
    cmds.append("exit")

    cmd_str = " -c ".join('"' + c + '"' for c in cmds)
    full_cmd = (
        "openocd -f {} -f {} -c ".format(OPENOCD_CFG, TARGET_CFG) + cmd_str
    )

    try:
        result = subprocess.run(
            full_cmd, shell=True, capture_output=True, text=True, timeout=15
        )
        output = result.stdout + result.stderr
    except subprocess.TimeoutExpired:
        print("OpenOCD timeout")
        return None

    hex_pattern = re.findall(r"0x[0-9a-fA-F]+: ([0-9a-fA-F]+)", output)
    if len(hex_pattern) < 8:
        print("Parse error, got {} hex values".format(len(hex_pattern)))
        return None

    values = {}
    for i, m_id in enumerate([1, 2, 3, 4]):
        pos_hex = hex_pattern[i * 2]
        vel_hex = hex_pattern[i * 2 + 1]
        pos_val = struct.unpack("<f", struct.pack("<I", int(pos_hex, 16)))[0]
        vel_val = struct.unpack("<f", struct.pack("<I", int(vel_hex, 16)))[0]
        values[m_id] = {"pos_rad": pos_val, "pos_deg": pos_val * 57.2958,
                         "vel_radps": vel_val}

    return values


def live_display():
    """Continuously read and display motor positions."""
    print("\n实时编码器数据 (Ctrl+C 停止)")
    print("{:>10s} {:>10s} {:>10s} {:>10s}".format(
        "M1(deg)", "M2(deg)", "M3(deg)", "M4(deg)"))
    try:
        while True:
            data = read_motors()
            if data:
                print("\r{:>10.1f} {:>10.1f} {:>10.1f} {:>10.1f}  ".format(
                    data[1]["pos_deg"], data[2]["pos_deg"],
                    data[3]["pos_deg"], data[4]["pos_deg"]),
                    end="", flush=True)
            time.sleep(0.3)
    except KeyboardInterrupt:
        print("\n停止。")


def collect_samples():
    """Collect (height, motor_positions) samples for calibration."""
    samples = []
    print("\n" + "=" * 60)
    print("关节电机标定采样")
    print("=" * 60)
    print("操作步骤:")
    print("  1. 手动把机器人调到一个确定的高度")
    print("  2. 用尺子测量并输入该高度 (mm)")
    print("  3. 系统自动读取此刻电机编码器位置")
    print("  4. 重复 5-10 次覆盖整个高度范围")
    print("  5. 输入 'done' 结束采样\n")

    while True:
        h_input = input("当前高度 (mm, 'done' 结束, 'live' 实时查看): ").strip()
        if h_input.lower() == "done":
            break
        if h_input.lower() == "live":
            live_display()
            continue
        try:
            height_mm = float(h_input)
        except ValueError:
            print("  无效输入")
            continue

        data = read_motors()
        if data is None:
            print("  读取失败，重试...")
            continue

        sample = {
            "height_mm": height_mm,
            "motors": {str(m): round(data[m]["pos_rad"], 6) for m in [1, 2, 3, 4]},
        }
        samples.append(sample)
        print("  [OK] h={:.1f}mm  M1={:.3f} M2={:.3f} M3={:.3f} M4={:.3f} rad".format(
            height_mm, data[1]["pos_rad"], data[2]["pos_rad"],
            data[3]["pos_rad"], data[4]["pos_rad"]))
        print("       M1={:.1f} M2={:.1f} M3={:.1f} M4={:.1f} deg".format(
            data[1]["pos_deg"], data[2]["pos_deg"],
            data[3]["pos_deg"], data[4]["pos_deg"]))

    return samples


def linear_regression(x, y):
    """Simple linear regression: y = a*x + b. Returns (a, b, r2)."""
    n = len(x)
    if n < 2:
        return 0, 0, 0
    sx = sum(x)
    sy = sum(y)
    sxy = sum(xi * yi for xi, yi in zip(x, y))
    sx2 = sum(xi * xi for xi in x)
    denom = n * sx2 - sx * sx
    if abs(denom) < 1e-12:
        return 0, 0, 0
    a = (n * sxy - sx * sy) / denom
    b = (sy - a * sx) / n
    # R²
    y_mean = sy / n
    ss_res = sum((yi - (a * xi + b)) ** 2 for xi, yi in zip(x, y))
    ss_tot = sum((yi - y_mean) ** 2 for yi in y)
    r2 = 1 - ss_res / ss_tot if ss_tot > 1e-12 else 0
    return a, b, r2


def multi_linear_regression(X, y):
    """Multi-variable linear regression: y = c0*X0 + c1*X1 + ... + cn*Xn + b.
    Returns [c0, c1, ..., cn, b].
    Uses normal equation: (X^T X)^-1 X^T y.
    """
    n_samples = len(y)
    n_vars = len(X[0])
    # Augment X with column of 1s for intercept
    A = [[X[i][j] for j in range(n_vars)] + [1.0] for i in range(n_samples)]

    # Solve A^T * A * coeffs = A^T * y using Gaussian elimination
    n_coeffs = n_vars + 1
    # Build normal matrix
    M = [[0.0] * (n_coeffs + 1) for _ in range(n_coeffs)]
    for i in range(n_coeffs):
        for j in range(n_coeffs):
            s = sum(A[k][i] * A[k][j] for k in range(n_samples))
            M[i][j] = s
        s = sum(A[k][i] * y[k] for k in range(n_samples))
        M[i][n_coeffs] = s

    # Gaussian elimination with partial pivoting
    for col in range(n_coeffs):
        # Find pivot
        pivot_row = max(range(col, n_coeffs), key=lambda r: abs(M[r][col]))
        if abs(M[pivot_row][col]) < 1e-12:
            continue
        M[col], M[pivot_row] = M[pivot_row], M[col]
        # Eliminate
        for row in range(col + 1, n_coeffs):
            factor = M[row][col] / M[col][col]
            for j in range(col, n_coeffs + 1):
                M[row][j] -= factor * M[col][j]

    # Back substitution
    coeffs = [0.0] * n_coeffs
    for i in range(n_coeffs - 1, -1, -1):
        s = M[i][n_coeffs]
        for j in range(i + 1, n_coeffs):
            s -= M[i][j] * coeffs[j]
        if abs(M[i][i]) > 1e-12:
            coeffs[i] = s / M[i][i]

    return coeffs


def fit_mapping(samples):
    """Fit polynomial: height = f(motor_positions)."""
    if len(samples) < 3:
        print("至少需要3组采样数据")
        return None

    heights = [s["height_mm"] for s in samples]

    # 1D linear fit per motor
    fits = {}
    for m_id in [1, 2, 3, 4]:
        positions = [s["motors"][str(m_id)] for s in samples]
        a, b, r2 = linear_regression(positions, heights)
        fits[str(m_id)] = {"a": round(a, 4), "b": round(b, 4), "r2": round(r2, 6)}

    # Multi-variable linear fit
    X = [[s["motors"][str(m)] for m in [1, 2, 3, 4]] for s in samples]
    coeffs_multi = multi_linear_regression(X, heights)

    return {"single": fits, "multi": [round(c, 4) for c in coeffs_multi]}


def print_results(samples, fit):
    """Print calibration results."""
    print("\n" + "=" * 60)
    print("标定结果")
    print("=" * 60)

    print("\n原始采样数据:")
    print("{:>10s} {:>12s} {:>12s} {:>12s} {:>12s}".format(
        "H(mm)", "M1(rad)", "M2(rad)", "M3(rad)", "M4(rad)"))
    for s in samples:
        print("{:>10.1f} {:>12.4f} {:>12.4f} {:>12.4f} {:>12.4f}".format(
            s["height_mm"], s["motors"]["1"], s["motors"]["2"],
            s["motors"]["3"], s["motors"]["4"]))

    print("\n各电机单变量线性拟合 (height = a*pos + b):")
    print("{:>6s} {:>10s} {:>10s} {:>10s}".format("Motor", "a", "b", "R^2"))
    best_motor = None
    best_r2 = -1
    for m_id in ["1", "2", "3", "4"]:
        f = fit["single"][m_id]
        print("  M{:1s}  {:>10.2f} {:>10.2f} {:>10.6f}".format(
            m_id, f["a"], f["b"], f["r2"]))
        if f["r2"] > best_r2:
            best_r2 = f["r2"]
            best_motor = m_id

    print("\n多元线性拟合:")
    coeffs = fit["multi"]
    print("  H = {:.2f}*M1 + {:.2f}*M2 + {:.2f}*M3 + {:.2f}*M4 + {:.2f}".format(
        coeffs[0], coeffs[1], coeffs[2], coeffs[3], coeffs[4]))

    # Target height
    h_min = min(s["height_mm"] for s in samples)
    h_max = max(s["height_mm"] for s in samples)
    print("\n采样高度范围: {:.1f} ~ {:.1f} mm".format(h_min, h_max))
    print("最佳相关电机: M{} (R^2={:.6f})".format(best_motor, best_r2))

    try:
        target = float(input("\n选择目标站立高度 (mm): ").strip())
    except (ValueError, EOFError):
        print("跳过目标高度计算")
        return

    print("\n=== 目标高度 {:.1f}mm 对应的电机位置 ===".format(target))

    # Method 1: best single fit inverse
    f = fit["single"][best_motor]
    target_pos = (target - f["b"]) / f["a"]
    print("方法1 (最佳单变量 M{}): {:.3f} rad ({:.1f} deg)".format(
        best_motor, target_pos, target_pos * 57.2958))

    # Method 2: all motors using individual fits
    print("方法2 (各电机独立反推):")
    for m_id in ["1", "2", "3", "4"]:
        f = fit["single"][m_id]
        if abs(f["a"]) > 0.001:
            tp = (target - f["b"]) / f["a"]
            print("  M{}: {:.3f} rad ({:.1f} deg)".format(m_id, tp, tp * 57.2958))


def main():
    if "--live" in os.sys.argv:
        live_display()
        return

    samples = collect_samples()
    if len(samples) < 3:
        print("数据不足 (需要 >=3 组)")
        return

    fit = fit_mapping(samples)
    if fit is None:
        return

    print_results(samples, fit)

    out_file = os.path.expanduser(
        "~/桌面/Projects/Legbot-RM-C/tools/calibration_data.json")
    with open(out_file, "w") as f:
        json.dump({
            "samples": samples,
            "fit_single": fit["single"],
            "fit_multi": fit["multi"],
        }, f, indent=2)
    print("\n数据已保存: {}".format(out_file))


if __name__ == "__main__":
    main()
