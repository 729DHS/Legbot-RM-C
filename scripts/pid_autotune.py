#!/usr/bin/env python3
"""
Balance robot PID auto-tuner v2 — focuses on eliminating wheel oscillation.
Detects: pitch instability AND wheel speed/current oscillation separately.
Tunes: pitch PID, speed PID, position PID, and M3508 inner PID.
"""

import socket
import struct
import time
import sys
import math

OPENOCD_HOST = "localhost"
OPENOCD_PORT = 4444

# --- Memory addresses ---
# g_balance_ctrl (0x200004A0)
ADDR_PITCH_TARGET_DEG   = 0x200004E8
ADDR_PITCH_ERROR_DEG    = 0x200004EC
ADDR_PITCH_RATE_ERR_DPS = 0x200004F4
ADDR_BALANCE_SPEED_RPM  = 0x200004F8
ADDR_AVG_SPEED_RPM      = 0x200004D0
ADDR_SPEED_TARGET_RPM   = 0x200004E4
ADDR_LEFT_SPEED_RPM     = 0x20000504
ADDR_RIGHT_SPEED_RPM    = 0x20000508
ADDR_POS_SPEED_RPM      = 0x200004E0   # offset 64
ADDR_RC_SPEED_RPM       = 0x200004D8   # offset 56

ADDR_PITCH_KP           = 0x20000544
ADDR_PITCH_KI           = 0x20000548
ADDR_PITCH_KD           = 0x2000054C
ADDR_SPEED_KP           = 0x20000528
ADDR_SPEED_KI           = 0x2000052C
ADDR_SPEED_OLIMIT       = 0x20000540   # speed_pid.output_limit (offset 136+20)
ADDR_POS_KP             = 0x2000050C
ADDR_POS_OLIMIT         = 0x20000524   # pos_pid.output_limit (offset 108+20)

# g_balance_pose (0x20000444)
ADDR_PITCH_DEG          = 0x20000488
ADDR_PITCH_RATE_DPS     = 0x2000048C

# g_rm_m3508 speed_pid[0]
ADDR_M3508_PID0_KP      = 0x200008B4
ADDR_M3508_PID0_KI      = 0x200008B8
ADDR_M3508_PID0_KD      = 0x200008BC
ADDR_M3508_PID0_CURRCMD = 0x200008D2
ADDR_M3508_PID0_MEASRPM = 0x200008D0
ADDR_M3508_PID0_TGTRPM  = 0x200008CE

# g_rm_m3508 speed_pid[1]
ADDR_M3508_PID1_KP      = 0x200008D8
ADDR_M3508_PID1_KI      = 0x200008DC
ADDR_M3508_PID1_KD      = 0x200008E0
ADDR_M3508_PID1_CURRCMD = 0x200008F6
ADDR_M3508_PID1_MEASRPM = 0x200008F4

# g_chassis_base (0x200003D8)
ADDR_BASE_INIT_DONE     = 0x200003DC
ADDR_BASE_CTRL_LOOPS    = 0x200003E8
ADDR_BASE_IMU_INIT_RET  = 0x20000400
ADDR_BASE_BALANCE_UPD   = 0x20000420
ADDR_BASE_IMU_READY     = 0x20000434
ADDR_BASE_SM_CHASSIS    = 0x20000438
ADDR_BASE_M3508_ONLINE  = 0x200003D8 + 76

# g_chassis_debug_override (0x20002088)
ADDR_DBG_MAGIC          = 0x20002088
ADDR_DBG_SWITCHES       = 0x2000208C
DEBUG_MAGIC_VALUE       = 0x44424731


