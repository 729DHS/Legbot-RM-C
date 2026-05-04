#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF_PATH="${ELF_PATH:-$ROOT_DIR/build-chassis-base/zephyr/zephyr.elf}"
OPENOCD_IFACE="${OPENOCD_IFACE:-interface/cmsis-dap.cfg}"
OPENOCD_TARGET="${OPENOCD_TARGET:-target/stm32f4x.cfg}"
OPENOCD_SPEED="${OPENOCD_SPEED:-1000}"
SAMPLE_DELAY="${SAMPLE_DELAY:-2}"
GDB_BIN="${GDB_BIN:-/home/huiming/zephyr-sdk-1.0.1/gnu/arm-zephyr-eabi/bin/arm-zephyr-eabi-gdb}"

if [[ ! -f "$ELF_PATH" ]]; then
	echo "ELF not found: $ELF_PATH" >&2
	exit 1
fi

OPENOCD_LOG="$(mktemp)"
cleanup() {
	if [[ -n "${OPENOCD_PID:-}" ]]; then
		kill "$OPENOCD_PID" >/dev/null 2>&1 || true
		wait "$OPENOCD_PID" >/dev/null 2>&1 || true
	fi
	rm -f "$OPENOCD_LOG"
}
trap cleanup EXIT

openocd -f "$OPENOCD_IFACE" -f "$OPENOCD_TARGET" -c "adapter speed $OPENOCD_SPEED" \
	>"$OPENOCD_LOG" 2>&1 &
OPENOCD_PID=$!

for _ in $(seq 1 20); do
	if grep -q "Listening on port 3333" "$OPENOCD_LOG"; then
		break
	fi
	sleep 0.2
done

if ! grep -q "Listening on port 3333" "$OPENOCD_LOG"; then
	cat "$OPENOCD_LOG" >&2
	echo "openocd did not start correctly" >&2
	exit 1
fi

"$GDB_BIN" -q -batch "$ELF_PATH" \
	-ex "set pagination off" \
	-ex "set print elements 0" \
	-ex "target extended-remote localhost:3333" \
	-ex "monitor reset run" \
	-ex "shell sleep $SAMPLE_DELAY" \
	-ex "interrupt" \
	-ex "printf \"init_ret=%d\\n\", g_sbus_snapshot.init_ret" \
	-ex "printf \"connected=%u\\n\", g_sbus_snapshot.connected" \
	-ex "printf \"seq=%u\\n\", g_sbus_snapshot.seq" \
	-ex "printf \"bytes=%u\\n\", g_sbus_snapshot.bytes" \
	-ex "printf \"frames=%u\\n\", g_sbus_snapshot.frames" \
	-ex "printf \"valid_frames=%u\\n\", g_sbus_snapshot.valid_frames" \
	-ex "printf \"invalid_frames=%u\\n\", g_sbus_snapshot.invalid_frames" \
	-ex "printf \"sync_drops=%u\\n\", g_sbus_snapshot.sync_drops" \
	-ex "printf \"switch0=%u\\n\", g_sbus_snapshot.switches[0]" \
	-ex "printf \"switch1=%u\\n\", g_sbus_snapshot.switches[1]" \
	-ex "printf \"switch2=%u\\n\", g_sbus_snapshot.switches[2]" \
	-ex "printf \"raw=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n\", g_sbus_snapshot.raw[0], g_sbus_snapshot.raw[1], g_sbus_snapshot.raw[2], g_sbus_snapshot.raw[3], g_sbus_snapshot.raw[4], g_sbus_snapshot.raw[5], g_sbus_snapshot.raw[6], g_sbus_snapshot.raw[7], g_sbus_snapshot.raw[8], g_sbus_snapshot.raw[9]" \
	-ex "printf \"channel=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\\n\", g_sbus_snapshot.channel[0], g_sbus_snapshot.channel[1], g_sbus_snapshot.channel[2], g_sbus_snapshot.channel[3], g_sbus_snapshot.channel[4], g_sbus_snapshot.channel[5], g_sbus_snapshot.channel[6], g_sbus_snapshot.channel[7], g_sbus_snapshot.channel[8], g_sbus_snapshot.channel[9]" \
	-ex "detach"
