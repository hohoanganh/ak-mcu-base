# Port STM32F103C8 (medium density, 64K flash, 20K RAM): builds boot.elf/.bin,
# app.elf/.bin and app.img. Register-level code on the CMSIS device header in
# third_party/stm32f1 (core_cm3.h from third_party/stm32l1/CMSIS/Include; no HAL,
# no SPL). Staging in internal flash, no BACKUP, no signed images.
# RS485 on USART3 (PB10/PB11, direction PB12): AK_MODBUS slave | master | none.
set(PORT_DIR ${SRC}/port/stm32f103)

find_package(Python3 COMPONENTS Interpreter REQUIRED)

if(AK_MODBUS STREQUAL "gateway")
	message(FATAL_ERROR "stm32f103: no TCP port, AK_MODBUS=gateway is not available")
endif()
if(AK_IMAGE_SIGN)
	message(FATAL_ERROR "stm32f103: no signed-image variant (no room for a 16K bootloader)")
endif()

# flash map of port_cfg.h, handed to the linker scripts
set(BOOT_SIZE 0x3000)
set(APP_PART_SIZE 0x6400)
message(STATUS "STM32F103: BOOT ${BOOT_SIZE}, APP partition ${APP_PART_SIZE}, staging internal")

set(PORT_INC
	${PORT_DIR}
	${ROOT}/third_party/stm32f1/Include
	${ROOT}/third_party/stm32l1/CMSIS/Include
)

set(MCU_FLAGS -mcpu=cortex-m3 -mthumb -mfloat-abi=soft)

option(AK_LTO "Build boot/app with -flto" ON)
if(AK_LTO)
	list(APPEND MCU_FLAGS -flto)
endif()

set(MCU_DEFS STM32F103xB)
set(MCU_WARN -Wall -Wextra -Wno-unused-parameter -Wshadow -Wundef -Wdouble-promotion -Wvla)

if(AK_MODBUS STREQUAL "none")
	set(PORT_MB_SRC "")
	set(PORT_MB_LIBS "")
else()
	add_library(nanomodbus STATIC ${ROOT}/third_party/nanomodbus/nanomodbus.c)
	target_include_directories(nanomodbus PUBLIC ${ROOT}/third_party/nanomodbus)
	target_compile_definitions(nanomodbus PUBLIC ${MB_DEFS})
	target_compile_definitions(nanomodbus PRIVATE __STDC_NO_VLA__=1)
	target_compile_options(nanomodbus PRIVATE ${MCU_FLAGS} -Os -g -ffunction-sections -fdata-sections)
	set(PORT_MB_SRC ${MB_SRC} ${PORT_DIR}/rs485.c)
	set(PORT_MB_LIBS nanomodbus)
endif()

# Worst-case stack at build time (tools/stack_report.py), as in port/stm32l151
option(AK_STACK_REPORT "Check the worst-case stack of boot/app at link time" ON)
set(AK_STACK_MIN_MARGIN 2048 CACHE STRING "Bytes of stack RAM that must stay unused in the worst case")
if(AK_STACK_REPORT AND NOT AK_LTO)
	message(WARNING "AK_STACK_REPORT needs AK_LTO (one call graph of the final code): off")
	set(AK_STACK_REPORT OFF)
endif()

function(ak_firmware name ldscript)
	cmake_parse_arguments(FW "" "" "SOURCES;DEFS;INCS" ${ARGN})
	add_executable(${name} ${FW_SOURCES})
	set_target_properties(${name} PROPERTIES SUFFIX ".elf")
	target_include_directories(${name} PRIVATE ${FW_INCS} ${BASE_INC} ${PORT_INC})
	target_compile_definitions(${name} PRIVATE ${MCU_DEFS} ${VERSION_DEFS} ${FW_DEFS})
	target_compile_options(${name} PRIVATE ${MCU_FLAGS} -Os -g -ffunction-sections -fdata-sections ${MCU_WARN} -Werror)
	target_link_options(${name} PRIVATE ${MCU_FLAGS}
		-T${PORT_DIR}/${ldscript} -L${PORT_DIR}
		-Wl,--defsym=__app_part_size=${APP_PART_SIZE} -Wl,--defsym=__boot_size=${BOOT_SIZE}
		-nostartfiles --specs=nano.specs
		-Wl,--gc-sections -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${name}.map -Wl,--print-memory-usage)
	target_link_libraries(${name} PRIVATE c gcc)
	set_target_properties(${name} PROPERTIES LINK_DEPENDS "${PORT_DIR}/${ldscript};${PORT_DIR}/sections.ld")
	if(AK_STACK_REPORT)
		target_link_options(${name} PRIVATE -fcallgraph-info=su)
		add_custom_command(TARGET ${name} PRE_LINK
			COMMAND ${CMAKE_COMMAND} -E rm -f ${name}.elf.ltrans0.ltrans.ci ${name}.elf.ltrans1.ltrans.ci
				${name}.elf.ltrans2.ltrans.ci ${name}.elf.ltrans3.ltrans.ci
			WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
		add_custom_command(TARGET ${name} POST_BUILD
			COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/stack_report.py $<TARGET_FILE:${name}>
				--nm ${CMAKE_NM} --min-margin ${AK_STACK_MIN_MARGIN} --glob
				${CMAKE_CURRENT_BINARY_DIR}/${name}.elf.ltrans*.ci
			COMMENT "${name}: worst-case stack")
	endif()
endfunction()

ak_firmware(boot boot.ld
	SOURCES
		${PORT_DIR}/startup.c ${PORT_DIR}/port_stm32f103.c
		${COMMON_SRC} ${FW_SRC} ${BOOT_SRC}
	DEFS AK_BOOTLOADER
)
add_custom_command(TARGET boot POST_BUILD
	COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:boot> ${CMAKE_CURRENT_BINARY_DIR}/boot.bin
	COMMENT "boot.bin")

ak_firmware(app app.ld
	SOURCES
		${PORT_DIR}/startup.c ${PORT_DIR}/port_stm32f103.c ${PORT_DIR}/fw_header.c
		${KERNEL_SRC} ${COMMON_SRC} ${FW_SRC} ${SYS_SRC} ${APP_SRC} ${PORT_MB_SRC}
	INCS ${SRC}/app ${MB_INC}
	DEFS ${APP_KERNEL_DEFS}
)
target_link_libraries(app PRIVATE ${PORT_MB_LIBS})
ak_use_rust(app thumbv7m-none-eabi)
add_custom_command(TARGET app POST_BUILD
	COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:app> ${CMAKE_CURRENT_BINARY_DIR}/app.bin
	COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/mkimage.py patch ${CMAKE_CURRENT_BINARY_DIR}/app.bin
		-o ${CMAKE_CURRENT_BINARY_DIR}/app.img --elf $<TARGET_FILE:app> --objcopy ${CMAKE_OBJCOPY}
	COMMENT "app.img (patched header)")
