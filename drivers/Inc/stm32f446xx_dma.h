/*
 * stm32f446xx_dma.h
 *
 *  Created on: 15 Dec 2026
 *  Author: vitaliiantoniuk
 *
 *  DMA controller driver. One DMA_Handle_t describes one stream. A peripheral
 *  driver (UART, I2C, SPI) owns the request mapping (which stream and channel
 *  serve it) and calls DMA_Start. See RM0390, "DMA request mapping".
 */
#ifndef INC_STM32F446XX_DMA_H_
#define INC_STM32F446XX_DMA_H_

#include "stm32f446xx.h"

#define DMA_MAX_TRANSFER_SIZE        0xFFFFU   /* NDTR is a 16-bit register */

/* @DMA_Direction (raw value of SxCR DIR) */
#define DMA_DIRECTION_PERIPH_TO_MEM  0
#define DMA_DIRECTION_MEM_TO_PERIPH  1
#define DMA_DIRECTION_MEM_TO_MEM     2

/* @DMA_Mode */
#define DMA_MODE_NORMAL              0
#define DMA_MODE_CIRCULAR            1

/* @DMA_Increment */
#define DMA_INC_DISABLE              0
#define DMA_INC_ENABLE               1

/* @DMA_DataSize (raw value of SxCR PSIZE / MSIZE) */
#define DMA_DATA_SIZE_BYTE           0
#define DMA_DATA_SIZE_HALFWORD       1
#define DMA_DATA_SIZE_WORD           2

/* @DMA_Priority (raw value of SxCR PL) */
#define DMA_PRIORITY_LOW             0
#define DMA_PRIORITY_MEDIUM          1
#define DMA_PRIORITY_HIGH            2
#define DMA_PRIORITY_VERY_HIGH       3

/* Flag selectors for DMA_GetFlagStatus, positions inside the stream's flag group */
#define DMA_FLAG_FE                  (1U << DMA_ISR_FEIF)
#define DMA_FLAG_DME                 (1U << DMA_ISR_DMEIF)
#define DMA_FLAG_TE                  (1U << DMA_ISR_TEIF)
#define DMA_FLAG_HT                  (1U << DMA_ISR_HTIF)
#define DMA_FLAG_TC                  (1U << DMA_ISR_TCIF)
#define DMA_FLAG_ALL                 (DMA_FLAG_FE | DMA_FLAG_DME | DMA_FLAG_TE | DMA_FLAG_HT | DMA_FLAG_TC)

typedef struct {
	uint8_t Channel;          /* 0..7, from the request mapping table (@Channel)   */
	uint8_t Direction;        /* @DMA_Direction                                    */
	uint8_t Mode;             /* @DMA_Mode                                         */
	uint8_t PeriphInc;        /* @DMA_Increment                                    */
	uint8_t MemInc;           /* @DMA_Increment                                    */
	uint8_t PeriphDataSize;   /* @DMA_DataSize                                     */
	uint8_t MemDataSize;      /* @DMA_DataSize                                     */
	uint8_t Priority;         /* @DMA_Priority                                     */
} DMA_Config_t;

typedef struct {
	DMA_RegDef_t *Instance;   /* DMA1 or DMA2                                      */
	uint8_t       Stream;     /* 0..7                                              */
	DMA_Config_t  Config;
} DMA_Handle_t;

/* ========================================================================== */
/*                       DRIVER API FOR DMA                                   */
/* ========================================================================== */

/**
 * @brief  Enables or disables the clock of a DMA controller
 * @param  pDMAx: DMA1 or DMA2
 * @param  State: DRV_ENABLE or DRV_DISABLE
 */
void DMA_PeriClockControl(DMA_RegDef_t *pDMAx, DRV_State_t State);

/**
 * @brief  Configures the stream, clears its flags and starts a transfer
 * @param  pDMAHandle: stream and its configuration
 * @param  PeriphAddr: address of the peripheral data register
 * @param  MemAddr: address of the memory buffer
 * @param  Len: number of data items (not bytes), 1..DMA_MAX_TRANSFER_SIZE
 * @return DRV_OK (started), DRV_BUSY (the stream is still running, nothing touched)
 *         or DRV_ERROR (bad length)
 * @Note   switches the DMA clock on itself. Returns at once, the transfer runs in the background.
 */
DRV_Status_t DMA_Start(DMA_Handle_t *pDMAHandle, uint32_t PeriphAddr, uint32_t MemAddr, uint32_t Len);

/**
 * @brief  Reports whether the stream is enabled (a transfer is running)
 * @return 1 if running, 0 otherwise. With the DMA clock off this reads 0.
 */
uint8_t DMA_IsRunning(const DMA_Handle_t *pDMAHandle);

/**
 * @brief  Reads a status flag of the stream
 * @param  Flag: one of DMA_FLAG_FE, DMA_FLAG_DME, DMA_FLAG_TE, DMA_FLAG_HT, DMA_FLAG_TC
 * @return 1 if set, 0 otherwise
 */
uint8_t DMA_GetFlagStatus(const DMA_Handle_t *pDMAHandle, uint32_t Flag);

/**
 * @brief  Clears the status flags of the stream
 * @param  Flags: DMA_FLAG_* bits ORed together, or DMA_FLAG_ALL
 */
void DMA_ClearFlags(const DMA_Handle_t *pDMAHandle, uint32_t Flags);

#endif /* INC_STM32F446XX_DMA_H_ */
