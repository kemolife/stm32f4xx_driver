/*
 * stm32f446xx_gpio.c
 *
 *  Created on: 5 Sept 2026
 *      Author: vitaliiantoniuk
 */

#include <stddef.h>
#include "stm32f446xx_gpio.h"

/******************************************************************************************
 * @fn                 - GPIO_PeriClockControl
 *
 * @brief              - This function enables or disables peripheral clock for the given GPIO port
 *
 * @param[in]          - base address of the gpio peripheral
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - none
 *
 ******************************************************************************************/
void GPIO_PeriClockControl(GPIO_RegDef_t *pGPIOx, DRV_State_t State){
	if (State == DRV_ENABLE) {
		if (pGPIOx == GPIOA) {
			GPIOA_PCLK_EN();
		} else if (pGPIOx == GPIOB) {
			GPIOB_PCLK_EN();
		} else if (pGPIOx == GPIOC) {
			GPIOC_PCLK_EN();
		} else if (pGPIOx == GPIOD) {
			GPIOD_PCLK_EN();
		} else if (pGPIOx == GPIOE) {
			GPIOE_PCLK_EN();
		} else if (pGPIOx == GPIOF) {
			GPIOF_PCLK_EN();
		} else if (pGPIOx == GPIOG) {
			GPIOG_PCLK_EN();
		} else if (pGPIOx == GPIOH) {
			GPIOH_PCLK_EN();
		}
	}else {
		if (pGPIOx == GPIOA) {
			GPIOA_PCLK_DI();
		} else if (pGPIOx == GPIOB) {
			GPIOB_PCLK_DI();
		} else if (pGPIOx == GPIOC) {
			GPIOC_PCLK_DI();
		} else if (pGPIOx == GPIOD) {
			GPIOD_PCLK_DI();
		} else if (pGPIOx == GPIOE) {
			GPIOE_PCLK_DI();
		} else if (pGPIOx == GPIOF) {
			GPIOF_PCLK_DI();
		} else if (pGPIOx == GPIOG) {
			GPIOG_PCLK_DI();
		} else if (pGPIOx == GPIOH) {
			GPIOH_PCLK_DI();
		}
	}
}

/******************************************************************************************
 * @fn                 - GPIO_Init
 *
 * @brief              - Initializes the given GPIO port and pin with specified configurations
 *
 * @param[in]          - pointer to the GPIO Handle structure containing base address and pin config
 *
 * @return             - DRV_OK, or DRV_ERROR for a bad argument (NULL handle, Instance
 *                       not GPIOA..GPIOH, PinNumber above 15, Mode above GPIO_MODE_IT_RFT).
 *                       On DRV_ERROR no register is touched
 *
 * @Note               - MODER is written last. Every other field (AF, type, speed, pull,
 *                       start level) is ready before the pin starts to drive, so the
 *                       pad never shows a wrong state for a moment.
 *                       Each register is changed with one write (read, change, write).
 *                       Interrupt modes (GPIO_MODE_IT_*) also configure the pin as input,
 *                       route the pin to its EXTI line and unmask the line. The NVIC
 *                       line still has to be enabled with GPIO_IRQInterruptConfig.
 *                       Not safe to call from interrupt handlers: the port registers are
 *                       shared by all 16 pins, and an interrupt that changes another pin
 *                       of the same port between our read and write loses its change
 *
 ******************************************************************************************/
