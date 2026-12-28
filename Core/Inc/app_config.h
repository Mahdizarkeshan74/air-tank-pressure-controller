/* All values you normally need to change are in this file. */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ---- Switching thresholds, in pascal (1000 Pa = 1 kPa = 10 mbar) ------- */
#define PRESSURE_START_PA      3000   /* pump ON  below this pressure        */
#define PRESSURE_STOP_PA       6000   /* pump OFF at or above this pressure  */
#define PRESSURE_MAX_PA        7500   /* overpressure alarm                  */

/* ---- Sensor calibration (see README, "Calibration") ---------------------
 * The pump stays locked until SENSOR_CALIBRATED is 1, because the zero offset
 * of an MPS20N0040D differs from part to part by more than the whole
 * switching range. Read RAW from the UART and enter it here.               */
#define SENSOR_CALIBRATED      0
#define CAL_RAW_ZERO           0L        /* RAW with the tank open to air    */
#define CAL_RAW_SPAN           2100000L  /* RAW at the reference pressure    */
#define CAL_SPAN_PA            5000L     /* reference pressure in pascal     */

/* ---- Pump protection ---------------------------------------------------- */
#define PUMP_MAX_RUN_MS        120000UL  /* leak / loose hose detection      */
#define PUMP_MIN_OFF_MS        2000UL    /* rest time between two starts     */

/* ---- Solenoid valve on P5 ----------------------------------------------- */
#define VALVE_UNUSED           0  /* output is never energised               */
#define VALVE_VENT_NC          1  /* vent, closed without power              */
#define VALVE_VENT_NO          2  /* vent, open without power                */
#define VALVE_INLET_NC         3  /* between pump and tank, closed w/o power */
#define VALVE_MODE             VALVE_VENT_NC

/* ---- Timing and communication ------------------------------------------- */
#define SENSOR_TIMEOUT_MS      500UL
#define TELEMETRY_PERIOD_MS    500UL
#define LCD_PERIOD_MS          300UL
/* PA9 is both UART TX and an LCD data line. Keep the baud rate at or below
 * 19200 so that a UART receiver ignores the short LCD pulses.              */
#define UART_BAUDRATE          9600UL

#endif
