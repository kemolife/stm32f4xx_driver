/*
 * test_dma_uart.c
 *
 *  UART transmit and receive with DMA on USART1 (stream 7 TX, stream 2 RX, channel 4).
 *
 *  The tests read the DMA registers by raw address, on purpose: they must not
 *  depend on the DMA structs or macros you write.
 *
 *  Before every test DMA2 is reset and its clock is switched OFF, so your
 *  driver has to switch the clock on itself.
 *
 *  Pins: PA9 TX (D8), PA10 RX (D2), AF7.
 *  [LOOP] jumper wire PA9 (D8) <-> PA10 (D2) for the two data tests.
 */

#include <string.h>
#include "test_harness.h"

/* ---- DMA2 by raw address (RM0390, DMA register map) ----------------------- */
#define DMA2_ADDR        0x40026400UL
#define REG(off)         (*(volatile uint32_t *)(DMA2_ADDR + (off)))
#define DMA2_LISR        REG(0x00)
#define DMA2_HISR        REG(0x04)
#define S_CR(n)          REG(0x10U + 0x18U * (n) + 0x00U)
#define S_NDTR(n)        REG(0x10U + 0x18U * (n) + 0x04U)
#define S_PAR(n)         REG(0x10U + 0x18U * (n) + 0x08U)
#define S_M0AR(n)        REG(0x10U + 0x18U * (n) + 0x0CU)

#define CR_EN            (1U << 0)
#define CR_DIR_SHIFT     6
#define CR_CIRC          (1U << 8)
#define CR_PINC          (1U << 9)
#define CR_MINC          (1U << 10)
#define CR_PSIZE_SHIFT   11
#define CR_MSIZE_SHIFT   13
#define CR_CHSEL_SHIFT   25

#define TX_STREAM        7U            /* USART1_TX: DMA2 stream 7, channel 4 */
#define RX_STREAM        2U            /* USART1_RX: DMA2 stream 2, channel 4 (the exercise picks this one) */
#define TX_TC            (1U << 27)    /* HISR: TCIF7 */
#define TX_TE            (1U << 25)    /* HISR: TEIF7 */
#define RX_TC            (1U << 21)    /* LISR: TCIF2 */
#define RX_TE            (1U << 19)    /* LISR: TEIF2 */
#define DMA2_CLOCK_BIT   22U           /* RCC AHB1ENR / AHB1RSTR */

#define CYCLES_PER_MS    16000U        /* HSI, as in test_uart.c */

static UART_Handle_t uart1;
static uint8_t tx_buf[200];
static uint8_t rx_buf[200];

/* Raw helpers, no driver code -------------------------------------------- */

/* DMA2 back to reset values and its clock OFF: the driver must enable it. */
static void dma2_reset_clock_off(void) {
	RCC->AHB1ENR |= (1U << DMA2_CLOCK_BIT);
	S_CR(TX_STREAM) &= ~CR_EN;
	S_CR(RX_STREAM) &= ~CR_EN;
	test_wait_reg(&S_CR(TX_STREAM), CR_EN, 0, 10);
	test_wait_reg(&S_CR(RX_STREAM), CR_EN, 0, 10);
	RCC->AHB1RSTR |= (1U << DMA2_CLOCK_BIT);
	RCC->AHB1RSTR &= ~(1U << DMA2_CLOCK_BIT);
	RCC->AHB1ENR &= ~(1U << DMA2_CLOCK_BIT);
}

static void drain_rx_raw(void) {
	volatile uint32_t dummy;
	dummy = USART1->SR;
	dummy = USART1->DR;
	(void)dummy;
}

static void uart1_gpio_init(void) {
	GPIO_Handle_t pin;

	memset(&pin, 0, sizeof(pin));
	pin.Instance = GPIOA;
	pin.Config.Mode = GPIO_MODE_ALTFN;
	pin.Config.AltFunMode = 7;
	pin.Config.OPType = GPIO_OP_TYPE_PP;
	pin.Config.PuPdControl = GPIO_PIN_PU;
	pin.Config.Speed = GPIO_SPEED_FAST;

	GPIO_PeriClockControl(GPIOA, DRV_ENABLE);
	pin.Config.PinNumber = 9;
	GPIO_Init(&pin);
	pin.Config.PinNumber = 10;
	GPIO_Init(&pin);
}

