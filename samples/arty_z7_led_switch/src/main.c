/*
 * Copyright (c) 2026 James Much
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Port of the arty_z7_walkthrough bare-metal application: each of the four PL
 * LEDs (LD0..LD3) follows the state of its corresponding push-button (BTN0..BTN3),
 * read/driven through the AXI GPIO blocks in the FPGA fabric.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define NUM_CHANNELS 4

static const struct gpio_dt_spec leds[NUM_CHANNELS] = {
	GPIO_DT_SPEC_GET(DT_NODELABEL(led0), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(led1), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(led2), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(led3), gpios),
};

static const struct gpio_dt_spec buttons[NUM_CHANNELS] = {
	GPIO_DT_SPEC_GET(DT_NODELABEL(btn0), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(btn1), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(btn2), gpios),
	GPIO_DT_SPEC_GET(DT_NODELABEL(btn3), gpios),
};

int main(void)
{
	printf("Hello World2! %s\n", CONFIG_BOARD_TARGET);
	for (int i = 0; i < NUM_CHANNELS; i++) {
		if (!gpio_is_ready_dt(&leds[i]) || !gpio_is_ready_dt(&buttons[i])) {
			printk("GPIO controller for channel %d not ready\n", i);
			return 0;
		}

		gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);
		gpio_pin_configure_dt(&buttons[i], GPIO_INPUT);
	}

	printk("arty_z7_20: LEDs now follow buttons (LD0..3 <- BTN0..3)\n");

	while (1) {
		for (int i = 0; i < NUM_CHANNELS; i++) {
			gpio_pin_set_dt(&leds[i],1);
			k_msleep(100);
			int pressed = gpio_pin_get_dt(&buttons[i]);
			gpio_pin_set_dt(&leds[i],pressed);

		}

		k_msleep(10);
	}

	return 0;
}
