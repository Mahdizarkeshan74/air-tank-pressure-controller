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
