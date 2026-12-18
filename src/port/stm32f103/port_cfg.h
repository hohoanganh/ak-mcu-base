/**
 ******************************************************************************
 * @brief:  STM32F103C8 port configuration (medium density, 64K flash, 20K RAM).
 *
 *  Cortex-M3 at 72 MHz (HSE 8 MHz x 9; HSI/2 x 16 = 64 MHz if the crystal does
 *  not start). Flash 64K @ 0x08000000 in 1K pages, programmed by 16-bit half
 *  words, erased value 0xFF. No data EEPROM: the NVM of hal.h is emulated in
 *  the last two flash pages. No SPI NOR: OTA images are staged in internal
 *  flash, there is no BACKUP (no rollback) and no signed-image variant.
 *
 *    0x08000000  BOOT     12K  bootloader
 *    0x08003000  APP      25K  [header 256 B][app, vector @ 0x08003100]
 *    0x08009400  STAGING  25K  OTA image waiting for install
 *    0x0800F800  NVM       2K  two pages, boot_ctrl + crash log (hal_nvm)
 *
 *  The board part below (console, RS485, LED) is the default wiring; a project
 *  exported with tools/new_project.py edits it in its own copy.
 ******************************************************************************
**/

#ifndef __PORT_CFG_H__
#define __PORT_CFG_H__

#ifndef PORT_BOARD_NAME
#define PORT_BOARD_NAME			"ak-f103"
#endif

#define PORT_FLASH_PAGE			(1024UL)
#define PORT_FLASH_WRITE		(2UL)			/* half word */
#define PORT_BOOT_ADDR			(0x08000000UL)
#define PORT_BOOT_SIZE			(0x3000UL)
#define PORT_APP_ADDR			(0x08003000UL)
#define PORT_APP_SIZE			(0x6400UL)
#define PORT_STAGING_ADDR		(0x08009400UL)
#define PORT_STAGING_SIZE		(0x6400UL)
#define PORT_BACKUP_ADDR		(0UL)			/* no room: no rollback on this chip */
#define PORT_BACKUP_SIZE		(0UL)
#define PORT_NVM_ADDR			(0x0800F800UL)	/* 2 pages, EEPROM emulation */

#define PORT_STAGING_EXTERNAL	(0)
#define PORT_IMAGE_SIGN			(0)

#define PORT_RAM_START			(0x20000000UL)
#define PORT_RAM_END			(0x20005000UL)	/* 20K */

#define PORT_HSE_HZ				(8000000UL)		/* crystal; 0 = always run on HSI */

/* Console: USART1 (PA9 TX, PA10 RX) or USART2 (PA2 TX, PA3 RX) */
#ifndef PORT_CONSOLE_USART
#define PORT_CONSOLE_USART		(2)
#endif
#define PORT_CONSOLE_BAUD		(115200)
#define PORT_CONSOLE_RX_BUF		(256)		/* power of 2 */
#define PORT_CONSOLE_TX_BUF		(256)		/* power of 2, app only (boot TX is polled) */

/* RS485: USART3 (PB10 TX, PB11 RX), direction pin high = transmit */
#define PORT_RS485_DIR_GPIO		GPIOB
#define PORT_RS485_DIR_PIN		(12)
#define PORT_RS485_RX_BUF		(256)		/* power of 2, one full Modbus frame */

/* LED */
#define PORT_LED_GPIO			GPIOB
#define PORT_LED_PIN			(9)
#ifndef PORT_LED_ACTIVE_LOW
#define PORT_LED_ACTIVE_LOW		(0)
#endif

#endif /* __PORT_CFG_H__ */
