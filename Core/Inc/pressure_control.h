/* Two-point pressure controller. Contains no hardware access. */
#ifndef PRESSURE_CONTROL_H
#define PRESSURE_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    PC_WAIT_SENSOR,      /* no valid measurement since power-up          */
    PC_IDLE,             /* pressure is sufficient, pump off             */
    PC_PUMPING,          /* pump on                                      */
    PC_UNCALIBRATED,     /* pump locked until the sensor is calibrated   */
    PC_FAULT_SENSOR,     /* no data or sensor out of range               */
    PC_FAULT_OVERPRESSURE,
    PC_FAULT_TIMEOUT     /* target not reached in time; needs a restart  */
} pc_state_t;

typedef struct {
    int32_t start_pa;
    int32_t stop_pa;
    int32_t max_pa;
    uint32_t max_run_ms;
    uint32_t min_off_ms;
    bool calibrated;
} pc_config_t;

typedef enum { PC_SENSOR_WAITING, PC_SENSOR_OK, PC_SENSOR_BAD } pc_sensor_t;

typedef struct {
    pc_config_t cfg;
    pc_state_t state;
    uint32_t last_ms;
    uint32_t run_ms;     /* pump run time since the target was last reached */
    uint32_t off_ms;     /* time since the pump was switched off            */
} pc_t;

void pc_init(pc_t *pc, const pc_config_t *cfg, uint32_t now_ms);
pc_state_t pc_update(pc_t *pc, uint32_t now_ms, pc_sensor_t sensor, int32_t pressure_pa);
bool pc_pump_on(const pc_t *pc);
bool pc_valve_on(const pc_t *pc, int valve_mode);
bool pc_is_fault(const pc_t *pc);
const char *pc_state_name(pc_state_t state);

#endif
