# Automatic Pressure Control for an Air Tank

STM32G030K6T6 firmware (C, STM32Cube HAL). When the tank pressure drops below a
lower limit the pump starts; when the upper limit is reached the pump stops.
Pressure and system status are sent over UART and shown on a 16x2 LCD.

[راهنمای فارسی](README.fa.md)

> **Status:** the firmware compiles and the control logic passes its tests on a
> PC. It has not yet been run on the real board.

## How it works

| Condition | Pump |
|---|---|
| Pressure below 3.0 kPa | on |
| Pressure reaches 6.0 kPa | off |
| In between | keeps its last state, so it does not chatter |
| 7.5 kPa or more | off, overpressure alarm |
| Sensor silent or out of range | off, sensor error |
| 120 s of pumping without reaching the target | off until restart (leak, loose hose) |

All limits are in [`Core/Inc/app_config.h`](Core/Inc/app_config.h).
Status LED: steady = pumping, short flash = standby, fast blinking = fault.

## Hardware

| Part | Function | MCU pins |
|---|---|---|
| MPS20N0040D + HX710 | pressure sensor (0-40 kPa) and 24-bit ADC | PA6 DOUT, PA7 SCK |
| ULN2803, outputs 1-3 | pump on P2 | PA3 |
| ULN2803, outputs 6-8 | solenoid valve on P5 | PA2 |
| LCD 16x2 | display | PB6 RS, PB5 RW, PB8 E, PC6/PA9/PA8/PB2 data |
| UART TX | P4 pin 2 | PA9 |
| LED DS2 | status | PB1 |

The pump is switched on and off without PWM: PA3 has no timer output on the
STM32G030.

### Check these points on the board

1. **LCD data lines.** The schematic connects the LCD's DB0-DB3 to P3, and the
   MCU data lines to P4. DB4-DB7 are open. For the display to work, wire P4
   pins 1, 2, 3, 4 to LCD pins 11, 12, 13, 14. The rest works without the LCD.
2. **3.3 V supply.** The net `vin_3.6` passes diode D2 and then an LM1117-3.3,
   which together drop roughly 2 V. With a real 3.6 V input the MCU gets too
   little voltage. Feed `input` pin 1 with about 5.5-6 V.
3. **5 V supply.** From a 6 V input, D1 and the LM1117-5 leave less than 5 V.
   Sensor and ADC share this rail, so the reading is largely unaffected, but
   the LCD contrast may need adjusting.
4. **NRST.** The reset net goes to PA1 instead of the NRST pin (also noted in
   the schematic). Use software reset in the programmer, not "connect under
   reset".
5. **Pump current.** The ULN2803 is limited by heat (about 1.3 W in total).
   Check the pump current before long runs.

## Calibration (required once)

The zero offset of the MPS20N0040D varies by up to ±25 mV, more than the
±20 mV range of the HX710. **The pump therefore stays locked until the sensor
is calibrated.**

1. Build and flash the firmware as it is, and open the serial monitor.
2. With the tank open to the air, note `RAW`. This is `CAL_RAW_ZERO`.
3. Apply a known pressure, for example 5 kPa (50 mbar) with a hand pump and a
   gauge, and note `RAW`. This is `CAL_RAW_SPAN`; the pressure in pascal is
   `CAL_SPAN_PA`.
4. Enter the three values in `app_config.h`, set `SENSOR_CALIBRATED` to `1`,
   then build and flash again.

If `RAW` is stuck at 8388607 or -8388608, the ADC is saturated: the offset of
that sensor is too large, or the pressure is too high. With this circuit the
usable range is typically only around 8-15 kPa, not the sensor's full 40 kPa.

## Solenoid valve

Set `VALVE_MODE` to match the valve: `VALVE_VENT_NC` (default, opens only on
overpressure), `VALVE_VENT_NO`, `VALVE_INLET_NC` or `VALVE_UNUSED`.

## UART

9600 baud, 8N1, 3.3 V, transmit only. Connect P4 pin 2 to RX of a USB-UART
adapter, and GND to GND. One line every 500 ms:

```
$T=12,P=6.05,RAW=123456,PUMP=1,VALVE=0,STATE=PUMPING*XX
```

`T` is the uptime in seconds, `P` the pressure in kPa (`--` if invalid), and
`XX` the XOR of all characters between `$` and `*`. PA9 is also an LCD data
line; its pulses last only microseconds, so at this baud rate a receiver should
ignore them. Discard any line with a wrong checksum.

## Build, flash, test

Needs CMake 3.21+, Make and `arm-none-eabi-gcc`.
On macOS: `brew install cmake` and `brew install --cask gcc-arm-embedded`.

```sh
cmake --preset firmware && cmake --build --preset firmware
STM32_Programmer_CLI -c port=SWD -w build/firmware/air_tank_controller.hex -rst
```

Programming header P1: 1 = 3.3 V, 2 = SWDIO, 3 = SWCLK, 4 = GND.

Tests on the PC, no board needed:

```sh
cmake --preset tests && cmake --build --preset tests && ctest --preset tests
```

## Layout

- `Core/Src/pressure_control.c` - pump logic, no hardware access
- `Core/Src/sensor.c`, `hx710.c` - measurement and filtering
- `Core/Src/report.c`, `lcd1602.c` - UART and display text
- `Core/Src/board.c` - pins and HAL
- `Drivers/` - STM32Cube HAL and CMSIS by STMicroelectronics and Arm, under
  their own licenses
