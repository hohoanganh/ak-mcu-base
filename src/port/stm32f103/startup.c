/**
 ******************************************************************************
 * @brief:  STM32F103 startup (shared by boot and app; boot is built with
 *          -DAK_BOOTLOADER). Same scheme as the other ports: boot never calls
 *          the app directly, it sets a flag in .noinit RAM and resets;
 *          reset_handler sees the flag and jumps before touching any
 *          peripheral, so the app always starts from a clean chip.
 *
 *  Every interrupt has a weak handler name: a project defines the one it
 *  needs (dma1_ch1_irq_handler, adc1_2_irq_handler, tim2_irq_handler...).
 ******************************************************************************
**/

#include <stdint.h>

#include "stm32f1xx.h"

#include "port_cfg.h"
#include "port_stm32.h"
#include "hal.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
extern uint8_t _heap_start;

extern int main(void);
extern void hal_init(void);

void reset_handler(void);
void default_handler(void);
void hard_fault_handler(void);
void systick_handler(void);

#define WEAK_IRQ(name)	void name(void) __attribute__((weak, alias("default_handler")))

WEAK_IRQ(nmi_handler);
WEAK_IRQ(mem_manage_handler);
WEAK_IRQ(bus_fault_handler);
WEAK_IRQ(usage_fault_handler);
WEAK_IRQ(svc_handler);
WEAK_IRQ(debug_mon_handler);
WEAK_IRQ(pendsv_handler);
WEAK_IRQ(exti0_irq_handler);
WEAK_IRQ(exti1_irq_handler);
WEAK_IRQ(exti2_irq_handler);
WEAK_IRQ(exti3_irq_handler);
WEAK_IRQ(exti4_irq_handler);
WEAK_IRQ(dma1_ch1_irq_handler);
WEAK_IRQ(dma1_ch2_irq_handler);
WEAK_IRQ(dma1_ch3_irq_handler);
WEAK_IRQ(dma1_ch4_irq_handler);
WEAK_IRQ(dma1_ch5_irq_handler);
WEAK_IRQ(dma1_ch6_irq_handler);
WEAK_IRQ(dma1_ch7_irq_handler);
WEAK_IRQ(adc1_2_irq_handler);
WEAK_IRQ(exti9_5_irq_handler);
WEAK_IRQ(tim1_up_irq_handler);
WEAK_IRQ(tim2_irq_handler);
WEAK_IRQ(tim3_irq_handler);
WEAK_IRQ(tim4_irq_handler);
WEAK_IRQ(i2c1_ev_irq_handler);
WEAK_IRQ(i2c1_er_irq_handler);
WEAK_IRQ(spi1_irq_handler);
WEAK_IRQ(spi2_irq_handler);
WEAK_IRQ(usart1_irq_handler);
WEAK_IRQ(usart2_irq_handler);
WEAK_IRQ(usart3_irq_handler);
WEAK_IRQ(exti15_10_irq_handler);

port_noinit_t port_noinit __attribute__((section(".noinit")));

