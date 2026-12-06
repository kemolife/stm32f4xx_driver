/*
 * stm32f446xx_tim.c
 *
 *  Created on: 10 Oct 2026
 *      Author: vitaliiantoniuk
 */

#include <stddef.h>
#include "stm32f446xx.h"

/*
 * What each timer has. The timers share one register layout, but they differ
 * in channel count, counter width and bus (RM0390 sections 16..19).
 */
typedef struct {
	TIM_RegDef_t *Instance;
	uint8_t       Channels;       /* number of capture/compare channels     */
	uint8_t       Is32Bit;        /* 1 = 32-bit counter and ARR (TIM2, TIM5) */
	uint8_t       OnAPB2;         /* 1 = clocked from APB2, 0 = from APB1    */
	uint8_t       Advanced;       /* 1 = TIM1/TIM8: outputs need BDTR MOE    */
} tim_info_t;

static const tim_info_t tim_table[] = {
	{ TIM1,  4, 0, 1, 1 },
	{ TIM2,  4, 1, 0, 0 },
	{ TIM3,  4, 0, 0, 0 },
	{ TIM4,  4, 0, 0, 0 },
	{ TIM5,  4, 1, 0, 0 },
	{ TIM6,  0, 0, 0, 0 },
	{ TIM7,  0, 0, 0, 0 },
	{ TIM8,  4, 0, 1, 1 },
	{ TIM9,  2, 0, 1, 0 },
	{ TIM10, 1, 0, 1, 0 },
	{ TIM11, 1, 0, 1, 0 },
	{ TIM12, 2, 0, 0, 0 },
	{ TIM13, 1, 0, 0, 0 },
	{ TIM14, 1, 0, 0, 0 },
};

/* CCxE of all four channels in CCER */
#define CCER_ALL_CCxE_MASK   ((1U << TIM_CCER_CCxE) | (1U << (TIM_CCER_CCxE + 4U)) | \
                              (1U << (TIM_CCER_CCxE + 8U)) | (1U << (TIM_CCER_CCxE + 12U)))

static const tim_info_t *tim_info(TIM_RegDef_t *pTIMx) {
	for (uint32_t i = 0; i < sizeof(tim_table) / sizeof(tim_table[0]); i++) {
		if (tim_table[i].Instance == pTIMx) {
			return &tim_table[i];
		}
	}
	return NULL;
}

/* Returns the timer info if the timer has this channel, NULL otherwise */
static const tim_info_t *tim_channel_info(TIM_RegDef_t *pTIMx, uint8_t Channel) {
	const tim_info_t *info = tim_info(pTIMx);

	if (info == NULL || Channel < TIM_CHANNEL_1 || Channel > info->Channels) {
		return NULL;
	}
	return info;
}

/******************************************************************************************
 * @fn                 - TIM_PeriClockControl
 *
 * @brief              - This function enables or disables peripheral clock for the given TIMx
 *
 * @param[in]          - base address of the timer
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - none
 *
 ******************************************************************************************/
void TIM_PeriClockControl(TIM_RegDef_t *pTIMx, DRV_State_t State) {
	if (State == DRV_ENABLE) {
		if (pTIMx == TIM1) {
			TIM1_PCLK_EN();
		} else if (pTIMx == TIM2) {
			TIM2_PCLK_EN();
		} else if (pTIMx == TIM3) {
			TIM3_PCLK_EN();
		} else if (pTIMx == TIM4) {
			TIM4_PCLK_EN();
		} else if (pTIMx == TIM5) {
			TIM5_PCLK_EN();
		} else if (pTIMx == TIM6) {
			TIM6_PCLK_EN();
		} else if (pTIMx == TIM7) {
			TIM7_PCLK_EN();
		} else if (pTIMx == TIM8) {
			TIM8_PCLK_EN();
		} else if (pTIMx == TIM9) {
			TIM9_PCLK_EN();
		} else if (pTIMx == TIM10) {
			TIM10_PCLK_EN();
		} else if (pTIMx == TIM11) {
			TIM11_PCLK_EN();
		} else if (pTIMx == TIM12) {
			TIM12_PCLK_EN();
		} else if (pTIMx == TIM13) {
			TIM13_PCLK_EN();
		} else if (pTIMx == TIM14) {
			TIM14_PCLK_EN();
		}
	} else {
		if (pTIMx == TIM1) {
			TIM1_PCLK_DI();
		} else if (pTIMx == TIM2) {
			TIM2_PCLK_DI();
		} else if (pTIMx == TIM3) {
			TIM3_PCLK_DI();
		} else if (pTIMx == TIM4) {
			TIM4_PCLK_DI();
		} else if (pTIMx == TIM5) {
			TIM5_PCLK_DI();
		} else if (pTIMx == TIM6) {
			TIM6_PCLK_DI();
		} else if (pTIMx == TIM7) {
			TIM7_PCLK_DI();
		} else if (pTIMx == TIM8) {
			TIM8_PCLK_DI();
		} else if (pTIMx == TIM9) {
			TIM9_PCLK_DI();
		} else if (pTIMx == TIM10) {
			TIM10_PCLK_DI();
		} else if (pTIMx == TIM11) {
			TIM11_PCLK_DI();
		} else if (pTIMx == TIM12) {
			TIM12_PCLK_DI();
		} else if (pTIMx == TIM13) {
			TIM13_PCLK_DI();
		} else if (pTIMx == TIM14) {
			TIM14_PCLK_DI();
		}
	}
}

