# Automatische Druckregelung für einen Luftbehälter

Firmware für den STM32G030K6T6 (C, STM32Cube HAL). Fällt der Druck im Behälter
unter einen unteren Grenzwert, startet die Pumpe. Ist der obere Grenzwert
erreicht, schaltet sie ab. Druck und Systemstatus werden per UART gesendet und
auf einem LCD 16x2 angezeigt.

[Persische Kurzanleitung](README.fa.md)

> **Stand:** Die Firmware kompiliert, und die Tests der Regellogik laufen auf
> dem PC fehlerfrei durch. Auf der echten Platine wurde sie noch nicht getestet.

## Funktionsweise

| Zustand | Pumpe |
|---|---|
| Druck unter 3,0 kPa | ein |
| Druck erreicht 6,0 kPa | aus |
| Dazwischen | behält ihren letzten Zustand (Hysterese) |
| 7,5 kPa oder mehr | aus, Überdruckalarm |
| Sensor antwortet nicht oder ist außerhalb des Messbereichs | aus, Sensorfehler |
| 120 s Laufzeit, ohne den Zielwert zu erreichen | aus bis zum Neustart (Leck, loser Schlauch) |

Alle Grenzwerte stehen in [`Core/Inc/app_config.h`](Core/Inc/app_config.h).
Status-LED: Dauerlicht = Pumpe läuft, kurzes Aufblitzen = Bereitschaft,
schnelles Blinken = Fehler.

## Hardware

Schaltplan (`Sheet1.SchDoc`) und Platine (`PCB1.PcbDoc`) liegen als
Altium-Designer-Dateien im Ordner [`hardware`](hardware).

| Bauteil | Funktion | MCU-Pins |
|---|---|---|
| MPS20N0040D + HX710 | Drucksensor (0-40 kPa) und 24-Bit-ADC | PA6 DOUT, PA7 SCK |
| ULN2803, Ausgänge 1-3 | Pumpe an P2 | PA3 |
| ULN2803, Ausgänge 6-8 | Magnetventil an P5 | PA2 |
| LCD 16x2 | Anzeige | PB6 RS, PB5 RW, PB8 E, PC6/PA9/PA8/PB2 Daten |
| UART TX | P4 Pin 2 | PA9 |
| LED DS2 | Status | PB1 |

Die Pumpe wird ohne PWM nur ein- und ausgeschaltet: PA3 hat beim STM32G030
keinen Timer-Ausgang.

### Vor der Inbetriebnahme prüfen

1. **LCD-Datenleitungen.** Im Schaltplan liegen DB0-DB3 des LCD an P3 und die
   Datenleitungen der MCU an P4. DB4-DB7 sind offen. Damit die Anzeige
   funktioniert, müssen P4 Pin 1, 2, 3, 4 mit LCD-Pin 11, 12, 13, 14 verbunden
   werden. Alles andere arbeitet auch ohne LCD.
2. **3,3-V-Versorgung.** Das Netz `vin_3.6` läuft über die Diode D2 und einen
   LM1117-3.3, die zusammen rund 2 V abfallen lassen. Mit echten 3,6 V am
   Eingang bekommt die MCU zu wenig Spannung. An `input` Pin 1 etwa 5,5-6 V
   anlegen.
3. **5-V-Versorgung.** Bei 6 V am Eingang bleiben nach D1 und LM1117-5 weniger
   als 5 V übrig. Sensor und ADC hängen an derselben Spannung, der Messwert
   ändert sich dadurch kaum. Der LCD-Kontrast muss eventuell nachgestellt
   werden.
4. **NRST.** Das Reset-Netz liegt an PA1 statt am NRST-Pin (auch im Schaltplan
   vermerkt). Im Programmiergerät "Software reset" verwenden, nicht "Connect
   under reset".
5. **Pumpenstrom.** Der ULN2803 ist thermisch begrenzt (etwa 1,3 W insgesamt).
   Den Pumpenstrom vor längerem Betrieb messen.

## Kalibrierung (einmalig erforderlich)

Der Nullpunkt des MPS20N0040D streut um bis zu ±25 mV, also um mehr als der
Messbereich des HX710 von ±20 mV. **Die Pumpe bleibt deshalb gesperrt, bis der
Sensor kalibriert ist.**

1. Firmware unverändert bauen und flashen, dann den seriellen Monitor öffnen.
2. Behälter zur Umgebung öffnen und `RAW` notieren. Das ist `CAL_RAW_ZERO`.
3. Einen bekannten Druck anlegen, z. B. 5 kPa (50 mbar) mit Handpumpe und
   Manometer, und `RAW` notieren. Das ist `CAL_RAW_SPAN`, der Druck in Pascal
   ist `CAL_SPAN_PA`.
4. Die drei Werte in `app_config.h` eintragen, `SENSOR_CALIBRATED` auf `1`
   setzen, neu bauen und flashen.

Bleibt `RAW` bei 8388607 oder -8388608 stehen, ist der ADC übersteuert: Der
Nullpunktfehler dieses Sensors oder der Druck ist zu groß. Mit dieser Schaltung
sind typischerweise nur etwa 8-15 kPa messbar, nicht die vollen 40 kPa.

## Magnetventil

`VALVE_MODE` passend zum Ventil einstellen: `VALVE_VENT_NC` (Standard, stromlos
geschlossen, öffnet nur bei Überdruck), `VALVE_VENT_NO`, `VALVE_INLET_NC` oder
`VALVE_UNUSED`.

## UART

9600 Baud, 8N1, 3,3 V, nur Senden. P4 Pin 2 mit RX eines USB-UART-Adapters
verbinden, GND mit GND. Alle 500 ms wird eine Zeile gesendet:

```
$T=12,P=6.05,RAW=123456,PUMP=1,VALVE=0,STATE=PUMPING*XX
```

`T` ist die Laufzeit in Sekunden, `P` der Druck in kPa (`--` = ungültig) und
`XX` die XOR-Prüfsumme aller Zeichen zwischen `$` und `*`. PA9 ist zugleich eine
LCD-Datenleitung. Deren Impulse dauern nur Mikrosekunden, ein Empfänger sollte
sie bei dieser Baudrate ignorieren. Zeilen mit falscher Prüfsumme verwerfen.

## Bauen, Flashen, Testen

Benötigt werden CMake ab 3.21, Make und `arm-none-eabi-gcc`.
Unter macOS: `brew install cmake` und `brew install --cask gcc-arm-embedded`.

```sh
cmake --preset firmware && cmake --build --preset firmware
STM32_Programmer_CLI -c port=SWD -w build/firmware/air_tank_controller.hex -rst
```

Programmierstecker P1: 1 = 3,3 V, 2 = SWDIO, 3 = SWCLK, 4 = GND.

Tests auf dem PC, ohne Platine:

```sh
cmake --preset tests && cmake --build --preset tests && ctest --preset tests
```

## Aufbau

- `Core/Src/pressure_control.c` - Pumpenlogik ohne Hardwarezugriff
- `Core/Src/sensor.c`, `hx710.c` - Messung und Filterung
- `Core/Src/report.c`, `lcd1602.c` - Texte für UART und Anzeige
- `Core/Src/board.c` - Pins und HAL
- `Drivers/` - STM32Cube HAL und CMSIS von STMicroelectronics und Arm, unter
  deren eigenen Lizenzen
- `hardware/` - Schaltplan und Platine (Altium Designer)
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
