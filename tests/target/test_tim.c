/*
 * test_tim.c
 *
 *  Created on: 10 Oct 2026
 *  Author: vitaliiantoniuk
 *
 *  TIM driver suite. No wiring.
 *
 *  Timers used: TIM3 (16-bit, 4 channels), TIM2 (32-bit), TIM1 (advanced,
 *  needs MOE), TIM9 / TIM10 / TIM6 (fewer channels, for the reject tests).
 *
 *  Pin: PA6 = TIM3_CH1 (AF2), CN10 pin 13 / D12. Leave it unconnected. The
 *  test reads the pin back through IDR, which works in alternate function mode,
 *  and compares it with the counter: in PWM mode 1 the output must be high
 *  exactly while CNT < CCR1.
 */

#include "test_harness.h"

#define PWM_PIN            6       /* PA6 */
#define PWM_AF             2       /* TIM3_CH1 */

/* 1 MHz counter at 16 MHz, 100 ticks = 10 kHz PWM */
#define TEST_PSC           15U
#define TEST_ARR           99U

static void tim_fresh(TIM_RegDef_t *pTIMx) {
	TIM_PeriClockControl(pTIMx, DRV_ENABLE);
	TIM_DeInit(pTIMx);
}

static DRV_Status_t tim_setup(TIM_RegDef_t *pTIMx, uint16_t psc, uint32_t arr) {
	TIM_Handle_t h = {0};
	h.Instance = pTIMx;
	h.Config.Prescaler = psc;
	h.Config.Period = arr;
	return TIM_Init(&h);
}

static DRV_Status_t pwm_channel(TIM_RegDef_t *pTIMx, uint8_t ch, uint8_t mode, uint32_t pulse, uint8_t pol) {
	TIM_Handle_t h = {0};
	TIM_PWM_Config_t c = {0};
	h.Instance = pTIMx;
	c.Mode = mode;
	c.Pulse = pulse;
	c.Polarity = pol;
	return TIM_PWM_ConfigChannel(&h, ch, &c);
}

/* PA6 to AF2 push-pull, raw registers (does not depend on the GPIO driver) */
static void pwm_pin_on(void) {
	RCC->AHB1ENR |= (1U << 0);
	GPIOA->PUPDR  &= ~(0x3U << (2U * PWM_PIN));
	GPIOA->OTYPER &= ~(1U << PWM_PIN);
	GPIOA->AFR[0]  = (GPIOA->AFR[0] & ~(0xFU << (4U * PWM_PIN))) | ((uint32_t)PWM_AF << (4U * PWM_PIN));
	GPIOA->MODER   = (GPIOA->MODER & ~(0x3U << (2U * PWM_PIN))) | (0x2U << (2U * PWM_PIN));
}

static void pwm_pin_off(void) {
	GPIOA->MODER  &= ~(0x3U << (2U * PWM_PIN));     // input
	GPIOA->AFR[0] &= ~(0xFU << (4U * PWM_PIN));
}

/*
 * Samples CNT and the pin many times. A sample counts as a mismatch when the
 * pin does not show what PWM mode 1 says (high while CNT < ccr). Samples
 * within 2 ticks of an edge are skipped: CNT and IDR are not read at the same
 * instant.
 */
static void sample_pwm(uint32_t ccr, uint32_t arr, int inverted,
                       uint32_t *high, uint32_t *low, uint32_t *mismatch) {
	*high = *low = *mismatch = 0;

	for (uint32_t i = 0; i < 4000U; i++) {
		uint32_t cnt = TIM3->CNT;
		uint32_t pin = (GPIOA->IDR >> PWM_PIN) & 0x1U;

		if (pin) {
			(*high)++;
		} else {
			(*low)++;
		}

		if (cnt <= 1U || cnt >= arr - 1U) {
			continue;
		}
		if (ccr > 0U && ccr <= arr && cnt + 2U >= ccr && cnt <= ccr + 2U) {
			continue;
		}

		uint32_t expected = (cnt < ccr) ? 1U : 0U;
		if (inverted) {
			expected ^= 1U;
		}
		if (pin != expected) {
			(*mismatch)++;
		}
	}
}

