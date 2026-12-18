/**
 ******************************************************************************
 * @brief:  STM32F103 port helpers a project may use for its own peripherals
 *          (ADC, timers, extra GPIO): clock values and the F1 GPIO mode
 *          nibbles. Includes the CMSIS device header.
 ******************************************************************************
**/

#ifndef __PORT_F103_H__
#define __PORT_F103_H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>

#include "stm32f1xx.h"

/* CNF[1:0]:MODE[1:0] of GPIOx_CRL / CRH */
#define PORT_GPIO_IN_ANALOG		(0x0U)
#define PORT_GPIO_IN_FLOAT		(0x4U)
#define PORT_GPIO_IN_PULL		(0x8U)		/* pull-up / -down chosen by ODR */
#define PORT_GPIO_OUT_PP_2M		(0x2U)
#define PORT_GPIO_OUT_PP_10M	(0x1U)
#define PORT_GPIO_OUT_OD_2M		(0x6U)
#define PORT_GPIO_AF_PP_50M		(0xBU)
#define PORT_GPIO_AF_OD_50M		(0xFU)

extern void port_gpio_mode(GPIO_TypeDef* gpio, uint32_t pin, uint32_t mode);

extern uint32_t port_apb1_hz(void);		/* USART2/3, TIM2..4 bus clock */
extern uint32_t port_apb2_hz(void);		/* USART1, ADC bus clock (ADC = APB2 / 6) */
extern uint8_t port_clock_from_hse(void);	/* 1: crystal ok (72 MHz), 0: HSI fallback (64 MHz) */

#ifdef __cplusplus
}
#endif

#endif /* __PORT_F103_H__ */
