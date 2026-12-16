/*
 * stm32f446xx_uart.c
 *
 *  Created on: 28 Sept 2026
 *  Author: vitaliiantoniuk
 *
 *  Polling and interrupt driver for USART1..3, 6 and UART4/5. See RM0390 section 25.
 *  Demo apps: Src/uart_tx.c and Src/uart_cmd_handling_it.c.
 *  On-target tests: tests/target/test_uart.c.
 */

#include <stddef.h>
#include <stdint.h>
#include "stm32f446xx.h"

static DRV_Status_t wait_uart_status(UART_RegDef_t *pUARTx, uint32_t flag, uint32_t start, uint32_t Timeout);
static void UART_HandleTXEInterrupt(UART_Handle_t *pUARTHandle);
static void UART_HandleTCInterrupt(UART_Handle_t *pUARTHandle);
static void UART_HandleRXNEInterrupt(UART_Handle_t *pUARTHandle);

static DRV_Status_t wait_uart_status(UART_RegDef_t *pUARTx, uint32_t flag, uint32_t start, uint32_t Timeout) {
    while (!(pUARTx->SR & flag)) {
        if (SYSTICK_IsTimeout(start, Timeout)) {
            return DRV_TIMEOUT;
        }
    }
    return DRV_OK;
}

/******************************************************************************************
 * @fn                 - UART_PeriClockControl
 *
 * @brief              - This function enables or disables peripheral clock for the given UARTx
 *
 * @param[in]          - base address of the uart peripheral
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - USART1 and USART6 sit on APB2, the other four on APB1
 *
 ******************************************************************************************/
void UART_PeriClockControl(UART_RegDef_t *pUARTx, DRV_State_t State) {
	if (State == DRV_ENABLE) {
		if (pUARTx == USART1) {
			USART1_PCLK_EN();
		} else if (pUARTx == USART2) {
			USART2_PCLK_EN();
		} else if (pUARTx == USART3) {
			USART3_PCLK_EN();
		} else if (pUARTx == UART4) {
			UART4_PCLK_EN();
		} else if (pUARTx == UART5) {
			UART5_PCLK_EN();
		} else if (pUARTx == USART6) {
			USART6_PCLK_EN();
		}
	}else {
		if (pUARTx == USART1) {
			USART1_PCLK_DI();
		} else if (pUARTx == USART2) {
			USART2_PCLK_DI();
		} else if (pUARTx == USART3) {
			USART3_PCLK_DI();
		} else if (pUARTx == UART4) {
			UART4_PCLK_DI();
		} else if (pUARTx == UART5) {
			UART5_PCLK_DI();
		} else if (pUARTx == USART6) {
			USART6_PCLK_DI();
		}
	}
}

/******************************************************************************************
 * @fn                 - UART_Init
 *
 * @brief              - Initializes the given UARTx with specified configurations
 *
 * @param[in]          - pointer to the UART Handle structure
 *
 * @return             - none
 *
 * @Note               - call this while UE is 0, before UART_PeripheralControl(..., DRV_ENABLE).
 *                       The peripheral clock must already be on
 *
 ******************************************************************************************/