__attribute__((section(".isr_vector"), used))
void (* const isr_vector[])(void) = {
	(void (*)(void))(&_estack),
	reset_handler,
	nmi_handler,
	hard_fault_handler,
	mem_manage_handler,
	bus_fault_handler,
	usage_fault_handler,
	0, 0, 0, 0,
	svc_handler,
	debug_mon_handler,
	0,
	pendsv_handler,
	systick_handler,

	/* IRQ 0..42 (STM32F103 medium density) */
	default_handler,		/*  0 WWDG */
	default_handler,		/*  1 PVD */
	default_handler,		/*  2 TAMPER */
	default_handler,		/*  3 RTC */
	default_handler,		/*  4 FLASH */
	default_handler,		/*  5 RCC */
	exti0_irq_handler,		/*  6 EXTI0 */
	exti1_irq_handler,		/*  7 EXTI1 */
	exti2_irq_handler,		/*  8 EXTI2 */
	exti3_irq_handler,		/*  9 EXTI3 */
	exti4_irq_handler,		/* 10 EXTI4 */
	dma1_ch1_irq_handler,	/* 11 DMA1_Channel1 */
	dma1_ch2_irq_handler,	/* 12 DMA1_Channel2 */
	dma1_ch3_irq_handler,	/* 13 DMA1_Channel3 */
	dma1_ch4_irq_handler,	/* 14 DMA1_Channel4 */
	dma1_ch5_irq_handler,	/* 15 DMA1_Channel5 */
	dma1_ch6_irq_handler,	/* 16 DMA1_Channel6 */
	dma1_ch7_irq_handler,	/* 17 DMA1_Channel7 */
	adc1_2_irq_handler,		/* 18 ADC1_2 */
	default_handler,		/* 19 USB_HP_CAN1_TX */
	default_handler,		/* 20 USB_LP_CAN1_RX0 */
	default_handler,		/* 21 CAN1_RX1 */
	default_handler,		/* 22 CAN1_SCE */
	exti9_5_irq_handler,	/* 23 EXTI9_5 */
	default_handler,		/* 24 TIM1_BRK */
	tim1_up_irq_handler,	/* 25 TIM1_UP */
	default_handler,		/* 26 TIM1_TRG_COM */
	default_handler,		/* 27 TIM1_CC */
	tim2_irq_handler,		/* 28 TIM2 */
	tim3_irq_handler,		/* 29 TIM3 */
	tim4_irq_handler,		/* 30 TIM4 */
	i2c1_ev_irq_handler,	/* 31 I2C1_EV */
	i2c1_er_irq_handler,	/* 32 I2C1_ER */
	default_handler,		/* 33 I2C2_EV */
	default_handler,		/* 34 I2C2_ER */
	spi1_irq_handler,		/* 35 SPI1 */
	spi2_irq_handler,		/* 36 SPI2 */
	usart1_irq_handler,		/* 37 USART1 */
	usart2_irq_handler,		/* 38 USART2 */
	usart3_irq_handler,		/* 39 USART3 */
	exti15_10_irq_handler,	/* 40 EXTI15_10 */
	default_handler,		/* 41 RTC_Alarm */
	default_handler,		/* 42 USBWakeUp */
};

#if defined(AK_BOOTLOADER)
static void __attribute__((noreturn, naked)) start_app(uint32_t sp, uint32_t pc) {
	__asm volatile (
		"msr msp, r0	\n"
		"bx  r1			\n"
	);
}
#endif

static uint8_t read_reset_reason(void) {
	uint8_t r = HAL_RESET_REASON_UNKNOWN;
	uint32_t csr = RCC->CSR;

	if (csr & RCC_CSR_PORRSTF) {
		r = HAL_RESET_REASON_POWER_ON;
	}
	else if (csr & (RCC_CSR_IWDGRSTF | RCC_CSR_WWDGRSTF)) {
		r = HAL_RESET_REASON_WATCHDOG;
	}
	else if (csr & RCC_CSR_SFTRSTF) {
		r = HAL_RESET_REASON_SOFTWARE;
	}
	else if (csr & RCC_CSR_PINRSTF) {
		r = HAL_RESET_REASON_PIN;
	}
	RCC->CSR |= RCC_CSR_RMVF;
	return r;
}

void reset_handler(void) {
	uint32_t* src;
	uint32_t* dst;

#if defined(AK_BOOTLOADER)
	/* jump requested by hal_jump_to_app(): do it now, chip is still clean */
	if (port_noinit.jump_magic == PORT_JUMP_MAGIC) {
		uint32_t vt = port_noinit.jump_addr;
		port_noinit.jump_magic = 0;
		if (vt >= PORT_APP_ADDR && vt < PORT_APP_ADDR + PORT_APP_SIZE) {
			SCB->VTOR = vt;
			start_app(((uint32_t*)vt)[0], ((uint32_t*)vt)[1]);
		}
	}

	/* real reset cause, handed to the app via .noinit */
	port_noinit.reset_reason = read_reset_reason();
	port_noinit.reason_magic = PORT_REASON_MAGIC;
#else
	if (port_noinit.reason_magic != PORT_REASON_MAGIC) {
		/* app started without boot (debugger) */
		port_noinit.reset_reason = read_reset_reason();
		port_noinit.reason_magic = PORT_REASON_MAGIC;
	}
#endif

	/* our own vector table, wherever this image sits; the clock is set up in
	 * hal_init(), the chip runs on HSI 8 MHz until then */
	SCB->VTOR = (uint32_t)isr_vector;

	for (src = &_sidata, dst = &_sdata; dst < &_edata;) {
		*dst++ = *src++;
	}
	for (dst = &_sbss; dst < &_ebss;) {
		*dst++ = 0;
	}

	/* stack watermark, see hal_stack_unused() */
	for (dst = (uint32_t*)&_heap_start, src = (uint32_t*)__get_MSP() - 16; dst < src;) {
		*dst++ = PORT_STACK_FILL;
	}

	hal_init();
	main();

	for (;;) {
	}
}

void default_handler(void) {
	for (;;) {
	}
}
