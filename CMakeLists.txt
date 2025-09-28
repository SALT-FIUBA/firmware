#THIS FILE IS AUTO GENERATED FROM THE TEMPLATE! DO NOT CHANGE!
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_VERSION 1)
cmake_minimum_required(VERSION 3.31)

# specify cross-compilers and tools
set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER  arm-none-eabi-gcc)
set(CMAKE_AR arm-none-eabi-ar)
set(CMAKE_OBJCOPY arm-none-eabi-objcopy)
set(CMAKE_OBJDUMP arm-none-eabi-objdump)
set(SIZE arm-none-eabi-size)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# project settings
project(NUCLEO-F429ZI C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 11)

#Uncomment for hardware floating point
#add_compile_definitions(ARM_MATH_CM4;ARM_MATH_MATRIX_CHECK;ARM_MATH_ROUNDING)
#add_compile_options(-mfloat-abi=hard -mfpu=fpv4-sp-d16)
#add_link_options(-mfloat-abi=hard -mfpu=fpv4-sp-d16)

#Uncomment for software floating point
#add_compile_options(-mfloat-abi=soft)

add_compile_options(-mcpu=cortex-m4 -mthumb -mthumb-interwork)
add_compile_options(-ffunction-sections -fdata-sections -fno-common -fmessage-length=0)

# uncomment to mitigate c++17 absolute addresses warnings
#set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-register")

# Enable assembler files preprocessing
add_compile_options($<$<COMPILE_LANGUAGE:ASM>:-x$<SEMICOLON>assembler-with-cpp>)

if ("${CMAKE_BUILD_TYPE}" STREQUAL "Release")
    message(STATUS "Maximum optimization for speed")
    add_compile_options(-Ofast)
elseif ("${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo")
    message(STATUS "Maximum optimization for speed, debug info included")
    add_compile_options(-Ofast -g)
