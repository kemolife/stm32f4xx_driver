/*
 * stm32f446xx_dma.c
 *
 *  Created on: 15 Dec 2026
 *  Author: vitaliiantoniuk
 */

#include "stm32f446xx.h"
#include <stddef.h>

/* Each stream owns 6 flag bits. Streams 0 and 4 start at bit 0, 1 and 5 at 6,
 * 2 and 6 at 16, 3 and 7 at 22 (RM0390, DMA_LISR / DMA_HISR). */
static uint32_t flag_group_shift(uint8_t stream) {
	static const uint8_t shift[4] = { 0U, 6U, 16U, 22U };
	return shift[stream & 3U];
}

static volatile uint32_t *status_reg(const DMA_Handle_t *h) {
	return (h->Stream < 4U) ? &h->Instance->LISR : &h->Instance->HISR;
}

static volatile uint32_t *flag_clear_reg(const DMA_Handle_t *h) {
	return (h->Stream < 4U) ? &h->Instance->LIFCR : &h->Instance->HIFCR;
}

void DMA_PeriClockControl(DMA_RegDef_t *pDMAx, DRV_State_t State) {
	if (State == DRV_ENABLE) {
		if (pDMAx == DMA1) {
			DMA1_PCLK_EN();
		} else if (pDMAx == DMA2) {
			DMA2_PCLK_EN();
		}
	} else {
		if (pDMAx == DMA1) {
			DMA1_PCLK_DI();
		} else if (pDMAx == DMA2) {
			DMA2_PCLK_DI();
		}
	}
}

uint8_t DMA_IsRunning(const DMA_Handle_t *pDMAHandle) {
	return (pDMAHandle->Instance->S[pDMAHandle->Stream].CR & (1U << DMA_SxCR_EN)) ? 1U : 0U;
}

uint8_t DMA_GetFlagStatus(const DMA_Handle_t *pDMAHandle, uint32_t Flag) {
	uint32_t group = *status_reg(pDMAHandle) >> flag_group_shift(pDMAHandle->Stream);
	return (group & Flag) ? 1U : 0U;
}

void DMA_ClearFlags(const DMA_Handle_t *pDMAHandle, uint32_t Flags) {
	/* Write 1 to clear. Writing 0 to the other bits does nothing. */
	*flag_clear_reg(pDMAHandle) = (Flags & DMA_FLAG_ALL) << flag_group_shift(pDMAHandle->Stream);
}

DRV_Status_t DMA_Start(DMA_Handle_t *pDMAHandle, uint32_t PeriphAddr, uint32_t MemAddr, uint32_t Len) {
	if (Len == 0U || Len > DMA_MAX_TRANSFER_SIZE) {
		return DRV_ERROR;
	}

	/* The clock first: with it off every register reads 0 and ignores writes. */
	DMA_PeriClockControl(pDMAHandle->Instance, DRV_ENABLE);

	if (DMA_IsRunning(pDMAHandle)) {
		return DRV_BUSY;
	}

	volatile DMA_Stream_RegDef_t *stream = &pDMAHandle->Instance->S[pDMAHandle->Stream];
	const DMA_Config_t *cfg = &pDMAHandle->Config;

	stream->PAR  = PeriphAddr;
	stream->M0AR = MemAddr;
	stream->NDTR = Len;

	uint32_t cr = 0;
	cr |= (uint32_t)cfg->Channel        << DMA_SxCR_CHSEL;
	cr |= (uint32_t)cfg->Direction      << DMA_SxCR_DIR;
	cr |= (uint32_t)cfg->Priority       << DMA_SxCR_PL;
	cr |= (uint32_t)cfg->PeriphDataSize << DMA_SxCR_PSIZE;
	cr |= (uint32_t)cfg->MemDataSize    << DMA_SxCR_MSIZE;
	cr |= (uint32_t)cfg->PeriphInc      << DMA_SxCR_PINC;
	cr |= (uint32_t)cfg->MemInc         << DMA_SxCR_MINC;
	cr |= (uint32_t)cfg->Mode           << DMA_SxCR_CIRC;

	/* A stream does not start while old flags are set */
	DMA_ClearFlags(pDMAHandle, DMA_FLAG_ALL);

	stream->CR = cr | (1U << DMA_SxCR_EN);
	return DRV_OK;
}