void UART_Init(UART_Handle_t *pUARTHandle) {
	/* Parity takes the MSB of the frame: 8-bit + parity = 7 data bits.
	 * UE is not set here, UART_PeripheralControl does it after configuration. */
	uint32_t tempreg = 0;
	if (pUARTHandle->Config.Mode == UART_MODE_ONLY_RX) {
		tempreg |= 1U << USART_CR1_RE;
	}else if (pUARTHandle->Config.Mode == UART_MODE_ONLY_TX) {
		tempreg |= 1U << USART_CR1_TE;
	}else if (pUARTHandle->Config.Mode == UART_MODE_TXRX) {
		tempreg |= 1U << USART_CR1_RE;
		tempreg |= 1U << USART_CR1_TE;
	}

	tempreg |= ((uint32_t)pUARTHandle->Config.WordLength << USART_CR1_M);

	if (pUARTHandle->Config.ParityControl == UART_PARITY_EN_EVEN) {
		tempreg |= (1U << USART_CR1_PCE);
	} else if (pUARTHandle->Config.ParityControl == UART_PARITY_EN_ODD) {
		tempreg |= (1U << USART_CR1_PCE);
		tempreg |= (1U << USART_CR1_PS);
	}

	if (pUARTHandle->Config.OverSampling == UART_OVERSAMPLING_8) {
		tempreg |= (1U << USART_CR1_OVER8);
	}

	pUARTHandle->Instance->CR1 = tempreg;

	tempreg = 0;
	tempreg |= (pUARTHandle->Config.NoOfStopBits << USART_CR2_STOP);
	pUARTHandle->Instance->CR2 = tempreg;

	tempreg = 0;
	if (pUARTHandle->Instance != UART4 && pUARTHandle->Instance != UART5) {
		if (pUARTHandle->Config.HWFlowControl == UART_HW_FLOW_CTRL_CTS) {
			tempreg |= (1U << USART_CR3_CTSE);
		} else if (pUARTHandle->Config.HWFlowControl == UART_HW_FLOW_CTRL_RTS) {
			tempreg |= (1U << USART_CR3_RTSE);
		} else if (pUARTHandle->Config.HWFlowControl == UART_HW_FLOW_CTRL_CTS_RTS) {
			tempreg |= (1U << USART_CR3_CTSE);
			tempreg |= (1U << USART_CR3_RTSE);
		}
	}
	pUARTHandle->Instance->CR3 = tempreg;

	UART_SetBaudRate(pUARTHandle->Instance, pUARTHandle->Config.Baud);

}

/******************************************************************************************
 * @fn                 - UART_DeInit
 *
 * @brief              - Resets all registers of a given UARTx back to their reset values
 *
 * @param[in]          - base address of the UART peripheral
 *
 * @return             - none
 *
 * @Note               - drives the RCC reset line, so it clears UE and every config bit
 *
 ******************************************************************************************/
void UART_DeInit(UART_RegDef_t *pUARTx) {
	if (pUARTx == USART1) {
		USART1_REG_RESET();
	} else if (pUARTx == USART2) {
		USART2_REG_RESET();
	} else if (pUARTx == USART3) {
		USART3_REG_RESET();
	} else if (pUARTx == UART4) {
		UART4_REG_RESET();
	} else if (pUARTx == UART5) {
		UART5_REG_RESET();
	} else if (pUARTx == USART6) {
		USART6_REG_RESET();
	}
}

/******************************************************************************************
 * @fn                 - UART_PeripheralControl
 *
 * @brief              - Enables or disables the UART peripheral (CR1 UE bit)
 *
 * @param[in]          - base address of the UART peripheral
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - before disabling, wait for TC=1 so the last frame is not cut
 *
 ******************************************************************************************/
void UART_PeripheralControl(UART_RegDef_t *pUARTx, DRV_State_t State) {
	if (State == DRV_ENABLE) {
		pUARTx->CR1 |= (1U << USART_CR1_UE);
	}

	if (State == DRV_DISABLE) {
		pUARTx->CR1 &= ~(1U << USART_CR1_UE);
	}
}

/******************************************************************************************
 * @fn                 - UART_SetBaudRate
 *
 * @brief              - Programs BRR for the requested baud rate
 *
 * @param[in]          - base address of the UART peripheral
 * @param[in]          - baud rate in bits per second
 *
 * @return             - none
 *
 * @Note               - reads OVER8 from CR1, so CR1 must be configured first
 *
 ******************************************************************************************/