DRV_Status_t GPIO_Init(GPIO_Handle_t *pGPIOHandle){
	if (pGPIOHandle == NULL) {
		return DRV_ERROR;
	}

	GPIO_RegDef_t *pGPIOx = pGPIOHandle->Instance;
	GPIO_PinConfig_t *cfg = &pGPIOHandle->Config;
	uintptr_t port_offset = (uintptr_t)pGPIOx - (uintptr_t)GPIOA;

	// GPIOA..GPIOH sit 0x400 apart, so a valid port is a multiple of 0x400 from GPIOA.
	// (A pointer below GPIOA wraps to a huge offset and fails the range check too.)
	if ((port_offset > ((uintptr_t)GPIOH - (uintptr_t)GPIOA)) || ((port_offset % 0x400U) != 0U)) {
		return DRV_ERROR;
	}
	// Above 15 the 2-bit fields land on the wrong pin; at 32 and up 1U << pin is UB
	if (cfg->PinNumber > 15U) {
		return DRV_ERROR;
	}
	// Above IT_RFT would silently become "interrupt with no edges"
	if (cfg->Mode > GPIO_MODE_IT_RFT) {
		return DRV_ERROR;
	}

	uint32_t pin_num = cfg->PinNumber;
	uint32_t pin_bit = (1U << pin_num);
	uint32_t shift2 = 2U * pin_num;              // 2-bit fields: MODER, OSPEEDR, PUPDR
	uint32_t reg;

	// Interrupt modes use MODER = 00 (input). Without this a pin that was an output
	// before stays an output, and the EXTI line only sees the level we drive ourselves.
	uint32_t moder_val = (cfg->Mode <= GPIO_MODE_ANALOG) ? (uint32_t)cfg->Mode
	                                                     : (uint32_t)GPIO_MODE_IN;

	// 1. Alternate function (AFR[0] pins 0..7, AFR[1] pins 8..15)
	if (cfg->Mode == GPIO_MODE_ALTFN) {
		uint32_t idx = pin_num / 8U;
		uint32_t shift4 = 4U * (pin_num % 8U);

		reg = pGPIOx->AFR[idx];
		reg &= ~(0xFU << shift4);
		reg |= (((uint32_t)cfg->AltFunMode & 0xFU) << shift4);
		pGPIOx->AFR[idx] = reg;
	}

	// 2. Output type (push-pull or open-drain)
	reg = pGPIOx->OTYPER;
	reg &= ~pin_bit;
	reg |= (((uint32_t)cfg->OPType & 0x1U) << pin_num);
	pGPIOx->OTYPER = reg;

	// 3. Speed
	reg = pGPIOx->OSPEEDR;
	reg &= ~(0x3U << shift2);
	reg |= (((uint32_t)cfg->Speed & 0x3U) << shift2);
	pGPIOx->OSPEEDR = reg;

	// 4. Pull-up / pull-down
	reg = pGPIOx->PUPDR;
	reg &= ~(0x3U << shift2);
	reg |= (((uint32_t)cfg->PuPdControl & 0x3U) << shift2);
	pGPIOx->PUPDR = reg;

	// 5. Start level. ODR also latches while the pin is still an input, so the
	//    pin drives this level from the first cycle it becomes an output.
	if (cfg->Mode == GPIO_MODE_OUT) {
		if (cfg->OutputLevel == GPIO_PIN_SET) {
			pGPIOx->BSRR = pin_bit;              // BS[15:0]: set
		} else {
			pGPIOx->BSRR = (pin_bit << 16U);     // BR[31:16]: reset
		}
	}

	// 6. Mode, last: from here the pin is live
	reg = pGPIOx->MODER;
	reg &= ~(0x3U << shift2);
	reg |= (moder_val << shift2);
	pGPIOx->MODER = reg;

	// 7. EXTI, once the pin is a stable input
	if (cfg->Mode > GPIO_MODE_ANALOG) {
		uint32_t idx = pin_num / 4U;
		uint32_t shift4 = 4U * (pin_num % 4U);
		// EXTICR port code: 0 = A, 1 = B ... 7 = H. Ports are 0x400 apart, so it is
		// the distance from GPIOA divided by 0x400 (checked at the top).
		uint32_t portcode = (uint32_t)(port_offset / 0x400U);

		// Mask the line while it is changed, so a half-done setup cannot fire
		EXTI->IMR &= ~pin_bit;

		reg = EXTI->RTSR;
		if ((cfg->Mode == GPIO_MODE_IT_RT) || (cfg->Mode == GPIO_MODE_IT_RFT)) {
			reg |= pin_bit;
		} else {
			reg &= ~pin_bit;
		}
		EXTI->RTSR = reg;

		reg = EXTI->FTSR;
		if ((cfg->Mode == GPIO_MODE_IT_FT) || (cfg->Mode == GPIO_MODE_IT_RFT)) {
			reg |= pin_bit;
		} else {
			reg &= ~pin_bit;
		}
		EXTI->FTSR = reg;

		// configure system configuration controller (the enable macro waits out
		// the errata clock-enable delay before EXTICR is read)
		SYSCFG_PCLK_EN();
		reg = SYSCFG->EXTICR[idx];
		reg &= ~(0xFU << shift4);
		reg |= (portcode << shift4);
		SYSCFG->EXTICR[idx] = reg;

		// Drop an edge latched during the setup (old port, mode change), then unmask
		EXTI->PR = pin_bit;                      // rc_w1
		EXTI->IMR |= pin_bit;
	}

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - GPIO_DeInit
 *
 * @brief              - Resets all registers of a given GPIO port back to their reset values
 *
 * @param[in]          - base address of the gpio peripheral
 *
 * @return             - none
 *
 * @Note               - Uses the RCC peripheral reset registers
 *
 ******************************************************************************************/
void GPIO_DeInit(GPIO_RegDef_t *pGPIOx){
	if (pGPIOx == GPIOA) {
		GPIOA_REG_RESET();
	} else if (pGPIOx == GPIOB) {
		GPIOB_REG_RESET();
	} else if (pGPIOx == GPIOC) {
		GPIOC_REG_RESET();
	} else if (pGPIOx == GPIOD) {
		GPIOD_REG_RESET();
	} else if (pGPIOx == GPIOE) {
		GPIOE_REG_RESET();
	} else if (pGPIOx == GPIOF) {
		GPIOF_REG_RESET();
	} else if (pGPIOx == GPIOG) {
		GPIOG_REG_RESET();
	} else if (pGPIOx == GPIOH) {
		GPIOH_REG_RESET();
	}
}

/******************************************************************************************
 * @fn                 - GPIO_ReadFromInputPin
 *
 * @brief              - Reads the digital state of a specific pin on a given GPIO port
 *
 * @param[in]          - base address of the gpio peripheral
 * @param[in]          - pin number to read from (0 to 15)
 *
 * @return             - 0 or 1
 *
 * @Note               - none
 *
 ******************************************************************************************/
uint8_t GPIO_ReadFromInputPin(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber) {
	uint8_t value;
	value = (uint8_t )((pGPIOx->IDR >> PinNumber) & 0x00000001);

	return value;
}

/******************************************************************************************
 * @fn                 - GPIO_ReadFromInputPort
 *
 * @brief              - Reads the digital state of an entire GPIO port
 *
 * @param[in]          - base address of the gpio peripheral
 *
 * @return             - 16-bit value representing the entire port status
 *
 * @Note               - none
 *
 ******************************************************************************************/
uint16_t GPIO_ReadFromInputPort(GPIO_RegDef_t *pGPIOx){
	uint16_t value;
	value = (uint16_t) pGPIOx->IDR;

	return value;
}

/******************************************************************************************
 * @fn                 - GPIO_WriteToOutputPin
 *
 * @brief              - Writes a digital value (HIGH or LOW) to a specific pin on a GPIO port
 *
 * @param[in]          - base address of the gpio peripheral
 * @param[in]          - pin number to write to (0 to 15)
 * @param[in]          - output value (GPIO_PIN_SET or GPIO_PIN_RESET)
 *
 * @return             - none
 *
 * @Note               - uses BSRR: one write changes only this pin, so an interrupt that
 *                       writes another pin of the same port at the same moment cannot
 *                       undo this change (an ODR read-modify-write could)
 *
 ******************************************************************************************/
void GPIO_WriteToOutputPin(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber, uint8_t Value){
	if (Value == GPIO_PIN_SET) {
		pGPIOx->BSRR = (1U << PinNumber);            // BS[15:0]: set
	} else {
		pGPIOx->BSRR = (1U << (PinNumber + 16U));    // BR[31:16]: reset
	}
}

/******************************************************************************************
 * @fn                 - GPIO_WriteToOutputPort
 *
 * @brief              - Writes a complete 16-bit value to an entire GPIO port
 *
 * @param[in]          - base address of the gpio peripheral
 * @param[in]          - 16-bit value to write to the port output register
 *
 * @return             - none
 *
 * @Note               - none
 *
 ******************************************************************************************/
void GPIO_WriteToOutputPort(GPIO_RegDef_t *pGPIOx, uint16_t Value){
	pGPIOx->ODR = Value;
}

/******************************************************************************************
 * @fn                 - GPIO_ToggleOutputPin
 *
 * @brief              - Toggles the current output state of a specific pin on a GPIO port
 *
 * @param[in]          - base address of the gpio peripheral
 * @param[in]          - pin number to toggle (0 to 15)
 *
 * @return             - none
 *
 * @Note               - reads ODR, then writes BSRR once. Other pins of the port are never
 *                       written, so a concurrent change to them is not lost
 *
 ******************************************************************************************/
void GPIO_ToggleOutputPin(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber){
	uint32_t pin = (1U << PinNumber);

	if (pGPIOx->ODR & pin) {
		pGPIOx->BSRR = (pin << 16U);   // currently high: reset
	} else {
		pGPIOx->BSRR = pin;            // currently low: set
	}
}

/******************************************************************************************
 * @fn                 - GPIO_IRQInterruptConfig
 *
 * @brief              - Enables or disables the GPIO interrupt line in the NVIC
 *
 * @param[in]          - IRQ number, one of the IRQ_NO_* macros
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - same as NVIC_IRQInterruptConfig, kept so the GPIO API is complete
 *
 ******************************************************************************************/
void GPIO_IRQInterruptConfig(uint8_t IRQNumber, DRV_State_t State) {
	NVIC_IRQInterruptConfig(IRQNumber, State);
}

/******************************************************************************************
 * @fn                 - GPIO_IRQPriorityConfig
 *
 * @brief              - Sets the priority of the GPIO interrupt line
 *
 * @param[in]          - IRQ number, one of the IRQ_NO_* macros
 * @param[in]          - priority 0 (most urgent) .. 15 (least urgent)
 *
 * @return             - none
 *
 * @Note               - same as NVIC_IRQPriorityConfig, kept so the GPIO API is complete
 *
 ******************************************************************************************/
void GPIO_IRQPriorityConfig(uint8_t IRQNumber, uint32_t IRQPriority) {
	NVIC_IRQPriorityConfig(IRQNumber, IRQPriority);
}

/******************************************************************************************
 * @fn                 - GPIO_IRQHandling
 *
 * @brief              - Clears the pending interrupt status on the EXTI controller line
 *
 * @param[in]          - PinNumber: pin number processing the interrupt (0 to 15)
 *
 * @return             - none
 *
 * @Note               - Should be called inside the actual ISR vector handler.
 *                       Uses 'rc_w1' mechanics (Write-1-to-Clear).
 *
 ******************************************************************************************/
void GPIO_IRQHandling(uint8_t PinNumber)
{
    // Validate if the specific line is pending
    if (EXTI->PR & (1U << PinNumber))
    {
        // Clear the pending latch bit by writing a 1 to it
        EXTI->PR = (1U << PinNumber);
    }
}
