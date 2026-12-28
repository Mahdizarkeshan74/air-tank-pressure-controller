#include "report.h"
#include <stdio.h>

/* "6.05" from 6050 Pa; no floating point printf needed. */
static void format_kpa(char *buf, size_t size, const report_t *r)
{
    int32_t pa = r->pressure_pa;
    unsigned long mag = (unsigned long)(pa < 0 ? -pa : pa);

    if (!r->pressure_valid) {
        (void)snprintf(buf, size, "--");
        return;
    }
    (void)snprintf(buf, size, "%s%lu.%02lu", pa < 0 ? "-" : "",
                   mag / 1000U, (mag % 1000U) / 10U);
}

size_t report_uart(char *buf, size_t size, const report_t *r)
{
    char kpa[16];
    uint8_t checksum = 0;

    format_kpa(kpa, sizeof kpa, r);
    int n = snprintf(buf, size, "$T=%lu,P=%s,RAW=%ld,PUMP=%d,VALVE=%d,STATE=%s",
                     (unsigned long)r->uptime_s, kpa, (long)r->raw,
                     r->pump, r->valve, pc_state_name(r->state));
    if (n < 0 || (size_t)n + 6 > size) {
        return 0;
    }
    for (int i = 1; i < n; i++) {
        checksum ^= (uint8_t)buf[i];
    }
    n += snprintf(buf + n, size - (size_t)n, "*%02X\r\n", checksum);
    return (size_t)n;
}

void report_lcd(char line1[17], char line2[17], const report_t *r)
{
    static const char *const text[] = {
        [PC_WAIT_SENSOR] = "Starting...",
        [PC_IDLE] = "Pump off",
        [PC_PUMPING] = "Pump ON",
        [PC_FAULT_SENSOR] = "SENSOR ERROR",
        [PC_FAULT_OVERPRESSURE] = "OVERPRESSURE",
        [PC_FAULT_TIMEOUT] = "PUMP TIMEOUT",
    };
    char kpa[16];

    if (r->state == PC_UNCALIBRATED) {
        (void)snprintf(line1, 17, "RAW %ld", (long)r->raw);
        (void)snprintf(line2, 17, "CALIBRATE SENSOR");
        return;
    }
    format_kpa(kpa, sizeof kpa, r);
    (void)snprintf(line1, 17, "P: %.8s kPa", kpa);
    (void)snprintf(line2, 17, "%s", text[r->state]);
}