class OpenOCDTelnet:
    def __init__(self, host=OPENOCD_HOST, port=OPENOCD_PORT):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.settimeout(3.0)
        self.sock.connect((host, port))
        time.sleep(0.3)
        try:
            self.sock.recv(4096)
        except socket.timeout:
            pass

    def cmd(self, command):
        self.sock.sendall((command + "\n").encode())
        time.sleep(0.05)
        data = b""
        while True:
            try:
                chunk = self.sock.recv(4096)
                if not chunk:
                    break
                data += chunk
                if b"> " in chunk or b"\x1a" in chunk:
                    break
            except socket.timeout:
                break
        return data.decode(errors="replace").strip()

    def read_word(self, addr):
        resp = self.cmd(f"mdw 0x{addr:08X}")
        for token in resp.split():
            if len(token) == 8 and all(c in "0123456789abcdefABCDEF" for c in token):
                return int(token, 16)
        parts = resp.replace(":", " ").split()
        for p in parts:
            clean = p.strip().replace("\x1a", "").replace(">", "").strip()
            if len(clean) == 8:
                try:
                    return int(clean, 16)
                except ValueError:
                    continue
        raise RuntimeError(f"Failed to parse mdw: {resp!r}")

    def read_float(self, addr):
        return struct.unpack('<f', struct.pack('<I', self.read_word(addr)))[0]

    def read_int32(self, addr):
        return struct.unpack('<i', struct.pack('<I', self.read_word(addr)))[0]

    def read_uint32(self, addr):
        return self.read_word(addr)

    def read_int16(self, addr):
        word_addr = addr & ~0x3
        raw = self.read_word(word_addr)
        val = (raw >> (16 if (addr & 0x2) else 0)) & 0xFFFF
        return val - 0x10000 if val >= 0x8000 else val

    def read_uint8(self, addr):
        raw = self.read_word(addr & ~0x3)
        return (raw >> ((addr & 0x3) * 8)) & 0xFF

    def write_word(self, addr, value):
        self.cmd(f"mww 0x{addr:08X} 0x{value & 0xFFFFFFFF:08X}")

    def write_float(self, addr, value):
        self.write_word(addr, struct.unpack('<I', struct.pack('<f', value))[0])

    def write_int32(self, addr, value):
        self.write_word(addr, struct.unpack('<I', struct.pack('<i', value))[0])

    def close(self):
        self.sock.close()


def enable_debug_override(ocd):
    ocd.write_word(ADDR_DBG_MAGIC, DEBUG_MAGIC_VALUE)
    ocd.write_word(ADDR_DBG_SWITCHES, 0x01020202)

def disable_debug_override(ocd):
    ocd.write_word(ADDR_DBG_MAGIC, 0)
    ocd.write_word(ADDR_DBG_SWITCHES, 0)


def sample_state(ocd):
    s = {}
    s["pitch_deg"]        = ocd.read_float(ADDR_PITCH_DEG)
    s["pitch_rate_dps"]   = ocd.read_float(ADDR_PITCH_RATE_DPS)
    s["pitch_error_deg"]  = ocd.read_float(ADDR_PITCH_ERROR_DEG)
    s["pitch_target_deg"] = ocd.read_float(ADDR_PITCH_TARGET_DEG)
    s["balance_speed"]    = ocd.read_float(ADDR_BALANCE_SPEED_RPM)
    s["left_speed"]       = ocd.read_float(ADDR_LEFT_SPEED_RPM)
    s["right_speed"]      = ocd.read_float(ADDR_RIGHT_SPEED_RPM)
    s["avg_speed"]        = ocd.read_float(ADDR_AVG_SPEED_RPM)
    s["speed_target"]     = ocd.read_float(ADDR_SPEED_TARGET_RPM)
    s["m0_curr"]          = ocd.read_int16(ADDR_M3508_PID0_CURRCMD)
    s["m1_curr"]          = ocd.read_int16(ADDR_M3508_PID1_CURRCMD)
    s["m0_measrpm"]       = ocd.read_int16(ADDR_M3508_PID0_MEASRPM)
    s["m1_measrpm"]       = ocd.read_int16(ADDR_M3508_PID1_MEASRPM)
    return s


def read_all_params(ocd):
    p = {}
    p["pitch_kp"]     = ocd.read_float(ADDR_PITCH_KP)
    p["pitch_ki"]     = ocd.read_float(ADDR_PITCH_KI)
    p["pitch_kd"]     = ocd.read_float(ADDR_PITCH_KD)
    p["speed_kp"]     = ocd.read_float(ADDR_SPEED_KP)
    p["speed_ki"]     = ocd.read_float(ADDR_SPEED_KI)
    p["speed_olimit"] = ocd.read_float(ADDR_SPEED_OLIMIT)
    p["pos_kp"]       = ocd.read_float(ADDR_POS_KP)
    p["pos_olimit"]   = ocd.read_float(ADDR_POS_OLIMIT)
    p["m3508_kp"]     = ocd.read_int32(ADDR_M3508_PID0_KP)
    p["m3508_ki"]     = ocd.read_int32(ADDR_M3508_PID0_KI)
    p["m3508_kd"]     = ocd.read_int32(ADDR_M3508_PID0_KD)
    return p


