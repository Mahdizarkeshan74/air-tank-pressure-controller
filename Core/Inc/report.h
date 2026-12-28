/* Text for the UART and the display. */
#ifndef REPORT_H
#define REPORT_H

#include <stddef.h>
#include <stdint.h>
#include "pressure_control.h"

typedef struct {
    uint32_t uptime_s;
    int32_t raw;
    int32_t pressure_pa;
    bool pressure_valid;
    bool pump;
    bool valve;
    pc_state_t state;
} report_t;

size_t report_uart(char *buf, size_t size, const report_t *r);
void report_lcd(char line1[17], char line2[17], const report_t *r);

#endif