/* Clean start: DMA2 reset and clock off, USART1 8N1 115200 TX+RX, enabled */
static void setup(void) {
	dma2_reset_clock_off();
	uart1_gpio_init();

	UART_PeriClockControl(USART1, DRV_ENABLE);
	UART_DeInit(USART1);
	memset(&uart1, 0, sizeof(uart1));
	uart1.Instance = USART1;
	uart1.Config.Mode = UART_MODE_TXRX;
	uart1.Config.Baud = UART_STD_BAUD_115200;
	uart1.Config.NoOfStopBits = UART_STOPBITS_1;
	uart1.Config.WordLength = UART_WORDLEN_8BITS;
	uart1.Config.ParityControl = UART_PARITY_DISABLE;
	uart1.Config.HWFlowControl = UART_HW_FLOW_CTRL_NONE;
	uart1.Config.OverSampling = UART_OVERSAMPLING_16;
	UART_Init(&uart1);
	UART_PeripheralControl(USART1, DRV_ENABLE);
	drain_rx_raw();

	memset(rx_buf, 0, sizeof(rx_buf));
	for (uint32_t i = 0; i < sizeof(tx_buf); i++) {
		tx_buf[i] = (uint8_t)(i * 7U + 3U);
	}
}

static void teardown(void) {
	UART_PeripheralControl(USART1, DRV_DISABLE);
	UART_DeInit(USART1);
	UART_PeriClockControl(USART1, DRV_DISABLE);
}

static int loop_wire_present(void) {
	int ok = test_wire_connected(GPIOA, 9, GPIOA, 10);
	uart1_gpio_init();
	if (!ok) {
		SKIP("jumper wire PA9 (D8) <-> PA10 (D2) missing");
	}
	return ok;
}

/* ========================================================================== */
/*   No wiring needed                                                         */
/* ========================================================================== */

static void test_bad_arguments(void) {
	setup();

	CHECK(UART_SendDataDMA(&uart1, NULL, 10) == DRV_ERROR,          "SendDataDMA(NULL) not refused");
	CHECK(UART_SendDataDMA(&uart1, tx_buf, 0) == DRV_ERROR,         "SendDataDMA(Len 0) not refused");
	CHECK(UART_SendDataDMA(&uart1, tx_buf, 65536U) == DRV_ERROR,    "SendDataDMA(Len 65536) not refused: NDTR is 16 bit");
	CHECK(UART_ReceiveDataDMA(&uart1, NULL, 10) == DRV_ERROR,       "ReceiveDataDMA(NULL) not refused");
	CHECK(UART_ReceiveDataDMA(&uart1, rx_buf, 0) == DRV_ERROR,      "ReceiveDataDMA(Len 0) not refused");
	CHECK(UART_ReceiveDataDMA(&uart1, rx_buf, 65536U) == DRV_ERROR, "ReceiveDataDMA(Len 65536) not refused");

	CHECK(!(RCC->AHB1ENR & (1U << DMA2_CLOCK_BIT)) || !(S_CR(TX_STREAM) & CR_EN),
	      "a refused call started a transfer");

	teardown();
}

