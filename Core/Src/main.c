/* Automatic pressure control for an air tank, STM32G030K6T6. */
#include "app_config.h"
#include "board.h"
#include "hx710.h"
#include "lcd1602.h"
#include "pressure_control.h"
#include "report.h"
#include "sensor.h"

_Static_assert(PRESSURE_START_PA < PRESSURE_STOP_PA, "start must be below stop");
_Static_assert(PRESSURE_STOP_PA < PRESSURE_MAX_PA, "stop must be below max");
_Static_assert(CAL_RAW_SPAN != CAL_RAW_ZERO, "calibration points must differ");
_Static_assert(!SENSOR_CALIBRATED ||
               (CAL_RAW_ZERO + (CAL_RAW_SPAN - CAL_RAW_ZERO) * (long long)PRESSURE_MAX_PA / CAL_SPAN_PA < 0x7FFFFFLL &&
                CAL_RAW_ZERO + (CAL_RAW_SPAN - CAL_RAW_ZERO) * (long long)PRESSURE_MAX_PA / CAL_SPAN_PA > -0x800000LL),
               "PRESSURE_MAX_PA is outside the measuring range of the HX710");
_Static_assert(UART_BAUDRATE <= 19200UL, "PA9 is shared with the LCD");

static bool led_level(const pc_t *pc, uint32_t now)
{
    if (pc_pump_on(pc)) {
        return true;                    /* steady: pump is running      */
    }
    if (pc_is_fault(pc)) {
        return (now / 100U) % 2U == 0;  /* fast blinking: fault         */
    }
    return now % 2000U < 100U;          /* short flash: standby         */
}

int main(void)
{
    static const pc_config_t config = {
        .start_pa = PRESSURE_START_PA,
        .stop_pa = PRESSURE_STOP_PA,
        .max_pa = PRESSURE_MAX_PA,
        .max_run_ms = PUMP_MAX_RUN_MS,
        .min_off_ms = PUMP_MIN_OFF_MS,
        .calibrated = SENSOR_CALIBRATED,
    };
    pc_t control;
    sensor_t sensor;
    uint32_t last_telemetry = 0;
    uint32_t last_lcd = 0;

    board_init();
    lcd_init();
    sensor_init(&sensor, board_millis());
    pc_init(&control, &config, board_millis());

    for (;;) {
        uint32_t now = board_millis();

        if (hx710_ready()) {
            sensor_add(&sensor, now, hx710_read());
        }
        sensor_poll_timeout(&sensor, now, SENSOR_TIMEOUT_MS);

        int32_t pa = sensor_raw_to_pa(sensor.raw, CAL_RAW_ZERO, CAL_RAW_SPAN, CAL_SPAN_PA);
        pc_update(&control, now, sensor.status, pa);

        bool pump = pc_pump_on(&control);
        bool valve = pc_valve_on(&control, VALVE_MODE);
        board_pump(pump);
        board_valve(valve);
        board_led(led_level(&control, now));

        report_t report = {
            .uptime_s = now / 1000U,
            .raw = sensor.raw,
            .pressure_pa = pa,
            .pressure_valid = config.calibrated && sensor.status == PC_SENSOR_OK,
            .pump = pump,
            .valve = valve,
            .state = control.state,
        };
        if (now - last_telemetry >= TELEMETRY_PERIOD_MS) {
            char line[112];
            last_telemetry = now;
            board_uart_send(line, report_uart(line, sizeof line, &report));
        }
        if (now - last_lcd >= LCD_PERIOD_MS) {
            char line1[17], line2[17];
            last_lcd = now;
            report_lcd(line1, line2, &report);
            lcd_write_line(0, line1);
            lcd_write_line(1, line2);
        }
        board_watchdog_refresh();
    }
}