void UART_SetBaudRate(UART_RegDef_t *pUARTx, uint32_t BaudRate) {
	/* RM0390: USARTDIV = fPCLK / (8 * (2 - OVER8) * BaudRate), computed in integers
	 * scaled by 100. The fraction is rounded to 3 bits (OVER8 = 1, BRR bit 3 stays 0)
	 * or 4 bits (OVER8 = 0); a rounding overflow carries into the mantissa.
	 * Check values (PCLK = 16 MHz, OVER8 = 0): 9600 -> BRR 0x0683, 115200 -> 0x008B. */

	uint32_t pclk;
	if (pUARTx == USART1 || pUARTx == USART6) {
		pclk = RCC_GetPCLK2Value();
	}else {
		pclk = RCC_GetPCLK1Value();
	}

	uint32_t usartdiv;
	uint32_t over8 = ((pUARTx->CR1) >> USART_CR1_OVER8) & 1;
	if (over8 == 1) {
		usartdiv = (25 * pclk) / (2 * BaudRate);
	}else {
		usartdiv = (25 * pclk) / (4 * BaudRate);
	}

	uint32_t fraction;
	uint32_t mantissa = usartdiv / 100;
	uint32_t fraction_x100 = usartdiv - (mantissa * 100);
	if (over8 == 1) {
		fraction = ((fraction_x100 * 8)  + 50) / 100;
		if (fraction == 8) {
			mantissa += 1;
			fraction = 0;
		}
	}else {
		fraction = ((fraction_x100 * 16) + 50) / 100;
		if (fraction == 16) {
			mantissa += 1;
			fraction = 0;
		}
	}

	pUARTx->BRR = (mantissa << USART_BRR_DIV_MANTISSA) | fraction;
}

/******************************************************************************************
 * @fn                 - UART_GetFlagStatus
 *
 * @brief              - Returns the state of one SR flag
 *
 * @param[in]          - base address of the UART peripheral
 * @param[in]          - one of the UART_FLAG_* masks
 *
 * @return             - UART_FLAG_SET or UART_FLAG_RESET
 *
 * @Note               - reading SR is the first half of several clear sequences
 *                       (PE, FE, NF, ORE, IDLE: read SR then read DR)
 *
 ******************************************************************************************/
uint8_t UART_GetFlagStatus(UART_RegDef_t *pUARTx, uint32_t FlagName) {
	if (pUARTx->SR & FlagName) {
		return UART_FLAG_SET;
	}else {
		return UART_FLAG_RESET;
	}
}

/******************************************************************************************
 * @fn                 - UART_ClearFlag
 *
 * @brief              - Clears one SR flag
 *
 * @param[in]          - base address of the UART peripheral
 * @param[in]          - one of the UART_FLAG_* masks
 *
 * @return             - none
 *
 * @Note               - only CTS, LBD, TC and RXNE are rc_w0 (write 0 to clear).
 *                       Writing 1 to the other bits has no effect
 *
 ******************************************************************************************/
void UART_ClearFlag(UART_RegDef_t *pUARTx, uint32_t FlagName) {
	/* Not for PE, FE, NF, ORE, IDLE: those are cleared by reading SR, then DR. */

	pUARTx->SR &= ~FlagName;
}

/******************************************************************************************
 * @fn                 - UART_SendData
 *
 * @brief              - Sends Len frames over the UART
 *
 * @param[in]          - pointer to the UART Handle structure
 * @param[in]          - pointer to the transmit buffer
 * @param[in]          - number of frames to send
 * @param[in]          - maximum time for the whole call in ms, DRV_MAX_DELAY = forever
 *
 * @return             - DRV_OK, DRV_ERROR (bad argument) or DRV_TIMEOUT
 *
 * @Note               - blocking call. It returns only when the last frame has left the
 *                       shift register (TC = 1)
 *
 ******************************************************************************************/