static void test_tx_config_and_nonblocking(void) {
	setup();

	uint32_t t0 = test_cycles();
	DRV_Status_t st = UART_SendDataDMA(&uart1, tx_buf, sizeof(tx_buf));
	uint32_t call_cycles = test_cycles() - t0;

	CHECK(st == DRV_OK, "SendDataDMA did not return DRV_OK");

	/* 200 bytes need 17.4 ms on the wire. A call that waits for them is polling, not DMA. */
	CHECK(call_cycles < CYCLES_PER_MS, "SendDataDMA took longer than 1 ms: it must return at once");

	CHECK(RCC->AHB1ENR & (1U << DMA2_CLOCK_BIT), "DMA2 clock not enabled by the driver");
	CHECK(USART1->CR3 & (1U << USART_CR3_DMAT),  "USART1 CR3 DMAT not set");

	uint32_t cr = S_CR(TX_STREAM);
	CHECK(cr & CR_EN,                              "stream 7 not enabled");
	CHECK(((cr >> CR_CHSEL_SHIFT) & 7U) == 4U,     "stream 7 channel is not 4 (USART1_TX)");
	CHECK(((cr >> CR_DIR_SHIFT) & 3U) == 1U,       "direction is not memory to peripheral");
	CHECK(cr & CR_MINC,                            "memory increment (MINC) not set");
	CHECK(!(cr & CR_PINC),                         "peripheral increment (PINC) must be off");
	CHECK(((cr >> CR_PSIZE_SHIFT) & 3U) == 0U,     "peripheral size is not 8 bit");
	CHECK(((cr >> CR_MSIZE_SHIFT) & 3U) == 0U,     "memory size is not 8 bit");
	CHECK(!(cr & CR_CIRC),                         "circular mode must be off");
	CHECK(S_PAR(TX_STREAM) == (uint32_t)&USART1->DR, "peripheral address is not USART1 DR");
	CHECK(S_M0AR(TX_STREAM) == (uint32_t)tx_buf,     "memory address is not the buffer");

	uint32_t ndtr = S_NDTR(TX_STREAM);
	CHECK(ndtr > 0U && ndtr <= sizeof(tx_buf), "NDTR not in 1..200 while running");

	/* A second call while the first still runs */
	CHECK(UART_SendDataDMA(&uart1, tx_buf, 10) == DRV_BUSY, "second SendDataDMA while running did not return DRV_BUSY");
	CHECK(S_NDTR(TX_STREAM) <= ndtr, "the refused call disturbed the running transfer");

	CHECK(test_wait_reg(&DMA2_HISR, TX_TC, 1, 60), "TCIF7 never set: transfer did not complete");
	CHECK(S_NDTR(TX_STREAM) == 0U,                 "NDTR not 0 after the transfer");
	CHECK(!(S_CR(TX_STREAM) & CR_EN),              "stream 7 still enabled after the transfer");
	CHECK(!(DMA2_HISR & TX_TE),                    "transfer error flag (TEIF7) set");

	test_wait_reg(&USART1->SR, 1U << USART_SR_TC, 1, 10);
	teardown();
}

static void test_tx_rearm(void) {
	setup();

	CHECK(UART_SendDataDMA(&uart1, tx_buf, 20) == DRV_OK, "first SendDataDMA failed");
	CHECK(test_wait_reg(&DMA2_HISR, TX_TC, 1, 60),        "first transfer did not complete");
	test_wait_reg(&USART1->SR, 1U << USART_SR_TC, 1, 10);

	/* The stream refuses to start while its old flags are set. */
	CHECK(UART_SendDataDMA(&uart1, tx_buf, 20) == DRV_OK, "second SendDataDMA failed after a completed one");
	CHECK(!(DMA2_HISR & TX_TC),                           "TCIF7 still set after the new call: old flags not cleared");
	CHECK(test_wait_reg(&DMA2_HISR, TX_TC, 1, 60),        "second transfer did not complete (flags not cleared?)");
	CHECK(S_NDTR(TX_STREAM) == 0U,                        "NDTR not 0 after the second transfer");

	test_wait_reg(&USART1->SR, 1U << USART_SR_TC, 1, 10);
	teardown();
}

/* ========================================================================== */
/*   [LOOP] PA9 -> PA10                                                       */
/* ========================================================================== */

static void test_tx_data_loopback(void) {
	if (!loop_wire_present()) {
		return;
	}
	setup();

	CHECK(UART_SendDataDMA(&uart1, tx_buf, 64) == DRV_OK, "SendDataDMA failed");

	/* Read the bytes as they arrive, with raw register access */
	uint32_t got = 0;
	while (got < 64U) {
		if (!test_wait_reg(&USART1->SR, 1U << USART_SR_RXNE, 1, 20)) {
			break;
		}
		rx_buf[got++] = (uint8_t)USART1->DR;
	}

	CHECK(got == 64U, "fewer than 64 bytes came back");
	CHECK(memcmp(tx_buf, rx_buf, got) == 0, "received bytes differ from the sent bytes");
	CHECK(test_wait_reg(&DMA2_HISR, TX_TC, 1, 10), "TCIF7 not set");

	teardown();
}

