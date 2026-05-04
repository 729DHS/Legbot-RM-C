#include "chassis_base.h"
#include "chassis_threads.h"

#include <zephyr/kernel.h>

int main(void)
{
	chassis_base_init();
	chassis_threads_start();

	while (1) {
		k_sleep(K_FOREVER);
	}

	return 0;
}
