/*
 * tim_pwm_rgb.c
 *
 *  Created on: 10 Oct 2026
 *      Author: vitaliiantoniuk
 *
 * Fades an RGB LED through a list of colors with hardware PWM on TIM3.
 *
 *   PA6 = TIM3_CH1 (AF2) -> red     (D12 on the Arduino header)
 *   PA7 = TIM3_CH2 (AF2) -> green   (D11)
 *   PB0 = TIM3_CH3 (AF2) -> blue    (A3)
 *
 * Each pin -> resistor (about 220..330 ohm) -> LED leg. The common leg goes
 * to GND (common cathode). For a common anode LED, connect the common leg to
 * 3V3 and set LED_COMMON_ANODE to 1.
 *
 * PWM: 1 kHz, Period 255, so a color value 0..255 is the Pulse directly.
 */

#include "stm32f446xx.h"

#define LED_COMMON_ANODE   0        // 1: LED on when the pin is low

#define PWM_FREQ_HZ        1000U    // fast enough that the eye sees no flicker
#define PWM_STEPS          256U     // brightness levels per color
#define FADE_STEPS         64U
#define FADE_STEP_MS       10U      // one fade = 64 * 10 ms = 0.64 s
#define HOLD_MS            500U

#define LED_TIMER          TIM3
#define LED_CH_RED         TIM_CHANNEL_1
#define LED_CH_GREEN       TIM_CHANNEL_2
#define LED_CH_BLUE        TIM_CHANNEL_3

static const uint8_t colors[][3] = {
	{ 255,   0,   0 },   // red
	{ 255, 128,   0 },   // orange
	{ 255, 255,   0 },   // yellow
	{   0, 255,   0 },   // green
	{   0, 255, 255 },   // cyan
	{   0,   0, 255 },   // blue
	{ 128,   0, 255 },   // purple
	{ 255, 255, 255 },   // white
	{   0,   0,   0 },   // off
};

static void pwm_pin_init(GPIO_RegDef_t *port, uint8_t pin) {
	GPIO_Handle_t gpio = {0};

	gpio.Instance = port;
	gpio.Config.PinNumber = pin;
	gpio.Config.Mode = GPIO_MODE_ALTFN;
	gpio.Config.AltFunMode = 2;          // AF2 = TIM3..TIM5
	gpio.Config.OPType = GPIO_OP_TYPE_PP;
	gpio.Config.PuPdControl = GPIO_NOT_PUPD;
	gpio.Config.Speed = GPIO_SPEED_LOW;  // 1 kHz needs no fast edges
	GPIO_Init(&gpio);
}

static void led_set(uint8_t red, uint8_t green, uint8_t blue) {
	TIM_PWM_SetPulse(LED_TIMER, LED_CH_RED, red);
	TIM_PWM_SetPulse(LED_TIMER, LED_CH_GREEN, green);
	TIM_PWM_SetPulse(LED_TIMER, LED_CH_BLUE, blue);
}

static void led_init(void) {
	TIM_Handle_t timer = {0};
	TIM_PWM_Config_t pwm = {0};

	GPIO_PeriClockControl(GPIOA, DRV_ENABLE);
	GPIO_PeriClockControl(GPIOB, DRV_ENABLE);
	pwm_pin_init(GPIOA, 6);
	pwm_pin_init(GPIOA, 7);
	pwm_pin_init(GPIOB, 0);

	// counter clock = PWM_FREQ_HZ * PWM_STEPS, so one period is PWM_STEPS ticks.
	// 16 MHz: Prescaler 61 -> 992 Hz. 180 MHz (TIM3 at 90 MHz): 350 -> 998 Hz.
	TIM_PeriClockControl(LED_TIMER, DRV_ENABLE);
	timer.Instance = LED_TIMER;
	timer.Config.Prescaler = (uint16_t)(TIM_GetClock(LED_TIMER) / (PWM_FREQ_HZ * PWM_STEPS) - 1U);
	timer.Config.Period = PWM_STEPS - 1U;
	TIM_Init(&timer);

	pwm.Mode = TIM_PWM_MODE1;
	pwm.Pulse = 0;                       // start dark
	pwm.Polarity = LED_COMMON_ANODE ? TIM_PWM_POLARITY_LOW : TIM_PWM_POLARITY_HIGH;
	TIM_PWM_ConfigChannel(&timer, LED_CH_RED, &pwm);
	TIM_PWM_ConfigChannel(&timer, LED_CH_GREEN, &pwm);
	TIM_PWM_ConfigChannel(&timer, LED_CH_BLUE, &pwm);

	TIM_PWM_Start(LED_TIMER, LED_CH_RED);
	TIM_PWM_Start(LED_TIMER, LED_CH_GREEN);
	TIM_PWM_Start(LED_TIMER, LED_CH_BLUE);
}

/* Moves linearly from color "from" to color "to" */
static void led_fade(const uint8_t from[3], const uint8_t to[3]) {
	for (uint32_t step = 1; step <= FADE_STEPS; step++) {
		uint8_t rgb[3];
		for (uint32_t i = 0; i < 3; i++) {
			int32_t diff = (int32_t)to[i] - (int32_t)from[i];
			rgb[i] = (uint8_t)(from[i] + diff * (int32_t)step / (int32_t)FADE_STEPS);
		}
		led_set(rgb[0], rgb[1], rgb[2]);
		SYSTICK_DelayMs(FADE_STEP_MS);
	}
}

int main(void) {
	const uint32_t count = sizeof(colors) / sizeof(colors[0]);
	uint32_t current = count - 1;        // start from "off"

	led_init();

	while (1) {
		uint32_t next = (current + 1U) % count;
		led_fade(colors[current], colors[next]);
		SYSTICK_DelayMs(HOLD_MS);
		current = next;
	}

	return 0;
}