elseif ("${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
    message(STATUS "Maximum optimization for size")
    add_compile_options(-Os)
else ()
    message(STATUS "Minimal optimization, debug info included")
    add_compile_options(-Og -g)
endif ()

include_directories(
        Core/Inc
        Drivers/STM32F4xx_HAL_Driver/Inc
        Drivers/STM32F4xx_HAL_Driver/Inc/Legacy
        Drivers/CMSIS/Device/ST/STM32F4xx/Include
        Drivers/CMSIS/Include LWIP/App
        LWIP/Target
        Middlewares/Third_Party/LwIP/src/include
        Middlewares/Third_Party/LwIP/system Drivers/BSP/Components/lan8742 Middlewares/Third_Party/LwIP/src/include/netif/ppp Middlewares/Third_Party/LwIP/src/include/lwip Middlewares/Third_Party/LwIP/src/include/lwip/apps Middlewares/Third_Party/LwIP/src/include/lwip/priv Middlewares/Third_Party/LwIP/src/include/lwip/prot Middlewares/Third_Party/LwIP/src/include/netif Middlewares/Third_Party/LwIP/src/include/compat/posix Middlewares/Third_Party/LwIP/src/include/compat/posix/arpa Middlewares/Third_Party/LwIP/src/include/compat/posix/net Middlewares/Third_Party/LwIP/src/include/compat/posix/sys Middlewares/Third_Party/LwIP/src/include/compat/stdc Middlewares/Third_Party/LwIP/system/arch wolfSSL Middlewares/Third_Party/wolfSSL_wolfSSL_wolfSSL/wolfssl/


        ## RKH
        mTime
        bsp

        third-party/rkh/source/fwk/inc
        third-party/rkh/source/mempool/inc
        third-party/rkh/source/queue/inc
        third-party/rkh/source/sm/inc
        third-party/rkh/source/sma/inc
        third-party/rkh/source/tmr/inc
        third-party/rkh/source/trc/inc

        third-party/rkh/source/portable/arm-cortex/rkhs/arm_cm4f/stm32

        ##  blinky example
        blinky

        ##  salt project

        third-party/jWrite/jWrite
        third-party/MQTT-C/include
        third-party/stm32-sapi/inc

        salt/utilities/rtime
        salt/utilities/mTime
        salt/utilities/date
        salt/utilities/epoch

        salt/simulation

        salt
        salt/configuration
        salt/bsp

        salt/state-machines/mqtt-protocol
        salt/state-machines/connector-manager
        salt/state-machines/module-manager
        salt/state-machines/logic

        #   salt/state-machines/tcp-conmgr
        salt/state-machines/wolfssl-tcp-conmgr
        salt/state-machines/tcp-mqttprot

        salt/peripherals/module-command
        salt/peripherals/module-power
        salt/peripherals/serial
        salt/peripherals/gps
        salt/peripherals/sim808
        salt/peripherals/ledPanel
        salt/peripherals/ihm
        salt/peripherals/relay-control
        salt/peripherals/analog-inputs
        salt/peripherals/pulse-counter
        salt/peripherals/teloc

        salt/utilities/emaFilter
        salt/utilities/parser
        salt/utilities/parser/sim900
        salt/utilities/parser/salt-command
        salt/utilities/ssp/src
        salt/utilities/aes
        salt/utilities/publisher

        utilities

        # blinky sys tick
        blinkySysTick

        rkh-mqttc/include

        mqttc-v116-sync
        network
)

add_definitions(-DDEBUG -DUSE_HAL_DRIVER -DSTM32F429xx -DMQTT_USE_WOLFSSL)

file(
        GLOB_RECURSE SOURCES "Core/*.*" "Middlewares/*.*" "LWIP/*.*" "wolfSSL/*.*" "Drivers/*.*"

        "bsp/stm32f4xx_nucleo_144.c"

        "third-party/MQTT-C/source/mqttc_pal.c"
        "third-party/MQTT-C/source/mqttc.c"

        "third-party/jWrite/jWrite/*.*"
        "third-party/MQTT-C/source/*.*"
        "third-party/stm32-sapi/src/*.*"

        "third-party/rkh/source/fwk/src/rkhfwk_bittbl.c"
        "third-party/rkh/source/fwk/src/rkhfwk_dynevt.c"
        "third-party/rkh/source/fwk/src/rkhfwk_evtpool.c"
        "third-party/rkh/source/fwk/src/rkhfwk_pubsub.c"
        "third-party/rkh/source/fwk/src/rkhfwk_rdygrp.c"
        "third-party/rkh/source/fwk/src/rkhfwk_sched.c"
        "third-party/rkh/source/fwk/src/rkhfwk_version.c"
        "third-party/rkh/source/mempool/src/rkhmempool.c"
        "third-party/rkh/source/queue/src/rkhqueue.c"
        "third-party/rkh/source/sm/src/rkhsm.c"
        "third-party/rkh/source/sma/src/rkhsma.c"
        "third-party/rkh/source/sma/src/rkhsma_prio.c"
        "third-party/rkh/source/sma/src/rkhsma_sync.c"
        "third-party/rkh/source/tmr/src/rkhtmr.c"
        "third-party/rkh/source/trc/src/rkhtrc_filter.c"
        "third-party/rkh/source/trc/src/rkhtrc_record.c"
        "third-party/rkh/source/trc/src/rkhtrc_stream.c"

        "third-party/rkh/source/portable/arm-cortex/rkhs/arm_cm4f/stm32/rkhport.c"

        "blinky/bsp/assert.c"

        "salt/simulation/*.*"

        "salt/bsp/*.*"
        "salt/configuration/*.*"
        "salt/peripherals/*.*"
        "salt/utilities/*.*"
        "salt/state-machines/module-manager/*.*"
        "salt/state-machines/logic/*.*"
        "salt/state-machines/tcp-mqttprot/*.*"

        "salt/state-machines/wolfssl-tcp-conmgr/*.*"

        "utilities/*.*"

        "rkh-mqttc/src/*.*"

        "mTime/*.*"

        "mqttc-v116-sync/*.*"

        "network/*.*"

        # blinky sys tick
        "blinkySysTick/blinkySysTick.c"
        "blinkySysTick/hook.c"


)

set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/STM32F429ZITX_FLASH.ld)

add_link_options(-Wl,-gc-sections,--print-memory-usage,-Map=${PROJECT_BINARY_DIR}/${PROJECT_NAME}.map)
add_link_options(-mcpu=cortex-m4 -mthumb -mthumb-interwork)
add_link_options(-T ${LINKER_SCRIPT})

add_executable(${PROJECT_NAME}.elf ${SOURCES} ${LINKER_SCRIPT})

set(HEX_FILE ${PROJECT_BINARY_DIR}/${PROJECT_NAME}.hex)
set(BIN_FILE ${PROJECT_BINARY_DIR}/${PROJECT_NAME}.bin)

add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -Oihex $<TARGET_FILE:${PROJECT_NAME}.elf> ${HEX_FILE}
        COMMAND ${CMAKE_OBJCOPY} -Obinary $<TARGET_FILE:${PROJECT_NAME}.elf> ${BIN_FILE}
        COMMENT "Building ${HEX_FILE}
Building ${BIN_FILE}")
