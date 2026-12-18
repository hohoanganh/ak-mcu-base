/**
 ******************************************************************************
 * @brief:  hal_rs485.h for STM32F103: USART3 (PB10 TX, PB11 RX) + direction
 *          pin (port_cfg.h). RX: interrupt -> ring, time of the last byte.
 *          TX: TXE interrupt from the caller's buffer, then the TC interrupt
 *          releases the direction pin once the last stop bit is out.
 *          Same logic as port/stm32l151/rs485.c, on the F1 registers.
 ******************************************************************************
**/

#include "stm32f1xx.h"

#include "hal.h"
#include "hal_rs485.h"
#include "port_cfg.h"
#include "port_f103.h"

#define DIR_HIGH()		(PORT_RS485_DIR_GPIO->BSRR = (1U << PORT_RS485_DIR_PIN))
#define DIR_LOW()		(PORT_RS485_DIR_GPIO->BRR = (1U << PORT_RS485_DIR_PIN))

/* one writer (ISR: head), one reader (main loop: tail): no lock needed */
static volatile uint8_t rx_buf[PORT_RS485_RX_BUF];
static volatile uint16_t rx_head, rx_tail;
static volatile uint32_t rx_bytes;
static volatile uint32_t rx_last_ms;

/* hal_rs485_send() in flight: the ISR owns these until tx_busy drops */
static const uint8_t* volatile tx_ptr;
static volatile uint32_t tx_left;
static volatile uint8_t tx_busy;

void usart3_irq_handler(void) {
	uint32_t sr = USART3->SR;

	if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
		uint8_t c = (uint8_t)USART3->DR;	/* SR then DR read: clears RXNE and ORE */
		uint16_t next = (uint16_t)((rx_head + 1) & (PORT_RS485_RX_BUF - 1));

		rx_bytes++;
		rx_last_ms = hal_millis();
		/* full: drop the byte - the frame fails its CRC and the master repeats */
		if (next != rx_tail) {
			rx_buf[rx_head] = c;
			rx_head = next;
		}
	}

	if ((USART3->CR1 & USART_CR1_TXEIE) && (sr & USART_SR_TXE)) {
		USART3->DR = *tx_ptr;				/* SR read above + DR write: clears TC */
		tx_ptr = tx_ptr + 1;
		if (--tx_left == 0) {
			/* last byte in the shift register: wait for its stop bit */
			USART3->CR1 = (USART3->CR1 & ~USART_CR1_TXEIE) | USART_CR1_TCIE;
		}
	}
	else if ((USART3->CR1 & USART_CR1_TCIE) && (sr & USART_SR_TC)) {
		USART3->CR1 &= ~USART_CR1_TCIE;
		DIR_LOW();
		tx_busy = 0;
	}
}

static uint8_t format = HAL_RS485_8N1;

void hal_rs485_set_format(uint8_t f) {
	format = f <= HAL_RS485_8N2 ? f : HAL_RS485_8N1;
}

void hal_rs485_init(uint32_t baudrate) {
	uint32_t cr1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

	RCC->APB2ENR |= RCC_APB2ENR_IOPBEN | RCC_APB2ENR_AFIOEN;
	if (PORT_RS485_DIR_GPIO == GPIOA) {
		RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
	}
	RCC->APB1ENR |= RCC_APB1ENR_USART3EN;

	/* direction: output, low = receive */
	DIR_LOW();
	port_gpio_mode(PORT_RS485_DIR_GPIO, PORT_RS485_DIR_PIN, PORT_GPIO_OUT_PP_2M);

	/* PB10 TX: AF push-pull; PB11 RX: input pulled up (idles high while the
	 * transceiver output is off) */
	port_gpio_mode(GPIOB, 10, PORT_GPIO_AF_PP_50M);
	GPIOB->BSRR = 1U << 11;
	port_gpio_mode(GPIOB, 11, PORT_GPIO_IN_PULL);

	USART3->CR1 = 0;
	USART3->CR2 = (format == HAL_RS485_8N2) ? USART_CR2_STOP_1 : 0;	/* 2 stop bits */
	USART3->CR3 = 0;
	if (format == HAL_RS485_8E1 || format == HAL_RS485_8O1) {
		/* 8 data bits + parity = a 9-bit word; DR keeps the data in bits 0..7 */
		cr1 |= USART_CR1_M | USART_CR1_PCE | (format == HAL_RS485_8O1 ? USART_CR1_PS : 0);
	}
	USART3->BRR = (port_apb1_hz() + baudrate / 2U) / baudrate;

	rx_head = rx_tail = 0;
	rx_bytes = 0;
	rx_last_ms = hal_millis();
	tx_left = 0;
	tx_busy = 0;

	NVIC_SetPriority(USART3_IRQn, 2);
	NVIC_EnableIRQ(USART3_IRQn);

	USART3->CR1 = cr1;
}

int hal_rs485_getc(void) {
	int c;

	if (rx_tail == rx_head) {
		return -1;
	}
	c = rx_buf[rx_tail];
	rx_tail = (uint16_t)((rx_tail + 1) & (PORT_RS485_RX_BUF - 1));
	return c;
}

uint32_t hal_rs485_rx_bytes(void) {
	return rx_bytes;
}

uint8_t hal_rs485_tx_busy(void) {
	return tx_busy;
}

uint32_t hal_rs485_rx_idle_ms(void) {
	return hal_millis() - rx_last_ms;
}

/* with interrupts masked or from an ISR nothing would ever drain a send */
static uint8_t irq_usable(void) {
	return __get_PRIMASK() == 0 && (SCB->ICSR & SCB_ICSR_VECTACTIVE_Msk) == 0;
}

void hal_rs485_send(const uint8_t* data, uint32_t len) {
	if (len == 0) {
		return;
	}
	while (tx_busy) {
	}
	tx_ptr = data;
	tx_left = len;
	tx_busy = 1;
	DIR_HIGH();
	USART3->CR1 |= USART_CR1_TXEIE;		/* TX bits of CR1: only the ISR touches them while busy */
}

void hal_rs485_write(const uint8_t* data, uint32_t len) {
	if (len == 0) {
		return;
	}
	if (irq_usable()) {
		hal_rs485_send(data, len);
		while (tx_busy) {
		}
		return;
	}
	DIR_HIGH();
	while (len--) {
		while (!(USART3->SR & USART_SR_TXE)) {
		}
		USART3->DR = *data++;
	}
	/* TC, not TXE: the stop bit of the last byte must be on the wire */
	while (!(USART3->SR & USART_SR_TC)) {
	}
	DIR_LOW();
}