DRV_Status_t UART_SendData(UART_Handle_t *pUARTHandle, uint8_t *pTxBuffer, uint32_t Len, uint32_t Timeout) {
	uint32_t start;
	DRV_Status_t status;
	if (pTxBuffer == NULL || Len == 0) {
		return DRV_ERROR;
	}

	start = SYSTICK_GetTick();

	while (Len > 0U) {
		status = wait_uart_status(pUARTHandle->Instance, UART_FLAG_TXE, start, Timeout);
		if (status == DRV_TIMEOUT) {
			return DRV_TIMEOUT;
		}

		if (pUARTHandle->Config.WordLength == UART_WORDLEN_9BITS) {
			if (pUARTHandle->Config.ParityControl == UART_PARITY_DISABLE) {
				// 9 data bits, no parity: load 16-bit value, advance by 2 bytes
				pUARTHandle->Instance->DR = (*(uint16_t *)pTxBuffer) & 0x01FF;
				pTxBuffer += 2;
			} else {
				// Parity on: Bit 8 is hardware parity. 8 data bits, advance by 1 byte
				pUARTHandle->Instance->DR = (*pTxBuffer) & 0xFF;
				pTxBuffer++;
			}
		}else if (pUARTHandle->Config.WordLength == UART_WORDLEN_8BITS) {
			pUARTHandle->Instance->DR = *pTxBuffer & 0xFF;
			pTxBuffer++;
		}

		Len--;
	}

	status = wait_uart_status(pUARTHandle->Instance, UART_FLAG_TC, start, Timeout);
	if (status == DRV_TIMEOUT) {
		return DRV_TIMEOUT;
	}

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - UART_ReceiveData
 *
 * @brief              - Receives Len frames over the UART
 *
 * @param[in]          - pointer to the UART Handle structure
 * @param[in]          - pointer to the receive buffer
 * @param[in]          - number of frames to receive
 * @param[in]          - maximum time for the whole call in ms, DRV_MAX_DELAY = forever
 *
 * @return             - DRV_OK, DRV_ERROR (bad argument) or DRV_TIMEOUT
 *
 * @Note               - blocking call. With DRV_MAX_DELAY it waits forever if no data comes
 *
 ******************************************************************************************/
DRV_Status_t UART_ReceiveData(UART_Handle_t *pUARTHandle, uint8_t *pRxBuffer, uint32_t Len, uint32_t Timeout) {
	uint32_t start;
	DRV_Status_t status;
	if (pRxBuffer == NULL || Len == 0) {
		return DRV_ERROR;
	}

	start = SYSTICK_GetTick();
	
	while (Len > 0U) {
		status = wait_uart_status(pUARTHandle->Instance, UART_FLAG_RXNE, start, Timeout);
		if (status == DRV_TIMEOUT) {
			return DRV_TIMEOUT;
		}

		if (pUARTHandle->Config.WordLength == UART_WORDLEN_9BITS) {
			if (pUARTHandle->Config.ParityControl == UART_PARITY_DISABLE) {
				// 9 data bits, no parity: load 16-bit value, advance by 2 bytes
				*(uint16_t *)pRxBuffer = pUARTHandle->Instance->DR & 0x01FF;
				pRxBuffer += 2;
			} else {
				// Parity on: Bit 8 is hardware parity. 8 data bits, advance by 1 byte
				*pRxBuffer = pUARTHandle->Instance->DR & 0xFF;
				pRxBuffer++;
			}
		} else if (pUARTHandle->Config.WordLength == UART_WORDLEN_8BITS) {
			if (pUARTHandle->Config.ParityControl == UART_PARITY_DISABLE) {
				// 8 data bits, no parity: load 8-bit value, advance by 1 byte
				*pRxBuffer = pUARTHandle->Instance->DR & 0xFF;
				pRxBuffer++;
			} else {
				// Parity on: Bit 7 is hardware parity. 7 data bits, advance by 1 byte
				*pRxBuffer = pUARTHandle->Instance->DR & 0x7F;
				pRxBuffer++;
			}
		}

		Len--;
	}

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - UART_SendDataIT
 *
 * @brief              - Starts an interrupt driven transmission
 *
 * @param[in]          - pointer to the UART Handle structure
 * @param[in]          - pointer to the transmit buffer
 * @param[in]          - number of frames to send
 *
 * @return             - DRV_OK when started, DRV_BUSY when a transmission is still running
 *                       (nothing changed), DRV_ERROR for a bad argument
 *
 * @Note               - the buffer must stay valid until the UART_EVENT_TX_CMPLT callback
 *
 ******************************************************************************************/
DRV_Status_t UART_SendDataIT(UART_Handle_t *pUARTHandle, uint8_t *pTxBuffer, uint32_t Len) {
	if (pTxBuffer == NULL || Len == 0) {
		return DRV_ERROR;
	}
	if (pUARTHandle->TxBusyState == UART_BUSY_IN_TX) {
		return DRV_BUSY;
	}

	pUARTHandle->pTxBuffer = pTxBuffer;
	pUARTHandle->TxLen = Len;
	pUARTHandle->TxBusyState = UART_BUSY_IN_TX;
	pUARTHandle->Instance->CR1 |= (1U << USART_CR1_TXEIE); // Enable TXE interrupt
	/* TCIE is enabled later, by the TXE handler after the last frame: TC is already 1
	 * after reset, so enabling it here would fire at once. */

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - UART_ReceiveDataIT
 *
 * @brief              - Starts an interrupt driven reception
 *
 * @param[in]          - pointer to the UART Handle structure
 * @param[in]          - pointer to the receive buffer
 * @param[in]          - number of frames to receive
 *
 * @return             - DRV_OK when started, DRV_BUSY when a reception is still running
 *                       (nothing changed), DRV_ERROR for a bad argument
 *
 * @Note               - the buffer must stay valid until the UART_EVENT_RX_CMPLT callback
 *
 ******************************************************************************************/
DRV_Status_t UART_ReceiveDataIT(UART_Handle_t *pUARTHandle, uint8_t *pRxBuffer, uint32_t Len) {
	if (pRxBuffer == NULL || Len == 0) {
		return DRV_ERROR;
	}
	if (pUARTHandle->RxBusyState == UART_BUSY_IN_RX) {
		return DRV_BUSY;
	}

	pUARTHandle->pRxBuffer = pRxBuffer;
	pUARTHandle->RxLen = Len;
	pUARTHandle->RxBusyState = UART_BUSY_IN_RX;
	pUARTHandle->Instance->CR1 |= (1U << USART_CR1_RXNEIE); // Enable RXNE interrupt
	pUARTHandle->Instance->CR3 |= (1U << USART_CR3_EIE);   // Enable Error interrupt
	if (pUARTHandle->Config.ParityControl != UART_PARITY_DISABLE) {
		pUARTHandle->Instance->CR1 |= (1U << USART_CR1_PEIE); // Enable Parity Error interrupt
	}

	return DRV_OK;
}

/******************************************************************************************
 * @fn                 - UART_IRQInterruptConfig
 *
 * @brief              - Enables or disables the interrupt processing for a given IRQ number in NVIC
 *
 * @param[in]          - IRQ number to configure
 * @param[in]          - DRV_ENABLE or DRV_DISABLE
 *
 * @return             - none
 *
 * @Note               - UART IRQs are 37..39, 52, 53 and 71
 *
 ******************************************************************************************/
void UART_IRQInterruptConfig(uint8_t IRQNumber, DRV_State_t State) {
	NVIC_IRQInterruptConfig(IRQNumber, State);
}

/******************************************************************************************
 * @fn                 - UART_IRQPriorityConfig
 *
 * @brief              - Configures the priority level of a given IRQ number in the NVIC
 *
 * @param[in]          - IRQ number to configure
 * @param[in]          - priority level value
 *
 * @return             - none
 *
 * @Note               - priority 0 (most urgent) .. 15 (least urgent)
 *
 ******************************************************************************************/
void UART_IRQPriorityConfig(uint8_t IRQNumber, uint32_t IRQPriority) {
	NVIC_IRQPriorityConfig(IRQNumber, IRQPriority);
}

/******************************************************************************************
 * @fn                 - UART_IRQHandling
 *
 * @brief              - Handles every UART interrupt source
 *
 * @param[in]          - pointer to the active UART Handle structure
 *
 * @return             - none
 *
 * @Note               - should be called inside the USARTx_IRQHandler / UARTx_IRQHandler
 *                       vector. One vector serves all sources, so check each flag AND its
 *                       enable bit
 *
 ******************************************************************************************/
void UART_IRQHandling(UART_Handle_t *pUARTHandle) {
	UART_RegDef_t *pUART = pUARTHandle->Instance;
	uint32_t sr  = pUART->SR;
	uint32_t cr1 = pUART->CR1;
	uint32_t cr3 = pUART->CR3;
	uint8_t  dr_read = 0;   /* 1 once DR was read after SR: that clears IDLE/ORE/FE/NF/PE */
	uint8_t  dr_clear = 0;  /* 1 if a flag was seen that needs the SR -> DR sequence       */

	/* 1. TC: the last frame has left the wire */
	if ((sr & UART_FLAG_TC) && (cr1 & (1U << USART_CR1_TCIE)) &&
	    pUARTHandle->TxBusyState == UART_BUSY_IN_TX && pUARTHandle->TxLen == 0U) {
		UART_HandleTCInterrupt(pUARTHandle);
	}

	/* 2. TXE: DR is empty, feed the next frame */
	if ((sr & UART_FLAG_TXE) && (cr1 & (1U << USART_CR1_TXEIE)) &&
	    pUARTHandle->TxBusyState == UART_BUSY_IN_TX) {
		UART_HandleTXEInterrupt(pUARTHandle);
	}

	/* 3. RXNE: a frame arrived. Reading DR (after SR) also clears ORE/FE/NF/PE/IDLE */
	if ((sr & UART_FLAG_RXNE) && (cr1 & (1U << USART_CR1_RXNEIE)) &&
	    pUARTHandle->RxBusyState == UART_BUSY_IN_RX) {
		UART_HandleRXNEInterrupt(pUARTHandle);
		dr_read = 1;
	}

	/* 4. CTS */
	if ((sr & UART_FLAG_CTS) && (cr3 & (1U << USART_CR3_CTSIE))) {
		pUART->SR &= ~UART_FLAG_CTS;
		UART_ApplicationEventCallback(pUARTHandle, UART_EVENT_CTS);
	}

	/* 5. IDLE */
	if ((sr & UART_FLAG_IDLE) && (cr1 & (1U << USART_CR1_IDLEIE))) {
		dr_clear = 1;
		UART_ApplicationEventCallback(pUARTHandle, UART_EVENT_IDLE);
	}

	/* 6. Errors. ORE is also reported when only RXNEIE is on (it raises the same IRQ) */
	if ((sr & UART_FLAG_ORE) && ((cr3 & (1U << USART_CR3_EIE)) || (cr1 & (1U << USART_CR1_RXNEIE)))) {
		dr_clear = 1;
		UART_ApplicationEventCallback(pUARTHandle, UART_ERROR_ORE);
	}
	if ((sr & UART_FLAG_FE) && (cr3 & (1U << USART_CR3_EIE))) {
		dr_clear = 1;
		UART_ApplicationEventCallback(pUARTHandle, UART_ERROR_FE);
	}
	if ((sr & UART_FLAG_NF) && (cr3 & (1U << USART_CR3_EIE))) {
		dr_clear = 1;
		UART_ApplicationEventCallback(pUARTHandle, UART_ERROR_NE);
	}
	if ((sr & UART_FLAG_PE) && (cr1 & (1U << USART_CR1_PEIE))) {
		dr_clear = 1;
		UART_ApplicationEventCallback(pUARTHandle, UART_ERROR_PE);
	}

	/* 7. Clear IDLE/ORE/FE/NF/PE: read SR, then DR. Skip it if the RXNE handler
	 *    already did it, a second DR read would eat the next received frame. */
	if (dr_clear && !dr_read) {
		volatile uint32_t tmp = pUART->SR;
		tmp = pUART->DR;
		(void)tmp;
	}
}

/******************************************************************************************
 * @fn                 - UART_HandleTXEInterrupt
 *
 * @brief              - Feeds the next frame to DR during an IT transmission
 *
 * @param[in]          - pointer to the active UART Handle structure
 *
 * @return             - none
 *
 * @Note               - the transfer is closed in the TC handler, not here
 *
 ******************************************************************************************/
static void UART_HandleTXEInterrupt(UART_Handle_t *pUARTHandle) {
	if (pUARTHandle->TxLen > 0U) {
		if (pUARTHandle->Config.WordLength == UART_WORDLEN_9BITS) {
			if (pUARTHandle->Config.ParityControl == UART_PARITY_DISABLE) {
				// 9 data bits, no parity: load 16-bit value, advance by 2 bytes
				pUARTHandle->Instance->DR = (*(uint16_t *)pUARTHandle->pTxBuffer) & 0x01FF;
				pUARTHandle->pTxBuffer += 2;
			} else {
				// Parity on: Bit 8 is hardware parity. 8 data bits, advance by 1 byte
				pUARTHandle->Instance->DR = (*pUARTHandle->pTxBuffer) & 0xFF;
				pUARTHandle->pTxBuffer++;
			}
		} else if (pUARTHandle->Config.WordLength == UART_WORDLEN_8BITS) {
			pUARTHandle->Instance->DR = *pUARTHandle->pTxBuffer & 0xFF;
			pUARTHandle->pTxBuffer++;
		}
		pUARTHandle->TxLen--;
	}

	if (pUARTHandle->TxLen == 0U) {
		/* All frames are in DR / the shift register. Stop TXE (it would fire forever
		 * on an empty DR) and wait for TC to know the last frame has left the wire. */
		pUARTHandle->Instance->CR1 &= ~(1U << USART_CR1_TXEIE);
		pUARTHandle->Instance->CR1 |= (1U << USART_CR1_TCIE);
	}
}

/******************************************************************************************
 * @fn                 - UART_HandleTCInterrupt
 *
 * @brief              - Closes an IT transmission when the last frame has left the wire
 *
 * @param[in]          - pointer to the active UART Handle structure
 *
 * @return             - none
 *
 * @Note               - none
 *
 ******************************************************************************************/
static void UART_HandleTCInterrupt(UART_Handle_t *pUARTHandle) {
	pUARTHandle->Instance->SR &= ~UART_FLAG_TC; // Clear TC flag
	pUARTHandle->Instance->CR1 &= ~(1U << USART_CR1_TCIE);
	pUARTHandle->TxBusyState = UART_READY;
	pUARTHandle->pTxBuffer = NULL;
	pUARTHandle->TxLen = 0;
	UART_ApplicationEventCallback(pUARTHandle, UART_EVENT_TX_CMPLT);
}

/******************************************************************************************
 * @fn                 - UART_HandleRXNEInterrupt
 *
 * @brief              - Drains one frame from DR during an IT reception
 *
 * @param[in]          - pointer to the active UART Handle structure
 *
 * @return             - none
 *
 * @Note               - none
 *
 ******************************************************************************************/
static void UART_HandleRXNEInterrupt(UART_Handle_t *pUARTHandle) {
	if (pUARTHandle->RxLen > 0U) {
		if (pUARTHandle->Config.WordLength == UART_WORDLEN_9BITS) {
			if (pUARTHandle->Config.ParityControl == UART_PARITY_DISABLE) {
				// 9 data bits, no parity: load 16-bit value, advance by 2 bytes
				*(uint16_t *)pUARTHandle->pRxBuffer = pUARTHandle->Instance->DR & 0x01FF;
				pUARTHandle->pRxBuffer += 2;
			} else {
				// Parity on: Bit 8 is hardware parity. 8 data bits, advance by 1 byte
				*pUARTHandle->pRxBuffer = pUARTHandle->Instance->DR & 0xFF;
				pUARTHandle->pRxBuffer++;
			}
		} else if (pUARTHandle->Config.WordLength == UART_WORDLEN_8BITS) {
			if (pUARTHandle->Config.ParityControl == UART_PARITY_DISABLE) {
				// 8 data bits, no parity: load 8-bit value, advance by 1 byte
				*pUARTHandle->pRxBuffer = pUARTHandle->Instance->DR & 0xFF;
				pUARTHandle->pRxBuffer++;
			} else {
				// Parity on: Bit 7 is hardware parity. 7 data bits, advance by 1 byte
				*pUARTHandle->pRxBuffer = pUARTHandle->Instance->DR & 0x7F;
				pUARTHandle->pRxBuffer++;
			}
		}
		pUARTHandle->RxLen--;
	}

	if (pUARTHandle->RxLen == 0U) {
		pUARTHandle->Instance->CR1 &= ~(1U << USART_CR1_RXNEIE);
		pUARTHandle->Instance->CR1 &= ~(1U << USART_CR1_PEIE);
		pUARTHandle->Instance->CR3 &= ~(1U << USART_CR3_EIE);
		pUARTHandle->RxBusyState = UART_READY;
		pUARTHandle->pRxBuffer = NULL;
		UART_ApplicationEventCallback(pUARTHandle, UART_EVENT_RX_CMPLT);
	}
}

/******************************************************************************************
 * DMA transfers. The request mapping is fixed by hardware, RM0390 "DMA request mapping":
 *   USART1_TX: DMA2 stream 7, channel 4
 *   USART1_RX: DMA2 stream 2, channel 4 (stream 5 is the alternative)
 * Only USART1 is mapped so far.
 ******************************************************************************************/

static DMA_Handle_t usart1_tx_dma = {
	.Instance = DMA2,
	.Stream = 7,
	.Config = {
		.Channel = 4,
		.Direction = DMA_DIRECTION_MEM_TO_PERIPH,
		.Mode = DMA_MODE_NORMAL,
		.PeriphInc = DMA_INC_DISABLE,   /* always the same data register */
		.MemInc = DMA_INC_ENABLE,       /* walk through the buffer       */
		.PeriphDataSize = DMA_DATA_SIZE_BYTE,
		.MemDataSize = DMA_DATA_SIZE_BYTE,
		.Priority = DMA_PRIORITY_LOW,
	},
};

static DMA_Handle_t usart1_rx_dma = {
	.Instance = DMA2,
	.Stream = 2,
	.Config = {
		.Channel = 4,
		.Direction = DMA_DIRECTION_PERIPH_TO_MEM,
		.Mode = DMA_MODE_NORMAL,
		.PeriphInc = DMA_INC_DISABLE,
		.MemInc = DMA_INC_ENABLE,
		.PeriphDataSize = DMA_DATA_SIZE_BYTE,
		.MemDataSize = DMA_DATA_SIZE_BYTE,
		.Priority = DMA_PRIORITY_LOW,
	},
};

DRV_Status_t UART_SendDataDMA(UART_Handle_t *pUARTHandle, uint8_t *pTxBuffer, uint32_t Len) {
	if (pTxBuffer == NULL || Len == 0U || Len > DMA_MAX_TRANSFER_SIZE || pUARTHandle->Instance != USART1) {
		return DRV_ERROR;
	}

	/* Check "still running" before touching the UART, so a refused call changes nothing */
	DMA_PeriClockControl(usart1_tx_dma.Instance, DRV_ENABLE);
	if (DMA_IsRunning(&usart1_tx_dma)) {
		return DRV_BUSY;
	}

	/* RM0390, USART, transmission using DMA: clear TC before the first transfer,
	 * so a TC left from an earlier transmission is not taken for this one. */
	UART_ClearFlag(pUARTHandle->Instance, UART_FLAG_TC);
	pUARTHandle->Instance->CR3 |= (1U << USART_CR3_DMAT);

	return DMA_Start(&usart1_tx_dma, (uint32_t)&pUARTHandle->Instance->DR, (uint32_t)pTxBuffer, Len);
}

DRV_Status_t UART_ReceiveDataDMA(UART_Handle_t *pUARTHandle, uint8_t *pRxBuffer, uint32_t Len) {
	if (pRxBuffer == NULL || Len == 0U || Len > DMA_MAX_TRANSFER_SIZE || pUARTHandle->Instance != USART1) {
		return DRV_ERROR;
	}

	DMA_PeriClockControl(usart1_rx_dma.Instance, DRV_ENABLE);
	if (DMA_IsRunning(&usart1_rx_dma)) {
		return DRV_BUSY;
	}

	pUARTHandle->Instance->CR3 |= (1U << USART_CR3_DMAR);

	return DMA_Start(&usart1_rx_dma, (uint32_t)&pUARTHandle->Instance->DR, (uint32_t)pRxBuffer, Len);
}

__attribute__((weak)) void UART_ApplicationEventCallback(UART_Handle_t *pUARTHandle, uint8_t AppEv)
{
    // This is an empty placeholder.
    // The user can override this function in main.c without modifying the driver!
    (void)pUARTHandle;
    (void)AppEv;
}