static void test_init_registers(void) {
	tim_fresh(TIM3);

	CHECK(tim_setup(TIM3, TEST_PSC, TEST_ARR) == DRV_OK, "TIM_Init returned an error");
	CHECK(TIM3->PSC == TEST_PSC,                     "PSC not written");
	CHECK(TIM3->ARR == TEST_ARR,                     "ARR not written");
	CHECK(TIM3->CR1 == (1U << TIM_CR1_ARPE),         "CR1 expected ARPE only (up, edge-aligned, stopped)");
	CHECK((TIM3->SR & (1U << TIM_SR_UIF)) == 0U,     "UIF from the UG event not cleared");
	CHECK(TIM3->CNT == 0U,                           "counter not at 0 after Init");
}

static void test_init_rejects_bad_period(void) {
	tim_fresh(TIM3);
	tim_fresh(TIM2);

	CHECK(tim_setup(TIM3, 0, 0) == DRV_ERROR,        "Period 0 accepted");
	CHECK(tim_setup(TIM3, 0, 0x10000U) == DRV_ERROR, "Period 0x10000 accepted on 16-bit TIM3");
	CHECK(TIM3->ARR == 0xFFFFU,                      "rejected Init changed ARR (reset value 0xFFFF)");
	CHECK(tim_setup((TIM_RegDef_t *)SPI1, 0, 100) == DRV_ERROR, "unknown timer accepted");

	CHECK(tim_setup(TIM2, 0, 0x12345678U) == DRV_OK, "32-bit period rejected on TIM2");
	CHECK(TIM2->ARR == 0x12345678U,                  "TIM2 ARR not 32 bit");

	TIM_DeInit(TIM2);
	TIM_PeriClockControl(TIM2, DRV_DISABLE);
}

static void test_get_clock(void) {
	if (RCC_GetHCLKValue() != HSI_VALUE) {
		SKIP("HCLK is not 16 MHz");
		return;
	}

	uint32_t mask = (0x7U << RCC_CFGR_PPRE1) | (0x7U << RCC_CFGR_PPRE2);
	uint32_t cfgr = RCC->CFGR;
	uint32_t dck = RCC->DCKCFGR;

	if ((cfgr & mask) != 0U || (dck & (1U << RCC_DCKCFGR_TIMPRE))) {
		SKIP("APB prescalers or TIMPRE not at reset value");
		return;
	}

	uint32_t apb1_div1 = TIM_GetClock(TIM3);
	uint32_t apb2_div1 = TIM_GetClock(TIM1);

	/* APB1 /2 (field 4), APB2 /4 (field 5): timers get 2 x PCLK */
	RCC->CFGR = (cfgr & ~mask) | (4U << RCC_CFGR_PPRE1) | (5U << RCC_CFGR_PPRE2);
	uint32_t apb1_div2 = TIM_GetClock(TIM3);
	uint32_t apb2_div4 = TIM_GetClock(TIM1);

	/* TIMPRE = 1, APB1 /4: HCLK. APB2 /8 (field 6): 4 x PCLK */
	RCC->CFGR = (cfgr & ~mask) | (5U << RCC_CFGR_PPRE1) | (6U << RCC_CFGR_PPRE2);
	RCC->DCKCFGR = dck | (1U << RCC_DCKCFGR_TIMPRE);
	uint32_t timpre_apb1 = TIM_GetClock(TIM3);
	uint32_t timpre_apb2 = TIM_GetClock(TIM1);

	RCC->DCKCFGR = dck;
	RCC->CFGR = cfgr;

	CHECK(apb1_div1 == 16000000U,     "APB1 /1: TIM3 clock not PCLK1 (16 MHz)");
	CHECK(apb2_div1 == 16000000U,     "APB2 /1: TIM1 clock not PCLK2 (16 MHz)");
	CHECK(apb1_div2 == 16000000U,     "APB1 /2: TIM3 clock not 2 x PCLK1 (16 MHz)");
	CHECK(apb2_div4 == 8000000U,      "APB2 /4: TIM1 clock not 2 x PCLK2 (8 MHz)");
	CHECK(timpre_apb1 == 16000000U,   "TIMPRE, APB1 /4: TIM3 clock not HCLK (16 MHz)");
	CHECK(timpre_apb2 == 8000000U,    "TIMPRE, APB2 /8: TIM1 clock not 4 x PCLK2 (8 MHz)");
	CHECK(TIM_GetClock((TIM_RegDef_t *)SPI1) == 0U, "unknown timer: clock not 0");
}

