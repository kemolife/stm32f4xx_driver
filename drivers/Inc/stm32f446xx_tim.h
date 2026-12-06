/*
 * stm32f446xx_tim.h
 *
 *  Created on: 10 Oct 2026
 *  Author: vitaliiantoniuk
 *
 *  Timer driver: time base (counter, prescaler, period) and PWM output.
 *  Same idea as HAL_TIM_Base_Init / HAL_TIM_PWM_ConfigChannel /
 *  HAL_TIM_PWM_Start / __HAL_TIM_SET_COMPARE.
 *
 *  How a PWM signal is made (edge-aligned, counting up):
 *
 *    timer clock --[Prescaler + 1]--> counter clock
 *    CNT counts 0, 1, ... Period, then starts again at 0
 *    PWM mode 1: output is active while CNT < Pulse
 *
 *    PWM frequency = counter clock / (Period + 1)
 *    duty cycle    = Pulse / (Period + 1)
 *                    (Pulse = 0: always off, Pulse > Period: always on)
 *
 *  Example, 1 kHz with 256 brightness steps, timer clock 16 MHz:
 *    Prescaler = 16000000 / (1000 * 256) - 1 = 61, Period = 255
 */
#ifndef INC_STM32F446XX_TIM_H_
#define INC_STM32F446XX_TIM_H_

#include "stm32f446xx.h"

/**
 * @brief Timer time base configuration
 */
typedef struct {
    uint16_t Prescaler;           /* counter clock = timer clock / (Prescaler + 1)          */
    uint32_t Period;              /* counter counts 0..Period (ARR). 1..0xFFFF, TIM2/TIM5:  */
                                  /* 1..0xFFFFFFFF (32-bit counter)                         */
} TIM_Config_t;

typedef struct {
	TIM_RegDef_t *Instance;       /* timer base address (TIM1 ... TIM14)                    */
	TIM_Config_t Config;
} TIM_Handle_t;

/**
 * @brief PWM channel configuration
 */
typedef struct {
    uint8_t  Mode;                /* @TIM_PWM_Mode                                          */
    uint32_t Pulse;               /* start value of the compare register (CCRx), 0..Period+1 */
    uint8_t  Polarity;            /* @TIM_PWM_Polarity                                      */
} TIM_PWM_Config_t;

/*
 * @TIM_Channel
 * TIM1..TIM5, TIM8: channel 1..4. TIM9, TIM12: channel 1..2.
 * TIM10, TIM11, TIM13, TIM14: channel 1 only. TIM6, TIM7: no channels.
 */
#define TIM_CHANNEL_1                       1
#define TIM_CHANNEL_2                       2
#define TIM_CHANNEL_3                       3
#define TIM_CHANNEL_4                       4

/*
 * @TIM_PWM_Mode
 */
#define TIM_PWM_MODE1                       6  /* active while CNT < Pulse (the usual one) */
#define TIM_PWM_MODE2                       7  /* inactive while CNT < Pulse               */

/*
 * @TIM_PWM_Polarity
 */
#define TIM_PWM_POLARITY_HIGH               0  /* active = pin high (LED from pin to GND)  */
#define TIM_PWM_POLARITY_LOW                1  /* active = pin low  (LED from 3V3 to pin)  */

/*
 * TIM CR1 bit positions
 */
#define TIM_CR1_CEN                         0  /* Counter enable                          */
#define TIM_CR1_UDIS                        1  /* Update disable                          */
#define TIM_CR1_URS                         2  /* Update request source                   */
#define TIM_CR1_OPM                         3  /* One-pulse mode                          */
#define TIM_CR1_DIR                         4  /* Direction: 0 = up, 1 = down             */
#define TIM_CR1_CMS                         5  /* Center-aligned mode selection [6:5]     */
#define TIM_CR1_ARPE                        7  /* Auto-reload preload enable              */
#define TIM_CR1_CKD                         8  /* Clock division [9:8]                    */

/*
 * TIM DIER bit positions
 */
#define TIM_DIER_UIE                        0  /* Update interrupt enable                 */
#define TIM_DIER_CC1IE                      1  /* Capture/compare 1 interrupt enable      */

/*
 * TIM SR bit positions
 */
#define TIM_SR_UIF                          0  /* Update interrupt flag                   */
#define TIM_SR_CC1IF                        1  /* Capture/compare 1 interrupt flag        */

/*
 * TIM EGR bit positions
 */
#define TIM_EGR_UG                          0  /* Update generation                       */

/*
 * TIM CCMR1 / CCMR2 bit positions, output compare mode.
 * Shown for channel 1 (CCMR1) and channel 3 (CCMR2). Channel 2 and 4 use the
 * same fields 8 bits higher.
 */
#define TIM_CCMR_CCxS                       0  /* Capture/compare selection [1:0], 00 = output */
#define TIM_CCMR_OCxFE                      2  /* Output compare fast enable              */
#define TIM_CCMR_OCxPE                      3  /* Output compare preload enable           */
#define TIM_CCMR_OCxM                       4  /* Output compare mode [6:4]               */
#define TIM_CCMR_OCxCE                      7  /* Output compare clear enable             */

