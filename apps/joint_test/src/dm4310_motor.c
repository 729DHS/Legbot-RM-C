#include "dm4310_motor.h"

#include <errno.h>
#include <math.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

K_MSGQ_DEFINE(dm4310_can_rx_msgq, sizeof(struct can_frame), 64, 4);

volatile struct dm4310_driver g_dm4310 = {
	.magic = DM4310_MAGIC,
};

static const struct device *can1_dev;
static const struct device *can2_dev;

static inline const struct device *motor_idx_to_can(uint8_t motor_idx)
{
	return (motor_idx < DM4310_MOTORS_ON_CAN1) ? can1_dev : can2_dev;
}

static float clampf(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static uint16_t float_to_uint(float x, float x_min, float x_max, int bits)
{
	float span, offset, scaled;
	uint32_t levels;

	x = clampf(x, x_min, x_max);
	span = x_max - x_min;
	offset = x - x_min;
	levels = ((uint32_t)1u << (uint32_t)bits) - 1u;
	scaled = offset * (float)levels / span;
	return (uint16_t)(scaled + 0.5f);
}

static float uint_to_float(int x_int, float x_min, float x_max, int bits)
{
	float span;
	uint32_t levels;

	span = x_max - x_min;
	levels = ((uint32_t)1u << (uint32_t)bits) - 1u;
	return ((float)x_int * span / (float)levels) + x_min;
}

void dm4310_pack_special(uint8_t tail, uint8_t data[8])
{
	memset(data, 0xFF, 7);
	data[7] = tail;
}

void dm4310_pack_control(float pos, float vel, float kp, float kd, float tor,
			 uint8_t data[8])
{
	uint16_t p_int, v_int, kp_int, kd_int, t_int;

	p_int = float_to_uint(pos, DM4310_P_MIN, DM4310_P_MAX, 16);
	v_int = float_to_uint(vel, DM4310_V_MIN, DM4310_V_MAX, 12);
	kp_int = float_to_uint(kp, DM4310_KP_MIN, DM4310_KP_MAX, 12);
	kd_int = float_to_uint(kd, DM4310_KD_MIN, DM4310_KD_MAX, 12);
	t_int = float_to_uint(tor, DM4310_T_MIN, DM4310_T_MAX, 12);

	data[0] = (uint8_t)(p_int >> 8);
	data[1] = (uint8_t)(p_int & 0xFFU);
	data[2] = (uint8_t)(v_int >> 4);
	data[3] = (uint8_t)(((v_int & 0x0FU) << 4) | (uint8_t)(kp_int >> 8));
	data[4] = (uint8_t)(kp_int & 0xFFU);
	data[5] = (uint8_t)(kd_int >> 4);
	data[6] = (uint8_t)(((kd_int & 0x0FU) << 4) | (uint8_t)(t_int >> 8));
	data[7] = (uint8_t)(t_int & 0xFFU);
}

bool dm4310_decode_feedback(const uint8_t data[8],
			    struct dm4310_motor_status *out)
{
	uint8_t motor_id;
	int p_int, v_int, t_int;

	motor_id = (uint8_t)(data[0] & 0x0FU);
	if (motor_id == 0U || motor_id > DM4310_MOTOR_COUNT) {
		return false;
	}

	p_int = ((int)data[1] << 8) | (int)data[2];
	v_int = ((int)data[3] << 4) | ((int)data[4] >> 4);
	t_int = (((int)data[4] & 0x0F) << 8) | (int)data[5];

	out->motor_state = (uint8_t)(data[0] >> 4);
	out->pos_rad = uint_to_float(p_int, DM4310_P_MIN, DM4310_P_MAX, 16);
	out->vel_radps = uint_to_float(v_int, DM4310_V_MIN, DM4310_V_MAX, 12);
	out->torque_nm = uint_to_float(t_int, DM4310_T_MIN, DM4310_T_MAX, 12);
	out->mos_temp = data[6];
	out->coil_temp = data[7];
	out->rx_count++;
	out->last_ms = k_uptime_get_32();
	out->online = 1U;

	return true;
}

static int dm4310_send_raw(uint16_t std_id, const uint8_t data[8])
{
	struct can_frame frame;
	int ret;
	uint8_t motor_idx = (uint8_t)(std_id - DM4310_CAN_TX_ID_BASE);

	memset(&frame, 0, sizeof(frame));
	frame.id = std_id;
	frame.dlc = 8;
	memcpy(frame.data, data, 8);

	ret = can_send(motor_idx_to_can(motor_idx), &frame, K_MSEC(2), NULL, NULL);
	g_dm4310.last_send_ret = ret;

	return ret;
}

static void drain_rx(void)
{
	struct can_frame frame;

	while (k_msgq_get(&dm4310_can_rx_msgq, &frame, K_NO_WAIT) == 0) {
		struct dm4310_motor_status status;
		uint8_t mid;

		if (!dm4310_decode_feedback(frame.data, &status)) {
			continue;
		}

		mid = (uint8_t)(frame.data[0] & 0x0FU);
		if (mid >= 1U && mid <= DM4310_MOTOR_COUNT) {
			g_dm4310.motor[mid - 1U] = status;
		}
	}
}

static void refresh_online_mask(void)
{
	uint32_t mask = 0;
	uint32_t now = k_uptime_get_32();

	for (int i = 0; i < DM4310_MOTOR_COUNT; i++) {
		if (g_dm4310.motor[i].rx_count == 0U ||
		    (now - g_dm4310.motor[i].last_ms) > DM4310_ONLINE_TIMEOUT_MS) {
			g_dm4310.motor[i].online = 0;
		}
		if (g_dm4310.motor[i].online) {
			mask |= BIT(i);
		}
	}
	g_dm4310.online_mask = mask;
}

static int dm4310_init_bus(const struct device *dev)
{
	const struct can_filter filter = {
		.id = 0x10U,
		.mask = 0x1FF8U,
		.flags = 0,
	};
	int ret;

	ret = can_stop(dev);
	if (ret < 0 && ret != -EALREADY && ret != -ENETDOWN) {
		return ret;
	}

	ret = can_set_mode(dev, CAN_MODE_ONE_SHOT);
	if (ret < 0) {
		return ret;
	}

	ret = can_start(dev);
	if (ret < 0) {
		return ret;
	}

	ret = can_add_rx_filter_msgq(dev, &dm4310_can_rx_msgq, &filter);
	if (ret < 0) {
		return ret;
	}

	return 0;
}

int dm4310_init(void)
{
	memset((void *)&g_dm4310, 0, sizeof(g_dm4310));
	g_dm4310.magic = DM4310_MAGIC;

	can1_dev = DEVICE_DT_GET(DT_NODELABEL(can1));
	if (!device_is_ready(can1_dev)) {
		g_dm4310.init_ret = -ENODEV;
		return -ENODEV;
	}

	can2_dev = DEVICE_DT_GET(DT_NODELABEL(can2));
	if (!device_is_ready(can2_dev)) {
		g_dm4310.init_ret = -ENODEV;
		return -ENODEV;
	}

	g_dm4310.init_ret = dm4310_init_bus(can1_dev);
	if (g_dm4310.init_ret < 0) {
		return g_dm4310.init_ret;
	}

	g_dm4310.init_ret = dm4310_init_bus(can2_dev);
	if (g_dm4310.init_ret < 0) {
		return g_dm4310.init_ret;
	}

	g_dm4310.ready = 1U;
	g_dm4310.hold_kp = 32.0f;
	g_dm4310.hold_kd = 1.0f;

	return 0;
}

void dm4310_poll_rx(void)
{
	drain_rx();
	refresh_online_mask();
}

int dm4310_tick(void)
{
	uint8_t id;
	uint8_t idx;
	uint32_t step;
	uint32_t tick;
	uint8_t data[8];
	int ret = 0;

	drain_rx();
	refresh_online_mask();

	if (g_dm4310.bringup_done) {
		/* Staggered normal control: 2 motors per tick */
		for (int n = 0; n < 2; n++) {
			if (g_dm4310.tx_index >= DM4310_MOTOR_COUNT) {
				g_dm4310.tx_index = 0;
			}
			idx = g_dm4310.tx_index;
			id = idx + 1U;

			if (g_dm4310.hold_updates > 0U) {
				dm4310_pack_control(g_dm4310.hold_pos_rad[idx],
						    0.0f, g_dm4310.hold_kp,
						    g_dm4310.hold_kd, 0.0f, data);
			} else {
				dm4310_pack_control(0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
						    data);
			}
			ret = dm4310_send_raw(DM4310_CAN_TX_ID_BASE + idx, data);
			g_dm4310.tx_index++;
		}
		g_dm4310.loops++;
		return ret;
	}

	/* Bringup: one motor at a time, disable→zero→normal */
	for (int i = 0; i < DM4310_MOTOR_COUNT; i++) {
		step = g_dm4310.bringup_step[i];
		tick = g_dm4310.bringup_tick[i];

		if (step >= 2U) {
			continue;
		}

		if (step == 0U) {
			dm4310_pack_special(DM4310_CMD_DISABLE_TAIL, data);
		} else {
			dm4310_pack_special(DM4310_CMD_ZERO_TAIL, data);
		}

		ret = dm4310_send_raw(DM4310_CAN_TX_ID_BASE + (uint16_t)i, data);
		tick++;
		if (tick >= DM4310_BRINGUP_TICKS) {
			/* Skip ZERO: DISABLE completes → straight to DONE */
			g_dm4310.bringup_step[i] = (step == 0U) ? 2U : step + 1U;
			if (g_dm4310.bringup_step[i] >= 2U) {
				/* Next motor starts disable */
				continue;
			}
			g_dm4310.bringup_tick[i] = 0U;
		} else {
			g_dm4310.bringup_tick[i] = tick;
		}
		/* Only service one motor per tick during bringup */
		g_dm4310.loops++;
		return ret;
	}

	/* Check if all motors done */
	uint8_t all_done = 1U;
	for (int i = 0; i < DM4310_MOTOR_COUNT; i++) {
		if (g_dm4310.bringup_step[i] < 2U) {
			all_done = 0U;
			break;
		}
	}
	g_dm4310.bringup_done = all_done;
	g_dm4310.loops++;
	return ret;
}

int dm4310_hold_positions(const float target[DM4310_MOTOR_COUNT])
{
	g_dm4310.hold_updates++;
	for (int i = 0; i < DM4310_MOTOR_COUNT; i++) {
		g_dm4310.hold_pos_rad[i] = target[i];
	}
	return 0;
}

void dm4310_hold_reset(void)
{
	g_dm4310.hold_updates = 0;
	memset(g_dm4310.hold_pos_rad, 0, sizeof(g_dm4310.hold_pos_rad));
}

void dm4310_stop_all(void)
{
	uint8_t data[8];

	dm4310_pack_special(DM4310_CMD_DISABLE_TAIL, data);
	for (int i = 0; i < DM4310_MOTOR_COUNT; i++) {
		(void)dm4310_send_raw(DM4310_CAN_TX_ID_BASE + (uint16_t)i, data);
	}
	dm4310_hold_reset();
}

bool dm4310_is_online(uint8_t motor_id)
{
	if (motor_id < 1U || motor_id > DM4310_MOTOR_COUNT) {
		return false;
	}
	return g_dm4310.motor[motor_id - 1U].online != 0U;
}

const volatile struct dm4310_motor_status *dm4310_get(uint8_t motor_id)
{
	if (motor_id < 1U || motor_id > DM4310_MOTOR_COUNT) {
		return NULL;
	}
	return &g_dm4310.motor[motor_id - 1U];
}