def write_m3508_pid_both(ocd, kp, ki, kd):
    for base in [ADDR_M3508_PID0_KP, ADDR_M3508_PID1_KP]:
        ocd.write_int32(base, kp)
        ocd.write_int32(base + 4, ki)
        ocd.write_int32(base + 8, kd)


def analyze(samples):
    if len(samples) < 5:
        return None

    pitches      = [s["pitch_deg"] for s in samples]
    pitch_errs   = [s["pitch_error_deg"] for s in samples]
    pitch_tgts   = [s["pitch_target_deg"] for s in samples]
    bal_speeds   = [s["balance_speed"] for s in samples]
    left_speeds  = [s["left_speed"] for s in samples]
    right_speeds = [s["right_speed"] for s in samples]
    curr0        = [s["m0_curr"] for s in samples]
    curr1        = [s["m1_curr"] for s in samples]
    meas0        = [s["m0_measrpm"] for s in samples]

    def rms(vals):
        return math.sqrt(sum(v*v for v in vals) / len(vals))
    def std(vals):
        m = sum(vals)/len(vals)
        return math.sqrt(sum((v-m)**2 for v in vals)/len(vals))
    def ptp(vals):
        return max(vals) - min(vals)
    def mean(vals):
        return sum(vals)/len(vals)

    # Zero crossings in balance_speed for oscillation frequency
    crossings = sum(1 for i in range(1, len(bal_speeds))
                    if bal_speeds[i] * bal_speeds[i-1] < 0)
    dur = samples[-1]["t"] - samples[0]["t"]

    # Current direction reversals (sign changes)
    curr_reversals = sum(1 for i in range(1, len(curr0))
                         if curr0[i] * curr0[i-1] < 0)

    curr_sat = sum(1 for c in curr0 if abs(c) > 5500) / max(len(curr0), 1)

    return {
        "n": len(samples), "dur": dur,
        "pitch_mean": mean(pitches), "pitch_std": std(pitches),
        "pitch_max": max(abs(p) for p in pitches), "pitch_ptp": ptp(pitches),
        "pitch_tgt_std": std(pitch_tgts), "pitch_tgt_ptp": ptp(pitch_tgts),
        "pitch_err_rms": rms(pitch_errs),
        "bal_speed_rms": rms(bal_speeds), "bal_speed_ptp": ptp(bal_speeds),
        "left_speed_rms": rms(left_speeds), "left_speed_ptp": ptp(left_speeds),
        "wheel_speed_rms": rms([abs(l) + abs(r) for l, r in zip(left_speeds, right_speeds)]),
        "curr0_rms": rms(curr0), "curr0_ptp": ptp(curr0),
        "curr_sat": curr_sat,
        "speed_cross_hz": crossings / (2*dur) if dur > 0 else 0,
        "curr_reversal_hz": curr_reversals / (2*dur) if dur > 0 else 0,
        "meas_rpm_rms": rms(meas0),
    }


def print_params(p):
    print(f"    Pitch:  kp={p['pitch_kp']:.1f}  ki={p['pitch_ki']:.4f}  kd={p['pitch_kd']:.1f}")
    print(f"    Speed:  kp={p['speed_kp']:.4f}  ki={p['speed_ki']:.4f}  olimit={p['speed_olimit']:.1f}")
    print(f"    Pos:    kp={p['pos_kp']:.2f}  olimit={p['pos_olimit']:.1f}")
    print(f"    M3508:  kp={p['m3508_kp']}  ki={p['m3508_ki']}  kd={p['m3508_kd']}")


HDR = (f"{'pitch':>7} {'p_tgt':>7} {'p_err':>7} {'bal_spd':>8} "
       f"{'L_spd':>7} {'R_spd':>7} {'I_L':>6} {'I_R':>6} {'mRPM':>6}")