/******************************************************************************************
 * @fn                 - TIM_Init
 *
 * @brief              - Sets up the time base of the given TIMx: prescaler and period,
 *                       counting up, edge-aligned
 *
 * @param[in]          - pointer to the TIM Handle structure
 *
 * @return             - DRV_OK, or DRV_ERROR for an unknown timer or a bad Period
 *
 * @Note               - writes the whole CR1, so the counter is stopped afterwards.
 *                       The clock must already be on
 *
 ******************************************************************************************/
DRV_Status_t TIM_Init(TIM_Handle_t *pTIMHandle) {
	const tim_info_t *info = tim_info(pTIMHandle->Instance);
	TIM_RegDef_t *pTIMx = pTIMHandle->Instance;

	// 1. Check the config. ARR = 0 stops the counter, and a 16-bit timer
	//    silently drops the upper bits of a bigger value.
	if (info == NULL || pTIMHandle->Config.Period == 0U) {
		return DRV_ERROR;
	}
	if (!info->Is32Bit && pTIMHandle->Config.Period > 0xFFFFU) {
		return DRV_ERROR;
	}

	// 2. Count up, edge-aligned, counter off. ARPE = 1 buffers ARR, so a new
	//    period is only used from the next update event.
	pTIMx->CR1 = (1U << TIM_CR1_ARPE);

	// 3. Prescaler and period
	pTIMx->PSC = pTIMHandle->Config.Prescaler;
	pTIMx->ARR = pTIMHandle->Config.Period;

	// 4. PSC is always buffered: it is only used after an update event. UG
	//    makes that event now and also resets the counter to 0.
	pTIMx->EGR = (1U << TIM_EGR_UG);

	// 5. UG also sets the update flag. Clear it, so it does not look like a
	//    real overflow. SR bits are cleared by writing 0, writing 1 does nothing.
	pTIMx->SR = ~(1U << TIM_SR_UIF);

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - TIM_DeInit
 *
 * @brief              - Resets all registers of the given TIMx to their reset values
 *
 * @param[in]          - base address of the timer
 *
 * @return             - none
 *
 * @Note               - uses the RCC reset line, so the clock enable bit stays as it is
 *
 ******************************************************************************************/
void TIM_DeInit(TIM_RegDef_t *pTIMx) {
	if (pTIMx == TIM1) {
		TIM1_REG_RESET();
	} else if (pTIMx == TIM2) {
		TIM2_REG_RESET();
	} else if (pTIMx == TIM3) {
		TIM3_REG_RESET();
	} else if (pTIMx == TIM4) {
		TIM4_REG_RESET();
	} else if (pTIMx == TIM5) {
		TIM5_REG_RESET();
	} else if (pTIMx == TIM6) {
		TIM6_REG_RESET();
	} else if (pTIMx == TIM7) {
		TIM7_REG_RESET();
	} else if (pTIMx == TIM8) {
		TIM8_REG_RESET();
	} else if (pTIMx == TIM9) {
		TIM9_REG_RESET();
	} else if (pTIMx == TIM10) {
		TIM10_REG_RESET();
	} else if (pTIMx == TIM11) {
		TIM11_REG_RESET();
	} else if (pTIMx == TIM12) {
		TIM12_REG_RESET();
	} else if (pTIMx == TIM13) {
		TIM13_REG_RESET();
	} else if (pTIMx == TIM14) {
		TIM14_REG_RESET();
	}
}

/******************************************************************************************
 * @fn                 - TIM_PeripheralControl
 *
 * @brief              - Starts or stops the counter of the given TIMx (CR1 CEN bit)
 *
 * @param[in]          - base address of the timer
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - stopping keeps the counter value, starting goes on from there
 *
 ******************************************************************************************/
void TIM_PeripheralControl(TIM_RegDef_t *pTIMx, DRV_State_t State) {
	if (State == DRV_ENABLE) {
		pTIMx->CR1 |= (1U << TIM_CR1_CEN);
	} else {
		pTIMx->CR1 &= ~(1U << TIM_CR1_CEN);
	}
}

/******************************************************************************************
 * @fn                 - TIM_GetClock
 *
 * @brief              - Calculates the clock that feeds the prescaler of the given TIMx
 *
 * @param[in]          - base address of the timer
 *
 * @return             - timer clock in Hz, 0 for an unknown timer
 *
 * @Note               - RM0390 section 6.2: the timers sit behind an extra x2
 *                       multiplier. With the reset value TIMPRE = 0:
 *
 *                         APB divider 1:      timer clock = PCLK
 *                         APB divider 2..16:  timer clock = 2 x PCLK
 *
 *                       With TIMPRE = 1 (RCC DCKCFGR):
 *
 *                         APB divider 1, 2, 4: timer clock = HCLK
 *                         APB divider 8, 16:   timer clock = 4 x PCLK
 *
 ******************************************************************************************/
uint32_t TIM_GetClock(TIM_RegDef_t *pTIMx) {
	const tim_info_t *info = tim_info(pTIMx);

	if (info == NULL) {
		return 0U;
	}

	// Raw APB prescaler field: 0..3 = /1, 4 = /2, 5 = /4, 6 = /8, 7 = /16
	uint32_t ppre;
	uint32_t pclk;
	if (info->OnAPB2) {
		ppre = (RCC->CFGR >> RCC_CFGR_PPRE2) & 0x7U;
		pclk = RCC_GetPCLK2Value();
	} else {
		ppre = (RCC->CFGR >> RCC_CFGR_PPRE1) & 0x7U;
		pclk = RCC_GetPCLK1Value();
	}

	if (RCC->DCKCFGR & (1U << RCC_DCKCFGR_TIMPRE)) {
		return (ppre <= 5U) ? RCC_GetHCLKValue() : 4U * pclk;
	}
	return (ppre < 4U) ? pclk : 2U * pclk;
}

/******************************************************************************************
 * @fn                 - TIM_PWM_ConfigChannel
 *
 * @brief              - Sets up one channel of the given timer as a PWM output
 *
 * @param[in]          - pointer to the TIM Handle structure
 * @param[in]          - channel number, TIM_CHANNEL_1 ... TIM_CHANNEL_4
 * @param[in]          - pointer to the PWM channel configuration
 *
 * @return             - DRV_OK, or DRV_ERROR when the timer has no such channel or
 *                       the Mode is unknown
 *
 * @Note               - CCMR1 holds channel 1 (bits 7:0) and 2 (bits 15:8),
 *                       CCMR2 holds channel 3 and 4 the same way.
 *                       CCER has 4 bits per channel: channel n starts at bit 4*(n-1)
 *
 ******************************************************************************************/
DRV_Status_t TIM_PWM_ConfigChannel(TIM_Handle_t *pTIMHandle, uint8_t Channel, TIM_PWM_Config_t *pPWMConfig) {
	TIM_RegDef_t *pTIMx = pTIMHandle->Instance;

	if (tim_channel_info(pTIMx, Channel) == NULL) {
		return DRV_ERROR;
	}
	if (pPWMConfig->Mode != TIM_PWM_MODE1 && pPWMConfig->Mode != TIM_PWM_MODE2) {
		return DRV_ERROR;
	}

	uint32_t index      = (uint32_t)Channel - 1U;
	uint32_t ccmr_shift = 8U * (index % 2U);
	uint32_t ccer_shift = 4U * index;
	volatile uint32_t *ccmr = &pTIMx->CCMR[index / 2U];

	// 1. Output off while the channel is changed
	pTIMx->CCER &= ~(1U << (ccer_shift + TIM_CCER_CCxE));

	// 2. Channel as output (CCxS = 00), PWM mode, preload on. With preload a new
	//    Pulse is used from the next period, so a pulse is never cut in half.
	uint32_t mode = ((uint32_t)pPWMConfig->Mode << TIM_CCMR_OCxM) | (1U << TIM_CCMR_OCxPE);
	*ccmr = (*ccmr & ~(0xFFU << ccmr_shift)) | (mode << ccmr_shift);

	// 3. Start pulse. With preload on it waits in the buffer: TIM_PWM_Start
	//    makes an update event that loads it.
	pTIMx->CCR[index] = pPWMConfig->Pulse;

	// 4. Polarity
	pTIMx->CCER &= ~(1U << (ccer_shift + TIM_CCER_CCxP));
	pTIMx->CCER |= (uint32_t)(pPWMConfig->Polarity & 0x01) << (ccer_shift + TIM_CCER_CCxP);

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - TIM_PWM_Start
 *
 * @brief              - Turns on the output of one channel and starts the counter
 *
 * @param[in]          - base address of the timer
 * @param[in]          - channel number, TIM_CHANNEL_1 ... TIM_CHANNEL_4
 *
 * @return             - DRV_OK, or DRV_ERROR when the timer has no such channel
 *
 * @Note               - if the counter is not running yet, an update event first
 *                       loads the buffered Pulse and Period, so the first period is
 *                       already right. A running counter is not touched, so the
 *                       other channels of the timer do not glitch
 *
 ******************************************************************************************/
DRV_Status_t TIM_PWM_Start(TIM_RegDef_t *pTIMx, uint8_t Channel) {
	const tim_info_t *info = tim_channel_info(pTIMx, Channel);

	if (info == NULL) {
		return DRV_ERROR;
	}

	// 1. Channel output on
	pTIMx->CCER |= (1U << (4U * ((uint32_t)Channel - 1U) + TIM_CCER_CCxE));

	// 2. TIM1/TIM8 have one more switch for all outputs (made for motor
	//    control, so a fault can turn every output off at once)
	if (info->Advanced) {
		pTIMx->BDTR |= (1U << TIM_BDTR_MOE);
	}

	// 3. Load the buffers and start the counter
	if (!(pTIMx->CR1 & (1U << TIM_CR1_CEN))) {
		pTIMx->EGR = (1U << TIM_EGR_UG);
		pTIMx->SR = ~(1U << TIM_SR_UIF);
		pTIMx->CR1 |= (1U << TIM_CR1_CEN);
	}

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - TIM_PWM_Stop
 *
 * @brief              - Turns off the output of one channel
 *
 * @param[in]          - base address of the timer
 * @param[in]          - channel number, TIM_CHANNEL_1 ... TIM_CHANNEL_4
 *
 * @return             - DRV_OK, or DRV_ERROR when the timer has no such channel
 *
 * @Note               - the timer no longer drives the pin, so its level comes from
 *                       the GPIO pull-up/pull-down. To keep an LED dark but driven,
 *                       use TIM_PWM_SetPulse(..., 0) instead. The counter stops when
 *                       the last channel is turned off
 *
 ******************************************************************************************/
DRV_Status_t TIM_PWM_Stop(TIM_RegDef_t *pTIMx, uint8_t Channel) {
	const tim_info_t *info = tim_channel_info(pTIMx, Channel);

	if (info == NULL) {
		return DRV_ERROR;
	}

	pTIMx->CCER &= ~(1U << (4U * ((uint32_t)Channel - 1U) + TIM_CCER_CCxE));

	if ((pTIMx->CCER & CCER_ALL_CCxE_MASK) == 0U) {
		if (info->Advanced) {
			pTIMx->BDTR &= ~(1U << TIM_BDTR_MOE);
		}
		pTIMx->CR1 &= ~(1U << TIM_CR1_CEN);
	}

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - TIM_PWM_SetPulse
 *
 * @brief              - Changes the duty cycle of one channel
 *
 * @param[in]          - base address of the timer
 * @param[in]          - channel number, TIM_CHANNEL_1 ... TIM_CHANNEL_4
 * @param[in]          - new pulse: 0 = always off, Period + 1 or more = always on
 *
 * @return             - none
 *
 * @Note               - duty cycle = Pulse / (Period + 1). Safe to call at any time:
 *                       with preload on the new value starts with the next period
 *
 ******************************************************************************************/
void TIM_PWM_SetPulse(TIM_RegDef_t *pTIMx, uint8_t Channel, uint32_t Pulse) {
	if (tim_channel_info(pTIMx, Channel) == NULL) {
		return;
	}
	pTIMx->CCR[Channel - 1U] = Pulse;
}