static void test_pwm_config_channel(void) {
	tim_fresh(TIM3);
	tim_setup(TIM3, TEST_PSC, TEST_ARR);

	CHECK(pwm_channel(TIM3, TIM_CHANNEL_1, TIM_PWM_MODE1, 10, TIM_PWM_POLARITY_HIGH) == DRV_OK, "CH1 rejected");
	CHECK(pwm_channel(TIM3, TIM_CHANNEL_2, TIM_PWM_MODE2, 20, TIM_PWM_POLARITY_LOW)  == DRV_OK, "CH2 rejected");
	CHECK(pwm_channel(TIM3, TIM_CHANNEL_3, TIM_PWM_MODE1, 30, TIM_PWM_POLARITY_LOW)  == DRV_OK, "CH3 rejected");
	CHECK(pwm_channel(TIM3, TIM_CHANNEL_4, TIM_PWM_MODE2, 40, TIM_PWM_POLARITY_HIGH) == DRV_OK, "CH4 rejected");

	/* PWM1 = OCxM 110 + OCxPE: 0x68, PWM2 = OCxM 111 + OCxPE: 0x78 */
	CHECK(TIM3->CCMR[0] == 0x7868U, "CCMR1 expected 0x7868 (CH1 PWM1, CH2 PWM2, preload)");
	CHECK(TIM3->CCMR[1] == 0x7868U, "CCMR2 expected 0x7868 (CH3 PWM1, CH4 PWM2, preload)");

	CHECK(TIM3->CCR[0] == 10U && TIM3->CCR[1] == 20U &&
	      TIM3->CCR[2] == 30U && TIM3->CCR[3] == 40U, "CCR1..CCR4 not written");

	/* CC2P and CC3P set, no CCxE yet */
	CHECK(TIM3->CCER == ((1U << 5) | (1U << 9)), "CCER expected CC2P | CC3P, outputs off");

	/* Re-config of one channel must not touch its neighbour */
	pwm_channel(TIM3, TIM_CHANNEL_2, TIM_PWM_MODE1, 21, TIM_PWM_POLARITY_HIGH);
	CHECK(TIM3->CCMR[0] == 0x6868U,              "CH2 re-config: CCMR1 expected 0x6868");
	CHECK(TIM3->CCER == (1U << 9),               "CH2 re-config: CC2P not cleared or CC3P lost");
}

static void test_pwm_rejects_bad_channel(void) {
	tim_fresh(TIM3);
	tim_fresh(TIM9);
	tim_fresh(TIM10);
	tim_fresh(TIM6);

	CHECK(pwm_channel(TIM3, 0, TIM_PWM_MODE1, 0, 0) == DRV_ERROR,  "TIM3 channel 0 accepted");
	CHECK(pwm_channel(TIM3, 5, TIM_PWM_MODE1, 0, 0) == DRV_ERROR,  "TIM3 channel 5 accepted");
	CHECK(pwm_channel(TIM3, TIM_CHANNEL_1, 5, 0, 0) == DRV_ERROR,  "Mode 5 accepted");
	CHECK(pwm_channel(TIM9, TIM_CHANNEL_3, TIM_PWM_MODE1, 0, 0) == DRV_ERROR,  "TIM9 channel 3 accepted (has 2)");
	CHECK(pwm_channel(TIM10, TIM_CHANNEL_2, TIM_PWM_MODE1, 0, 0) == DRV_ERROR, "TIM10 channel 2 accepted (has 1)");
	CHECK(pwm_channel(TIM6, TIM_CHANNEL_1, TIM_PWM_MODE1, 0, 0) == DRV_ERROR,  "TIM6 channel 1 accepted (has none)");
	CHECK(TIM_PWM_Start(TIM10, TIM_CHANNEL_2) == DRV_ERROR,        "TIM_PWM_Start on TIM10 channel 2 accepted");

	CHECK(TIM3->CCMR[0] == 0U && TIM9->CCMR[1] == 0U && TIM10->CCER == 0U,
	      "a rejected call changed registers");

	CHECK(pwm_channel(TIM9, TIM_CHANNEL_2, TIM_PWM_MODE1, 0, 0) == DRV_OK,  "TIM9 channel 2 rejected");
	CHECK(pwm_channel(TIM10, TIM_CHANNEL_1, TIM_PWM_MODE1, 0, 0) == DRV_OK, "TIM10 channel 1 rejected");

	TIM_DeInit(TIM9);
	TIM_DeInit(TIM10);
	TIM_PeriClockControl(TIM9, DRV_DISABLE);
	TIM_PeriClockControl(TIM10, DRV_DISABLE);
	TIM_PeriClockControl(TIM6, DRV_DISABLE);
}