/*
 * TIM CCER bit positions, shown for channel 1. Channel n uses the same fields
 * 4 * (n - 1) bits higher.
 */
#define TIM_CCER_CCxE                       0  /* Capture/compare output enable           */
#define TIM_CCER_CCxP                       1  /* Capture/compare output polarity         */
#define TIM_CCER_CCxNE                      2  /* Complementary output enable (TIM1/TIM8) */
#define TIM_CCER_CCxNP                      3  /* Complementary output polarity           */

/*
 * TIM BDTR bit positions (TIM1 and TIM8 only)
 */
#define TIM_BDTR_MOE                       15  /* Main output enable                      */

/* ========================================================================== */
/*                       DRIVER API FOR TIM PERIPHERAL                        */
/* ========================================================================== */

/**
 * @brief  Enables or Disables peripheral clock for the given timer
 * @param  pTIMx: Base address of the timer (TIM1 ... TIM14)
 * @param  State: DRV_ENABLE or DRV_DISABLE
 */
void TIM_PeriClockControl(TIM_RegDef_t *pTIMx, DRV_State_t State);

/**
 * @brief  Sets up the time base: prescaler, period, counting up. The counter
 *         does not start yet
 * @param  pTIMHandle: Pointer to the timer handle
 * @return DRV_OK, or DRV_ERROR (unknown timer, Period 0, or Period above
 *         0xFFFF on a 16-bit timer)
 * @note   The peripheral clock must already be on
 */
DRV_Status_t TIM_Init(TIM_Handle_t *pTIMHandle);

/**
 * @brief  Resets every register of the timer to its reset value
 * @param  pTIMx: Base address of the timer
 */
void TIM_DeInit(TIM_RegDef_t *pTIMx);

/**
 * @brief  Starts or stops the counter (CR1 CEN bit)
 * @param  pTIMx: Base address of the timer
 * @param  State: DRV_ENABLE or DRV_DISABLE
 */
void TIM_PeripheralControl(TIM_RegDef_t *pTIMx, DRV_State_t State);

/**
 * @brief  Clock that feeds the timer's prescaler, in Hz
 * @param  pTIMx: Base address of the timer
 * @return Timer clock in Hz, 0 for an unknown timer
 * @note   Not the same as PCLK: when the APB divider is not 1, the timers
 *         get 2 x PCLK. At 180 MHz (PCLK1 = 45 MHz, PCLK2 = 90 MHz) the APB1
 *         timers run at 90 MHz and the APB2 timers at 180 MHz
 */
uint32_t TIM_GetClock(TIM_RegDef_t *pTIMx);

/**
 * @brief  Sets up one channel as a PWM output. The output stays off until
 *         TIM_PWM_Start
 * @param  pTIMHandle: Pointer to the timer handle (TIM_Init done)
 * @param  Channel: @TIM_Channel
 * @param  pPWMConfig: Mode, start pulse and polarity
 * @return DRV_OK, or DRV_ERROR (the timer has no such channel, or bad Mode)
 * @note   The pin must be set to the timer's alternate function with
 *         GPIO_Init, for example PA6 = TIM3_CH1 = AF2
 */
DRV_Status_t TIM_PWM_ConfigChannel(TIM_Handle_t *pTIMHandle, uint8_t Channel, TIM_PWM_Config_t *pPWMConfig);

/**
 * @brief  Turns the channel output on and starts the counter
 * @param  pTIMx: Base address of the timer
 * @param  Channel: @TIM_Channel
 * @return DRV_OK, or DRV_ERROR (the timer has no such channel)
 */
DRV_Status_t TIM_PWM_Start(TIM_RegDef_t *pTIMx, uint8_t Channel);

/**
 * @brief  Turns the channel output off. The counter stops when no channel
 *         of this timer is on any more
 * @param  pTIMx: Base address of the timer
 * @param  Channel: @TIM_Channel
 * @return DRV_OK, or DRV_ERROR (the timer has no such channel)
 * @note   The pin is no longer driven, its level comes from the GPIO pull.
 *         To keep an LED dark, use TIM_PWM_SetPulse(..., 0) instead
 */
DRV_Status_t TIM_PWM_Stop(TIM_RegDef_t *pTIMx, uint8_t Channel);

/**
 * @brief  Changes the duty cycle of a running channel
 * @param  pTIMx: Base address of the timer
 * @param  Channel: @TIM_Channel
 * @param  Pulse: 0 = always off, Period + 1 or more = always on
 * @note   The new value is used from the next period, so the signal never
 *         shows a broken pulse. Wrong channel numbers are ignored
 */
void TIM_PWM_SetPulse(TIM_RegDef_t *pTIMx, uint8_t Channel, uint32_t Pulse);

#endif /* INC_STM32F446XX_TIM_H_ */