static void test_rx_data_loopback(void) {
	if (!loop_wire_present()) {
		return;
	}
	setup();

	CHECK(UART_ReceiveDataDMA(&uart1, rx_buf, 32) == DRV_OK, "ReceiveDataDMA failed");

	CHECK(USART1->CR3 & (1U << USART_CR3_DMAR), "USART1 CR3 DMAR not set");
	uint32_t cr = S_CR(RX_STREAM);
	CHECK(cr & CR_EN,                          "stream 2 not enabled");
	CHECK(((cr >> CR_CHSEL_SHIFT) & 7U) == 4U, "stream 2 channel is not 4 (USART1_RX)");
	CHECK(((cr >> CR_DIR_SHIFT) & 3U) == 0U,   "direction is not peripheral to memory");
	CHECK(cr & CR_MINC,                        "memory increment (MINC) not set");
	CHECK(!(cr & CR_PINC),                     "peripheral increment (PINC) must be off");
	CHECK(S_PAR(RX_STREAM) == (uint32_t)&USART1->DR, "peripheral address is not USART1 DR");
	CHECK(S_M0AR(RX_STREAM) == (uint32_t)rx_buf,     "memory address is not the buffer");

	/* Send 32 bytes the plain polling way; the DMA must catch every one */
	CHECK(UART_SendData(&uart1, tx_buf, 32, TEST_TIMEOUT_MS) == DRV_OK, "UART_SendData failed");

	CHECK(test_wait_reg(&DMA2_LISR, RX_TC, 1, 20), "TCIF2 never set: receive did not complete");
	CHECK(S_NDTR(RX_STREAM) == 0U,                 "NDTR not 0 after the receive");
	CHECK(!(DMA2_LISR & RX_TE),                    "transfer error flag (TEIF2) set");
	CHECK(memcmp(tx_buf, rx_buf, 32) == 0,         "received bytes differ from the sent bytes");
	CHECK(!(USART1->SR & (1U << USART_SR_ORE)),    "overrun: the DMA was too slow or not running");

	teardown();
}

static void test_rx_rearm(void) {
	if (!loop_wire_present()) {
		return;
	}
	setup();

	for (uint32_t round = 0; round < 2U; round++) {
		memset(rx_buf, 0, 8);
		CHECK(UART_ReceiveDataDMA(&uart1, rx_buf, 8) == DRV_OK, "ReceiveDataDMA failed");
		CHECK(!(DMA2_LISR & RX_TC), "TCIF2 still set after the new call: old flags not cleared (stream 2 flags are in LISR)");

		CHECK(UART_SendData(&uart1, &tx_buf[round * 8U], 8, TEST_TIMEOUT_MS) == DRV_OK, "UART_SendData failed");
		CHECK(test_wait_reg(&DMA2_LISR, RX_TC, 1, 20), "receive did not complete");
		CHECK(S_NDTR(RX_STREAM) == 0U, "NDTR not 0 after the receive");
		CHECK(memcmp(&tx_buf[round * 8U], rx_buf, 8) == 0, "received bytes differ from the sent bytes");
	}

	teardown();
}

void test_suite_dma_uart(void) {
	test_suite_begin("dma_uart");

	test_run(test_bad_arguments,             "dma_uart_bad_arguments");
	test_run(test_tx_config_and_nonblocking, "dma_uart_tx_config_and_nonblocking");
	test_run(test_tx_rearm,                  "dma_uart_tx_rearm");
	test_run(test_tx_data_loopback,          "dma_uart_tx_data_loopback");
	test_run(test_rx_data_loopback,          "dma_uart_rx_data_loopback");
	test_run(test_rx_rearm,                  "dma_uart_rx_rearm");
}