static void test_pwm_start_stop(void) {
	tim_fresh(TIM3);
	tim_setup(TIM3, TEST_PSC, TEST_ARR);
	pwm_channel(TIM3, TIM_CHANNEL_1, TIM_PWM_MODE1, 10, TIM_PWM_POLARITY_HIGH);
	pwm_channel(TIM3, TIM_CHANNEL_2, TIM_PWM_MODE1, 20, TIM_PWM_POLARITY_HIGH);

	CHECK(TIM_PWM_Start(TIM3, TIM_CHANNEL_1) == DRV_OK, "Start CH1 failed");
	CHECK(TIM_PWM_Start(TIM3, TIM_CHANNEL_2) == DRV_OK, "Start CH2 failed");
	CHECK((TIM3->CCER & 0x1111U) == 0x0011U,          "CC1E and CC2E expected on, CC3E/CC4E off");
	CHECK(TIM3->CR1 & (1U << TIM_CR1_CEN),            "counter not started");

	TIM_PWM_Stop(TIM3, TIM_CHANNEL_1);
	CHECK((TIM3->CCER & 0x1111U) == 0x0010U,          "Stop CH1: CC1E still on or CC2E lost");
	CHECK(TIM3->CR1 & (1U << TIM_CR1_CEN),            "Stop CH1 stopped the counter while CH2 is on");

	TIM_PWM_Stop(TIM3, TIM_CHANNEL_2);
	CHECK((TIM3->CR1 & (1U << TIM_CR1_CEN)) == 0U,    "counter still running after the last channel stopped");

	/* TIM1 needs MOE, or the outputs stay off */
	tim_fresh(TIM1);
	tim_setup(TIM1, TEST_PSC, TEST_ARR);
	pwm_channel(TIM1, TIM_CHANNEL_1, TIM_PWM_MODE1, 10, TIM_PWM_POLARITY_HIGH);
	TIM_PWM_Start(TIM1, TIM_CHANNEL_1);
	CHECK(TIM1->BDTR & (1U << TIM_BDTR_MOE),          "TIM1: MOE not set by Start");
	TIM_PWM_Stop(TIM1, TIM_CHANNEL_1);
	CHECK((TIM1->BDTR & (1U << TIM_BDTR_MOE)) == 0U,  "TIM1: MOE still set after the last Stop");

	TIM_DeInit(TIM1);
	TIM_PeriClockControl(TIM1, DRV_DISABLE);
}

static void test_counter_runs(void) {
	tim_fresh(TIM3);
	tim_setup(TIM3, TEST_PSC, 999U);   // 1 ms period

	TIM_PeripheralControl(TIM3, DRV_ENABLE);
	uint32_t c0 = TIM3->CNT;
	test_delay_ms(1);
	uint32_t c1 = TIM3->CNT;

	CHECK(c0 != c1, "CNT does not move");
	CHECK(test_wait_reg(&TIM3->SR, 1U << TIM_SR_UIF, 1, 5U), "no update event within 5 ms (period 1 ms)");

	/* 1 MHz counter: 10 ms of cycles must give about 10000 ticks */
	TIM_PeripheralControl(TIM3, DRV_DISABLE);
	tim_setup(TIM3, TEST_PSC, 0xFFFFU);
	TIM_PeripheralControl(TIM3, DRV_ENABLE);
	test_delay_ms(10);
	uint32_t ticks = TIM3->CNT;
	TIM_PeripheralControl(TIM3, DRV_DISABLE);

	printf("    10 ms = %lu ticks (1 MHz expected)\n", (unsigned long)ticks);
	CHECK(ticks >= 9900U && ticks <= 10200U, "counter clock not 1 MHz with Prescaler 15 at 16 MHz");
}

