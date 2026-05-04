#ifndef CHASSIS_SM_H_
#define CHASSIS_SM_H_

#include <stdint.h>

#define CHASSIS_SM_MAGIC 0x43534d31
#define CHASSIS_SM_JOINT_COUNT 4
#define CHASSIS_SM_JOINT_REQUIRED_MASK 0x0fU

enum chassis_sm_system_state {
	CHASSIS_SM_SYSTEM_DISABLED = 0,
	CHASSIS_SM_SYSTEM_ENABLED = 1,
	CHASSIS_SM_SYSTEM_ESTOP = 2,
};

enum chassis_sm_joint_state {
	CHASSIS_SM_JOINT_RELAX = 0,
	CHASSIS_SM_JOINT_HOLD = 1,
};

enum chassis_sm_chassis_state {
	CHASSIS_SM_CHASSIS_OFF = 0,
	CHASSIS_SM_CHASSIS_RUN = 1,
};

enum chassis_sm_event_bits {
	CHASSIS_SM_EVENT_SYSTEM_ENABLED = (1U << 0),
	CHASSIS_SM_EVENT_SYSTEM_ESTOP = (1U << 1),
	CHASSIS_SM_EVENT_JOINT_HOLD = (1U << 2),
	CHASSIS_SM_EVENT_JOINT_RELAX = (1U << 3),
	CHASSIS_SM_EVENT_CHASSIS_RUN = (1U << 4),
	CHASSIS_SM_EVENT_CHASSIS_OFF = (1U << 5),
	CHASSIS_SM_EVENT_JOINT_CAPTURED = (1U << 6),
};

struct chassis_sm_input {
	uint32_t now_ms;
	uint32_t joint_online_mask;
	uint8_t sbus_connected;
	uint8_t fault;
	uint8_t ch5;
	uint8_t ch6;
	uint8_t ch8;
	uint8_t reserved;
	float joint_position[CHASSIS_SM_JOINT_COUNT];
};

struct chassis_sm {
	uint32_t magic;
	uint32_t update_count;
	uint32_t last_ms;
	uint32_t events;
	uint32_t joint_hold_valid_mask;
	uint8_t system_state;
	uint8_t joint_state;
	uint8_t chassis_state;
	uint8_t allow_output;
	uint8_t estop_active;
	uint8_t joint_hold_active;
	uint8_t chassis_control_active;
	uint8_t sbus_connected;
	uint8_t fault;
	uint8_t ch5;
	uint8_t ch6;
	uint8_t ch8;
	uint8_t ch5_on;
	uint8_t ch6_on;
	uint8_t ch8_on;
	uint8_t ch5_prev_on;
	uint8_t ch6_prev_on;
	uint8_t ch8_prev_on;
	uint8_t reserved[2];
	float joint_hold_ref[CHASSIS_SM_JOINT_COUNT];
};

extern volatile struct chassis_sm g_chassis_sm;

void chassis_sm_init(volatile struct chassis_sm *sm);
void chassis_sm_update(volatile struct chassis_sm *sm, const struct chassis_sm_input *input);

#endif
