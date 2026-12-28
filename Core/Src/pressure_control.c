#include "pressure_control.h"
#include "app_config.h"

void pc_init(pc_t *pc, const pc_config_t *cfg, uint32_t now_ms)
{
    pc->cfg = *cfg;
    pc->state = PC_WAIT_SENSOR;
    pc->last_ms = now_ms;
    pc->run_ms = 0;
    pc->off_ms = cfg->min_off_ms;
}

static pc_state_t next_state(const pc_t *pc, pc_sensor_t sensor, int32_t pa)
{
    const pc_config_t *c = &pc->cfg;

    if (pc->state == PC_FAULT_TIMEOUT) {
        return PC_FAULT_TIMEOUT;
    }
    if (sensor == PC_SENSOR_BAD) {
        return PC_FAULT_SENSOR;
    }
    if (sensor == PC_SENSOR_WAITING) {
        return PC_WAIT_SENSOR;
    }
    if (!c->calibrated) {
        return PC_UNCALIBRATED;
    }
    if (pa >= c->max_pa) {
        return PC_FAULT_OVERPRESSURE;
    }
    if (pc->state == PC_FAULT_OVERPRESSURE && pa > c->stop_pa) {
        return PC_FAULT_OVERPRESSURE;
    }
    if (pa >= c->stop_pa) {
        return PC_IDLE;
    }
    if (pc->state == PC_PUMPING) {
        return pc->run_ms >= c->max_run_ms ? PC_FAULT_TIMEOUT : PC_PUMPING;
    }
    if (pa < c->start_pa && pc->off_ms >= c->min_off_ms) {
        return PC_PUMPING;
    }
    return PC_IDLE;
}

pc_state_t pc_update(pc_t *pc, uint32_t now_ms, pc_sensor_t sensor, int32_t pressure_pa)
{
    uint32_t dt = now_ms - pc->last_ms;
    bool was_on = pc_pump_on(pc);

    pc->last_ms = now_ms;
    if (was_on) {
        pc->run_ms += dt;
    } else if (pc->off_ms < pc->cfg.min_off_ms) {
        pc->off_ms += dt;
    }

    pc->state = next_state(pc, sensor, pressure_pa);

    if (was_on && !pc_pump_on(pc)) {
        pc->off_ms = 0;
    }
    /* The run time survives a sensor dropout, so that a flickering sensor
     * cannot keep the pump running forever. */
    if (sensor == PC_SENSOR_OK && pressure_pa >= pc->cfg.stop_pa) {
        pc->run_ms = 0;
    }
    return pc->state;
}

bool pc_pump_on(const pc_t *pc)
{
    return pc->state == PC_PUMPING;
}

bool pc_valve_on(const pc_t *pc, int valve_mode)
{
    bool over = pc->state == PC_FAULT_OVERPRESSURE;

    switch (valve_mode) {
    case VALVE_VENT_NC:  return over;
    case VALVE_VENT_NO:  return !over;
    case VALVE_INLET_NC: return pc_pump_on(pc);
    default:             return false;
    }
}

bool pc_is_fault(const pc_t *pc)
{
    return pc->state >= PC_FAULT_SENSOR;
}

const char *pc_state_name(pc_state_t state)
{
    switch (state) {
    case PC_WAIT_SENSOR:        return "WAIT_SENSOR";
    case PC_IDLE:               return "IDLE";
    case PC_PUMPING:            return "PUMPING";
    case PC_UNCALIBRATED:       return "UNCALIBRATED";
    case PC_FAULT_SENSOR:       return "FAULT_SENSOR";
    case PC_FAULT_OVERPRESSURE: return "FAULT_OVERPRES";
    case PC_FAULT_TIMEOUT:      return "FAULT_TIMEOUT";
    }
    return "?";
}