SEP = "-" * 75

def fmt_state(s):
    return (f"{s['pitch_deg']:7.2f} {s['pitch_target_deg']:7.2f} "
            f"{s['pitch_error_deg']:7.2f} {s['balance_speed']:8.0f} "
            f"{s['left_speed']:7.0f} {s['right_speed']:7.0f} "
            f"{s['m0_curr']:6d} {s['m1_curr']:6d} {s['m0_measrpm']:6d}")


def print_analysis(a):
    print(f"  [{a['n']} samples, {a['dur']:.1f}s]")
    print(f"  Pitch body:   std={a['pitch_std']:.3f}°  ptp={a['pitch_ptp']:.2f}°")
    print(f"  Pitch target: std={a['pitch_tgt_std']:.2f}°  ptp={a['pitch_tgt_ptp']:.1f}°")
    print(f"  Pitch error:  rms={a['pitch_err_rms']:.2f}°")
    print(f"  Wheel speed:  bal_rms={a['bal_speed_rms']:.0f}  bal_ptp={a['bal_speed_ptp']:.0f}  "
          f"L_rms={a['left_speed_rms']:.0f}  L_ptp={a['left_speed_ptp']:.0f}")
    print(f"  Motor current: rms={a['curr0_rms']:.0f}  ptp={a['curr0_ptp']:.0f}  "
          f"sat={a['curr_sat']*100:.0f}%  reversals={a['curr_reversal_hz']:.1f}Hz")
    print(f"  Motor RPM:    rms={a['meas_rpm_rms']:.0f}")


def classify_problem(a):
    """Classify the dominant problem.
    Returns: 'fallen', 'pitch_unstable', 'wheel_oscillation', 'mild_wheel_osc', 'good'
    """
    if a["pitch_max"] > 25:
        return "fallen"
    if a["pitch_std"] > 2.0:
        return "pitch_unstable"
    # Key insight: if pitch body is stable but wheel speeds are oscillating heavily
    # that's the outer loop (speed/position PID) causing problems
    if a["bal_speed_rms"] > 150 or a["left_speed_ptp"] > 500 or a["curr_sat"] > 0.4:
        return "wheel_oscillation"
    if a["bal_speed_rms"] > 60 or a["left_speed_ptp"] > 200 or a["curr_reversal_hz"] > 1.5:
        return "mild_wheel_osc"
    return "good"


def decide_v2(a, p, iteration):
    """Decide PID adjustments based on comprehensive analysis."""
    problem = classify_problem(a)
    adj = {}
    print(f"  Classification: {problem}")

    if problem == "fallen":
        print("  >> FALLEN. Emergency stop.")
        return "ESTOP"

    if problem == "pitch_unstable":
        print(f"  >> Pitch body unstable (std={a['pitch_std']:.1f}°). Reducing pitch_kp.")
        adj["pitch_kp"] = p["pitch_kp"] * 0.70
        adj["pitch_kd"] = p["pitch_kd"] * 1.15
        return adj

    if problem == "wheel_oscillation":
        print(f"  >> WHEEL OSCILLATION detected!")
        print(f"     bal_speed_rms={a['bal_speed_rms']:.0f}  L_ptp={a['left_speed_ptp']:.0f}  "
              f"curr_sat={a['curr_sat']*100:.0f}%  pitch_tgt_ptp={a['pitch_tgt_ptp']:.1f}°")

        # The pitch target is swinging too much → speed PID is too aggressive
        if a["pitch_tgt_ptp"] > 4.0:
            print("     Pitch target swinging >4°. Reducing speed_pid heavily.")
            adj["speed_kp"] = p["speed_kp"] * 0.55
            adj["speed_ki"] = p["speed_ki"] * 0.40
            adj["speed_olimit"] = max(p["speed_olimit"] * 0.7, 3.0)
        elif a["pitch_tgt_ptp"] > 2.0:
            print("     Pitch target moderate swing. Reducing speed_pid.")
            adj["speed_kp"] = p["speed_kp"] * 0.70
            adj["speed_ki"] = p["speed_ki"] * 0.55
            adj["speed_olimit"] = max(p["speed_olimit"] * 0.80, 3.0)
        else:
            # Pitch target ok but wheels still oscillating → pitch_kp too high
            print("     Pitch target OK but wheels wild → reducing pitch_kp.")
            adj["pitch_kp"] = p["pitch_kp"] * 0.80

        # Also reduce position loop if it's contributing
        if p["pos_kp"] > 0.5:
            adj["pos_kp"] = p["pos_kp"] * 0.70
            adj["pos_olimit"] = max(p["pos_olimit"] * 0.75, 20.0)

        return adj

    if problem == "mild_wheel_osc":
        print(f"  >> Mild wheel oscillation. bal_speed_rms={a['bal_speed_rms']:.0f}  "
              f"L_ptp={a['left_speed_ptp']:.0f}")

        if a["pitch_tgt_ptp"] > 3.0:
            adj["speed_kp"] = p["speed_kp"] * 0.75
            adj["speed_ki"] = p["speed_ki"] * 0.65
        elif a["bal_speed_rms"] > 80:
            adj["pitch_kp"] = p["pitch_kp"] * 0.92
        if a["curr_reversal_hz"] > 2.0:
            adj["pitch_kd"] = p["pitch_kd"] * 0.90

        if p["pos_kp"] > 0.8:
            adj["pos_kp"] = p["pos_kp"] * 0.85

        return adj if adj else None

    # good
    print(f"  >> System looks good! bal_speed_rms={a['bal_speed_rms']:.0f}  "
          f"pitch_std={a['pitch_std']:.3f}°")
    return None


