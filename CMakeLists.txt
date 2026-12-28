cmake_minimum_required(VERSION 3.21)
project(air_tank_controller C)
set(CMAKE_C_STANDARD 11)

if(NOT CMAKE_CROSSCOMPILING)
  # Native build: tests of the control logic and the drivers.
  enable_testing()
  add_executable(unit_tests tests/test_main.c Core/Src/pressure_control.c
    Core/Src/sensor.c Core/Src/hx710.c Core/Src/lcd1602.c Core/Src/report.c)
  target_include_directories(unit_tests PRIVATE Core/Inc)
  target_compile_options(unit_tests PRIVATE -Wall -Wextra -g)
  add_test(NAME unit_tests COMMAND unit_tests)
  return()
endif()

enable_language(ASM)
set(CPU -mcpu=cortex-m0plus -mthumb)
file(GLOB HAL_SOURCES CONFIGURE_DEPENDS Drivers/STM32G0xx_HAL_Driver/Src/*.c)
file(GLOB APP_SOURCES CONFIGURE_DEPENDS Core/Src/*.c)

add_executable(air_tank_controller ${APP_SOURCES} ${HAL_SOURCES}
  Core/Startup/startup_stm32g030xx.s)
target_compile_definitions(air_tank_controller PRIVATE STM32G030xx USE_HAL_DRIVER)
target_include_directories(air_tank_controller PRIVATE Core/Inc)
target_include_directories(air_tank_controller SYSTEM PRIVATE
  Drivers/STM32G0xx_HAL_Driver/Inc
  Drivers/CMSIS/Device/ST/STM32G0xx/Include
  Drivers/CMSIS/Include)
target_compile_options(air_tank_controller PRIVATE ${CPU}
  $<$<COMPILE_LANGUAGE:C>:-Os -g -ffunction-sections -fdata-sections>)
set_source_files_properties(${APP_SOURCES} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
target_link_options(air_tank_controller PRIVATE ${CPU}
  -T${CMAKE_SOURCE_DIR}/STM32G030K6TX_FLASH.ld --specs=nano.specs --specs=nosys.specs
  -Wl,--gc-sections -Wl,--print-memory-usage -Wl,-Map=air_tank_controller.map)
set_target_properties(air_tank_controller PROPERTIES
  LINK_DEPENDS ${CMAKE_SOURCE_DIR}/STM32G030K6TX_FLASH.ld)
add_custom_command(TARGET air_tank_controller POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:air_tank_controller> air_tank_controller.hex
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:air_tank_controller> air_tank_controller.bin)
