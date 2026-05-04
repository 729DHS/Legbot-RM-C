#include "dm4310_motor.h"

#include <zephyr/kernel.h>

#define LOOP_PERIOD_MS  1

/*
 * Position control via OpenOCD:
 *   Write target positions to cmd_pos_rad[0..3]
 *   Write cmd_enable = 1 to engage hold
 *   Write cmd_kp / cmd_kd to adjust stiffness
 */

volatile float cmd_pos_rad[DM4310_MOTOR_COUNT];
volatile uint32_t cmd_enable;
volatile float cmd_kp = 32.0f;
volatile float cmd_kd = 1.0f;

static void joint_test_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	int ret = dm4310_init();
	printk("dm4310_init: %d\n", ret);

	while (1) {
		dm4310_poll_rx();
		dm4310_tick();

		if (cmd_enable) {
			float pos[DM4310_MOTOR_COUNT];
			for (int i = 0; i < DM4310_MOTOR_COUNT; i++) {
				pos[i] = cmd_pos_rad[i];
			}
			g_dm4310.hold_kp = cmd_kp;
			g_dm4310.hold_kd = cmd_kd;
			dm4310_hold_positions(pos);
		} else {
			dm4310_hold_reset();
		}

		k_sleep(K_MSEC(LOOP_PERIOD_MS));
	}
}

K_THREAD_DEFINE(joint_test_tid, 2048,
		joint_test_thread, NULL, NULL, NULL,
		3, 0, 0);

int main(void)
{
	printk("Joint control mode: OpenOCD cmd_pos/cmd_enable\n");
	return 0;
}