def apply_adj(ocd, adj, p):
    print(f"  Applying:")
    for key in ["pitch_kp", "pitch_ki", "pitch_kd", "speed_kp", "speed_ki",
                "speed_olimit", "pos_kp", "pos_olimit", "m3508_kp"]:
        if key not in adj:
            continue
        v = adj[key]
        addr_map = {
            "pitch_kp": ADDR_PITCH_KP, "pitch_ki": ADDR_PITCH_KI,
            "pitch_kd": ADDR_PITCH_KD, "speed_kp": ADDR_SPEED_KP,
            "speed_ki": ADDR_SPEED_KI, "speed_olimit": ADDR_SPEED_OLIMIT,
            "pos_kp": ADDR_POS_KP, "pos_olimit": ADDR_POS_OLIMIT,
        }
        if key == "m3508_kp":
            print(f"    {key}: {p[key]} -> {int(v)}")
            write_m3508_pid_both(ocd, int(v), p["m3508_ki"], p["m3508_kd"])
        elif key in addr_map:
            fmt = ".4f" if "speed" in key and "olimit" not in key else ".2f" if "pos" in key else ".1f"
            print(f"    {key}: {p[key]:{fmt}} -> {v:{fmt}}")
            ocd.write_float(addr_map[key], v)


def main():
    print("=" * 75)
    print("  Balance Robot PID Auto-Tuner v2 — Wheel Oscillation Focus")
    print("=" * 75)

    try:
        ocd = OpenOCDTelnet()
    except Exception as e:
        print(f"ERROR: Cannot connect to OpenOCD: {e}")
        sys.exit(1)
    print("Connected.\n")

    # Reset and wait for IMU cal
    print("[1] Resetting target...")
    ocd.cmd("reset run")
    print("  Waiting 4s for IMU calibration...")
    time.sleep(4)

    st_init = ocd.read_uint32(ADDR_BASE_INIT_DONE)
    st_imu = ocd.read_int32(ADDR_BASE_IMU_INIT_RET)
    st_ready = ocd.read_uint8(ADDR_BASE_IMU_READY)
    print(f"  init_done={st_init}  imu_init={st_imu}  imu_ready={st_ready}")

    if st_imu != 0:
        print("  WARNING: IMU init failed. Waiting 3s more...")
        time.sleep(3)

    pitch = ocd.read_float(ADDR_PITCH_DEG)
    print(f"  Pitch: {pitch:.2f}°")
    if abs(pitch) > 15:
        print("  Robot not upright! Aborting.")
        ocd.close()
        sys.exit(1)

    # Read initial params
    print("\n[2] Initial parameters:")
    params = read_all_params(ocd)
    print_params(params)

    # Enable balance
    print("\n[3] Enabling balance via debug override...")
    enable_debug_override(ocd)
    time.sleep(0.5)
    w96 = ocd.read_word(ADDR_BASE_SM_CHASSIS)
    chassis_state = w96 & 0xFF
    balance_active = (w96 >> 16) & 0xFF
    m3508_online = ocd.read_uint32(ADDR_BASE_M3508_ONLINE)
    print(f"  chassis_state={chassis_state}  balance_active={balance_active}  "
          f"m3508_online=0x{m3508_online:02X}")

    # --- Tuning loop ---
    MAX_ITER = 15
    SETTLE = 2.5
    SAMPLE_DUR = 4.0

    print(f"\n{'='*75}")
    print(f"[4] Auto-tuning (max {MAX_ITER} iterations)")
    print(f"{'='*75}")

    stable_count = 0

    for it in range(MAX_ITER):
        print(f"\n{'—'*40} Iteration {it+1}/{MAX_ITER} {'—'*40}")
        time.sleep(SETTLE)

        # Re-check override is still active
        w96 = ocd.read_word(ADDR_BASE_SM_CHASSIS)
        if (w96 & 0xFF) != 1:
            print("  System left RUN state. Re-enabling...")
            enable_debug_override(ocd)
            time.sleep(1)

        params = read_all_params(ocd)
        print_params(params)

        # Collect samples
        print(f"  Sampling {SAMPLE_DUR}s...")
        print(f"  {HDR}")
        print(f"  {SEP}")
        samples = []
        t0 = time.time()
        while time.time() - t0 < SAMPLE_DUR:
            try:
                s = sample_state(ocd)
                s["t"] = time.time() - t0
                samples.append(s)
                print(f"  {fmt_state(s)}")
            except Exception as e:
                print(f"  [warn] {e}")
            time.sleep(0.10)

        a = analyze(samples)
        if a is None:
            print("  Not enough samples.")
            continue

        print_analysis(a)

        adj = decide_v2(a, params, it)

        if adj == "ESTOP":
            disable_debug_override(ocd)
            break

        if adj is None:
            stable_count += 1
            if stable_count >= 2:
                print(f"\n  >>> TUNING COMPLETE — stable 2 consecutive iterations!")
                break
            print(f"  Stable. (count={stable_count})")
            continue
        else:
            stable_count = 0
            apply_adj(ocd, adj, params)

    # --- Final report ---
    print(f"\n{'='*75}")
    print("  FINAL PARAMETERS")
    print(f"{'='*75}")
    final = read_all_params(ocd)
    print_params(final)

    print(f"\n  // balance_ctrl.c balance_ctrl_init():")
    print(f"  ctrl->pitch_pid.kp = {final['pitch_kp']:.1f}f;")
    print(f"  ctrl->pitch_pid.ki = {final['pitch_ki']:.4f}f;")
    print(f"  ctrl->pitch_pid.kd = {final['pitch_kd']:.1f}f;")
    print(f"  ctrl->speed_pid.kp = {final['speed_kp']:.4f}f;")
    print(f"  ctrl->speed_pid.ki = {final['speed_ki']:.4f}f;")
    print(f"  ctrl->speed_pid.output_limit = {final['speed_olimit']:.1f}f;")
    print(f"  ctrl->pos_pid.kp = {final['pos_kp']:.2f}f;")
    print(f"  ctrl->pos_pid.output_limit = {final['pos_olimit']:.1f}f;")
    print(f"\n  // rm_m3508.c configure_default_pid():")
    print(f"  pid->kp = {final['m3508_kp']};")
    print(f"  pid->ki = {final['m3508_ki']};")
    print(f"  pid->kd = {final['m3508_kd']};")

    # Final live monitoring
    print(f"\n  Final live (3s):")
    print(f"  {HDR}")
    print(f"  {SEP}")
    t0 = time.time()
    while time.time() - t0 < 3.0:
        try:
            print(f"  {fmt_state(sample_state(ocd))}")
        except Exception:
            pass
        time.sleep(0.12)

    disable_debug_override(ocd)
    ocd.close()
    print("\nDone. Override disabled.")


if __name__ == "__main__":
    main()
