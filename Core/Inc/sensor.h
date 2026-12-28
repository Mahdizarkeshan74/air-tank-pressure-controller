/* Filtering and conversion of raw ADC values to pascal. */
#ifndef SENSOR_H
#define SENSOR_H

#include <stdint.h>
#include "pressure_control.h"

#define SENSOR_AVERAGE 4
#define SENSOR_DISCARD 4   /* conversions the HX710 needs to settle */

typedef struct {
    int32_t samples[SENSOR_AVERAGE];
    uint8_t index;
    uint8_t count;
    uint8_t discard;
    uint32_t last_sample_ms;
    pc_sensor_t status;
    int32_t raw;           /* last value, or average once status is OK */
} sensor_t;

void sensor_init(sensor_t *s, uint32_t now_ms);
void sensor_add(sensor_t *s, uint32_t now_ms, int32_t raw);
void sensor_poll_timeout(sensor_t *s, uint32_t now_ms, uint32_t timeout_ms);
int32_t sensor_raw_to_pa(int32_t raw, int32_t raw_zero, int32_t raw_span, int32_t span_pa);

#endif
