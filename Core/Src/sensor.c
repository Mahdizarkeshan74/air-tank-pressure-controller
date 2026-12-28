#include "sensor.h"
#include "hx710.h"

static void restart(sensor_t *s)
{
    s->index = 0;
    s->count = 0;
    s->discard = SENSOR_DISCARD;
}

void sensor_init(sensor_t *s, uint32_t now_ms)
{
    restart(s);
    s->last_sample_ms = now_ms;
    s->status = PC_SENSOR_WAITING;
    s->raw = 0;
}

void sensor_add(sensor_t *s, uint32_t now_ms, int32_t raw)
{
    s->last_sample_ms = now_ms;

    if (hx710_saturated(raw)) {
        s->raw = raw;
        s->status = PC_SENSOR_BAD;
        restart(s);
        return;
    }
    if (s->discard > 0) {
        s->discard--;
        return;
    }
    s->samples[s->index] = raw;
    s->index = (uint8_t)((s->index + 1) % SENSOR_AVERAGE);
    if (s->count < SENSOR_AVERAGE) {
        s->count++;
    }
    if (s->count == SENSOR_AVERAGE) {
        int32_t sum = 0;      /* 4 x 24 bit fits easily */
        for (int i = 0; i < SENSOR_AVERAGE; i++) {
            sum += s->samples[i];
        }
        s->raw = sum / SENSOR_AVERAGE;
        s->status = PC_SENSOR_OK;
    }
}

void sensor_poll_timeout(sensor_t *s, uint32_t now_ms, uint32_t timeout_ms)
{
    if (now_ms - s->last_sample_ms >= timeout_ms) {
        s->last_sample_ms = now_ms;
        s->status = PC_SENSOR_BAD;
        restart(s);
    }
}

int32_t sensor_raw_to_pa(int32_t raw, int32_t raw_zero, int32_t raw_span, int32_t span_pa)
{
    return (int32_t)(((int64_t)raw - raw_zero) * span_pa / ((int64_t)raw_span - raw_zero));
}