static void test_pwm_pin_output(void) {
	uint32_t high, low, bad;

	tim_fresh(TIM3);
	tim_setup(TIM3, TEST_PSC, TEST_ARR);
	pwm_channel(TIM3, TIM_CHANNEL_1, TIM_PWM_MODE1, 25, TIM_PWM_POLARITY_HIGH);
	pwm_pin_on();
	TIM_PWM_Start(TIM3, TIM_CHANNEL_1);

	/* 25 %: pin high while CNT < 25 */
	sample_pwm(25, TEST_ARR, 0, &high, &low, &bad);
	printf("    25%%: high %lu, low %lu, mismatch %lu\n",
	       (unsigned long)high, (unsigned long)low, (unsigned long)bad);
	CHECK(high > 0U && low > 0U, "25%: pin does not toggle");
	CHECK(bad == 0U,             "25%: pin level does not follow CNT < CCR1");

	/* 75 % through SetPulse, used from the next period */
	TIM_PWM_SetPulse(TIM3, TIM_CHANNEL_1, 75);
	test_delay_ms(1);
	sample_pwm(75, TEST_ARR, 0, &high, &low, &bad);
	CHECK(bad == 0U,             "75%: pin level does not follow the new pulse");
	CHECK(high > low,            "75%: pin not high most of the time");

	/* 0 % and 100 % */
	TIM_PWM_SetPulse(TIM3, TIM_CHANNEL_1, 0);
	test_delay_ms(1);
	sample_pwm(0, TEST_ARR, 0, &high, &low, &bad);
	CHECK(high == 0U,            "Pulse 0: pin went high");

	TIM_PWM_SetPulse(TIM3, TIM_CHANNEL_1, TEST_ARR + 1U);
	test_delay_ms(1);
	sample_pwm(TEST_ARR + 1U, TEST_ARR, 0, &high, &low, &bad);
	CHECK(low == 0U,             "Pulse = Period + 1: pin went low");

	/* Polarity low inverts the output */
	TIM_PWM_Stop(TIM3, TIM_CHANNEL_1);
	tim_setup(TIM3, TEST_PSC, TEST_ARR);
	pwm_channel(TIM3, TIM_CHANNEL_1, TIM_PWM_MODE1, 25, TIM_PWM_POLARITY_LOW);
	TIM_PWM_Start(TIM3, TIM_CHANNEL_1);
	sample_pwm(25, TEST_ARR, 1, &high, &low, &bad);
	CHECK(high > 0U && low > 0U, "polarity low: pin does not toggle");
	CHECK(bad == 0U,             "polarity low: pin not inverted");

	TIM_PWM_Stop(TIM3, TIM_CHANNEL_1);
	pwm_pin_off();
}

void test_suite_tim(void) {
	test_suite_begin("tim");

	test_run(test_init_registers,          "tim_init_registers");
	test_run(test_init_rejects_bad_period, "tim_init_rejects_bad_period");
	test_run(test_get_clock,               "tim_get_clock");
	test_run(test_pwm_config_channel,      "tim_pwm_config_channel");
	test_run(test_pwm_rejects_bad_channel, "tim_pwm_rejects_bad_channel");
	test_run(test_pwm_start_stop,          "tim_pwm_start_stop");
	test_run(test_counter_runs,            "tim_counter_runs");
	test_run(test_pwm_pin_output,          "tim_pwm_pin_output");

	TIM_DeInit(TIM3);
	TIM_PeriClockControl(TIM3, DRV_DISABLE);
}
