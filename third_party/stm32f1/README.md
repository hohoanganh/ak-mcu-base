# STM32F1 CMSIS device headers

From <https://github.com/STMicroelectronics/cmsis_device_f1> v4.3.5 (Apache-2.0, see LICENSE.md), only the
three headers the `stm32f103` port needs: `stm32f1xx.h`, `stm32f103xb.h`, `system_stm32f1xx.h`. The Cortex-M3
core header (`core_cm3.h`) comes from `third_party/stm32l1/CMSIS/Include`. No HAL, no SPL: the port talks to
the registers directly (`src/port/stm32f103/`).
