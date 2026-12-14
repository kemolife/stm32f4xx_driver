/*
 * stm32f446xx_uart.c
 *
 *  Created on: 28 Sept 2026
 *  Author: vitaliiantoniuk
 *
 *  SKELETON ONLY. Every public function below compiles but does nothing yet.
 *  The numbered comments inside each body are the steps to implement. They
 *  follow RM0390 section 25 (USART). Validate each step against the reference
 *  manual, then replace the TODO with code. Demo apps: Src/uart_tx.c and
 *  Src/uart_cmd_handling_it.c. On-target tests: tests/target/uart_driver_test.c.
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
	/* 1. If State == DRV_ENABLE, compare pUARTx against USART1, USART2, USART3,
	 *    UART4, UART5, USART6 and call the matching *_PCLK_EN() macro.
	 * 2. Otherwise call the matching *_PCLK_DI() macro.
	 * 3. An unknown pointer must do nothing (no default branch that touches RCC). */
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
	/* ---------------- CR1 ---------------- */
	/* 1. Start from tempreg = 0 (32-bit, OVER8 lives at bit 15).
	 * 2. Mode:
	 *      UART_MODE_ONLY_RX -> set RE
	 *      UART_MODE_ONLY_TX -> set TE
	 *      UART_MODE_TXRX    -> set RE and TE
	 * 3. WordLength -> write it to M (bit 12).
	 * 4. ParityControl:
	 *      UART_PARITY_EN_EVEN -> set PCE, clear PS
	 *      UART_PARITY_EN_ODD  -> set PCE, set PS
	 *      UART_PARITY_DISABLE -> leave both 0
	 *    Note: parity takes the MSB of the frame. 8-bit + parity = 7 data bits.
	 * 5. OverSampling -> write it to OVER8 (bit 15). BRR depends on it,
	 *    so CR1 must be written before step 10.
	 * 6. Write tempreg to CR1. Do NOT set UE here. */

	/* ---------------- CR2 ---------------- */
	/* 7. tempreg = 0, put NoOfStopBits into STOP[13:12], write CR2.
	 *    Values 0.5 and 1.5 stop bits are for smartcard mode; UART4/UART5
	 *    support them too, but they are rarely needed. */

	/* ---------------- CR3 ---------------- */
	/* 8. tempreg = 0, then HWFlowControl:
	 *      UART_HW_FLOW_CTRL_CTS     -> set CTSE
	 *      UART_HW_FLOW_CTRL_RTS     -> set RTSE
	 *      UART_HW_FLOW_CTRL_CTS_RTS -> set both
	 *    UART4 and UART5 have no CTS/RTS pins, so ignore flow control for them.
	 * 9. Write tempreg to CR3. */

	/* ---------------- BRR ---------------- */
	/* 10. Call UART_SetBaudRate(pUARTHandle->Instance, Baud). */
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
	/* 1. Compare pUARTx against the six instances and call the matching
	 *    *_REG_RESET() macro from stm32f446xx.h. */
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
	/* 1. DRV_ENABLE  -> CR1 |=  (1 << USART_CR1_UE)
	 * 2. DRV_DISABLE -> CR1 &= ~(1 << USART_CR1_UE) */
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
	/* 1. Get the bus clock:
	 *      USART1, USART6 -> RCC_GetPCLK2Value()
	 *      others         -> RCC_GetPCLK1Value()
	 * 2. RM0390: USARTDIV = fPCLK / (8 * (2 - OVER8) * BaudRate)
	 *    Use integers only, scaled by 100 to keep two decimals:
	 *      OVER8 = 1: usartdiv = (25 * PCLKx) / (2 * BaudRate)
	 *      OVER8 = 0: usartdiv = (25 * PCLKx) / (4 * BaudRate)
	 *    Check: 25 * 90 MHz = 2.25e9, still fits in uint32_t.
	 * 3. mantissa = usartdiv / 100
	 * 4. fraction_x100 = usartdiv - (mantissa * 100)
	 * 5. Round the fraction to the register resolution:
	 *      OVER8 = 1: fraction = ((fraction_x100 * 8)  + 50) / 100, keep 3 bits (& 0x07)
	 *      OVER8 = 0: fraction = ((fraction_x100 * 16) + 50) / 100, keep 4 bits (& 0x0F)
	 *    If rounding overflows (result 8 or 16), add 1 to mantissa and set fraction 0.
	 *    With OVER8 = 1, BRR bit 3 must stay 0.
	 * 6. BRR = (mantissa << USART_BRR_DIV_MANTISSA) | fraction
	 *
	 * Golden values to validate by hand (PCLK = 16 MHz, OVER8 = 0):
	 *      9600   -> USARTDIV 104.1875 -> BRR 0x0683
	 *      115200 -> USARTDIV   8.6875 -> BRR 0x008B */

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
	/* 1. If (SR & FlagName) is non-zero return UART_FLAG_SET.
	 * 2. Otherwise return UART_FLAG_RESET. */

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
	/* 1. SR &= ~FlagName  (write 0 only to the flag, 1 elsewhere).
	 * 2. Do not use this for PE, FE, NF, ORE, IDLE. Those need the
	 *    read SR -> read DR sequence instead. Decide if you want to handle
	 *    that here or leave it to the IRQ handler. */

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
	/* 0. pTxBuffer == NULL or Len == 0 -> return DRV_ERROR.
	 *    start = SYSTICK_GetTick()   (one timeout for the whole call)
	 * 1. Loop Len times:
	 * 2.   Wait until TXE = 1 (DR is free, previous byte moved to shift register).
	 *      Inside the wait: if (SYSTICK_IsTimeout(start, Timeout)) return DRV_TIMEOUT;
	 *      (see SPI_SendData for the same pattern)
	 * 3.   If WordLength == 9 bits:
	 *        - load 2 bytes: DR = (*(uint16_t *)pTxBuffer) & 0x01FF
	 *        - no parity: 9 data bits, advance pTxBuffer by 2
	 *        - parity on: bit 8 is parity (hardware), 8 data bits, advance by 1
	 *      Else (8 bits):
	 *        - DR = *pTxBuffer & 0xFF
	 *        - parity on: only 7 data bits, hardware replaces bit 7
	 *        - advance pTxBuffer by 1
	 * 4. After the loop wait until TC = 1 (same timeout check). Only then is the
	 *    last frame fully out and it is safe to disable UE or switch the line
	 *    direction.
	 * 5. return DRV_OK */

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
	/* 0. pRxBuffer == NULL or Len == 0 -> return DRV_ERROR.
	 *    start = SYSTICK_GetTick()
	 * 1. Loop Len times:
	 * 2.   Wait until RXNE = 1, with the SYSTICK_IsTimeout check -> DRV_TIMEOUT.
	 * 3.   If WordLength == 9 bits:
	 *        - no parity: *(uint16_t *)pRxBuffer = DR & 0x01FF, advance by 2
	 *        - parity on: *pRxBuffer = DR & 0xFF, advance by 1
	 *      Else (8 bits):
	 *        - no parity: *pRxBuffer = DR & 0xFF
	 *        - parity on: *pRxBuffer = DR & 0x7F (bit 7 is the parity bit)
	 *        - advance by 1
	 *    Reading DR clears RXNE.
	 * 4. return DRV_OK */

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
	/* 1. pTxBuffer == NULL or Len == 0 -> return DRV_ERROR
	 * 2. TxBusyState == UART_BUSY_IN_TX -> return DRV_BUSY
	 * 3. Start:
	 *      a. save pTxBuffer and Len in the handle
	 *      b. TxBusyState = UART_BUSY_IN_TX
	 *      c. set TXEIE  -> the ISR is entered at once, because TXE is already 1
	 *      d. set TCIE   -> used to know when the last frame has left the wire
	 * 4. return DRV_OK  (see SPI_SendDataIT for the same pattern) */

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
	/* 1. pRxBuffer == NULL or Len == 0 -> return DRV_ERROR
	 * 2. RxBusyState == UART_BUSY_IN_RX -> return DRV_BUSY
	 * 3. Start:
	 *      a. save pRxBuffer and Len in the handle
	 *      b. RxBusyState = UART_BUSY_IN_RX
	 *      c. set RXNEIE (this also enables the ORE interrupt)
	 *      d. optional: set CR3 EIE for FE/NF, and CR1 PEIE if parity is on
	 * 4. return DRV_OK */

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
	/* 1. One line: call NVIC_IRQInterruptConfig(IRQNumber, State).
	 *    The NVIC logic lives in stm32f446xx_nvic.c for every driver,
	 *    see GPIO_IRQInterruptConfig for the same wrapper. */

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
	/* 1. One line: call NVIC_IRQPriorityConfig(IRQNumber, IRQPriority). */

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
	/* Read SR once into a local, and CR1 / CR3 for the enable bits.
	 *
	 * 1. TC  && TCIE:
	 *      if TxBusyState == UART_BUSY_IN_TX and TxLen == 0 -> UART_HandleTCInterrupt()
	 *
	 * 2. TXE && TXEIE:
	 *      if TxBusyState == UART_BUSY_IN_TX -> UART_HandleTXEInterrupt()
	 *
	 * 3. RXNE && RXNEIE:
	 *      if RxBusyState == UART_BUSY_IN_RX -> UART_HandleRXNEInterrupt()
	 *
	 * 4. CTS && CTSIE (CR3):   (not on UART4/UART5)
	 *      clear CTS (write 0), callback UART_EVENT_CTS
	 *
	 * 5. IDLE && IDLEIE:
	 *      clear with read SR -> read DR, callback UART_EVENT_IDLE
	 *
	 * 6. ORE && RXNEIE:
	 *      do NOT clear here if you want the app to read the last byte.
	 *      callback UART_ERROR_ORE. The app clears it with read SR -> read DR.
	 *
	 * 7. EIE (CR3) set, check FE, NF, ORE (multibuffer):
	 *      FE -> UART_ERROR_FE, NF -> UART_ERROR_NE, ORE -> UART_ERROR_ORE
	 *      all cleared with read SR -> read DR
	 *
	 * 8. PE && PEIE:
	 *      wait RXNE, then read SR -> read DR, callback UART_ERROR_PE */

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
	/* 1. If TxLen > 0: write one frame to DR (same 8/9-bit and parity rules as
	 *    UART_SendData), advance pTxBuffer, decrement TxLen.
	 * 2. If TxLen == 0 after that: clear TXEIE. Otherwise TXE fires forever,
	 *    because DR stays empty. TC will fire once the shift register is done. */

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
	/* 1. Clear TC (write 0 to SR TC).
	 * 2. Clear TCIE.
	 * 3. TxBusyState = UART_READY, pTxBuffer = NULL, TxLen = 0.
	 * 4. UART_ApplicationEventCallback(pUARTHandle, UART_EVENT_TX_CMPLT). */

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
	/* 1. Read one frame from DR (same 8/9-bit and parity rules as
	 *    UART_ReceiveData), advance pRxBuffer, decrement RxLen.
	 * 2. If RxLen == 0:
	 *      a. clear RXNEIE
	 *      b. RxBusyState = UART_READY, pRxBuffer = NULL
	 *      c. UART_ApplicationEventCallback(pUARTHandle, UART_EVENT_RX_CMPLT) */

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

__attribute__((weak)) void UART_ApplicationEventCallback(UART_Handle_t *pUARTHandle, uint8_t AppEv)
{
    // This is an empty placeholder.
    // The user can override this function in main.c without modifying the driver!
    (void)pUARTHandle;
    (void)AppEv;
}
