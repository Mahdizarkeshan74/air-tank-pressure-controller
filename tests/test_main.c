/* Runs on the PC. board_* functions are replaced by simulated hardware. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_config.h"
#include "board.h"
#include "hx710.h"
#include "lcd1602.h"
#include "pressure_control.h"
#include "report.h"
#include "sensor.h"

#define CHECK(x) do { if (!(x)) { \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

/* ---- simulated HX710 and LCD ------------------------------------------- */
static uint32_t hx_word;
static int hx_pulses, irq_depth;
static uint8_t lcd_bus, lcd_log[64];
static bool lcd_rs, lcd_owned;
static int lcd_nibbles;
static bool lcd_rs_log[64];

void board_delay_ms(uint32_t ms) { CHECK(irq_depth == 0); (void)ms; }
void board_delay_us(uint32_t us) { (void)us; }
uint32_t board_irq_lock(void) { irq_depth++; return 0; }
void board_irq_unlock(uint32_t s) { (void)s; irq_depth--; }
void board_hx_sck(bool high) { if (high) { CHECK(irq_depth == 1); hx_pulses++; } }
bool board_hx_dout(void)
{
    if (hx_pulses == 0) return false;
    if (hx_pulses > 24) return true;
    return (hx_word >> (24 - hx_pulses)) & 1U;
}
void board_lcd_rs(bool high) { lcd_rs = high; }
void board_lcd_nibble(uint8_t n) { CHECK(lcd_owned); lcd_bus = n; }
void board_lcd_bus_acquire(void) { lcd_owned = true; }
void board_lcd_bus_release(void) { CHECK(lcd_bus == 0x0F); lcd_owned = false; }
void board_lcd_en(bool high)
{
    if (!high) {
        CHECK(lcd_nibbles < 64);
        lcd_rs_log[lcd_nibbles] = lcd_rs;
        lcd_log[lcd_nibbles++] = lcd_bus;
    }
}

/* ---- tests --------------------------------------------------------------- */
static const pc_config_t cfg = { 3000, 6000, 7500, 120000, 2000, true };

static void test_cycle(void)
{
    pc_t pc;
    pc_init(&pc, &cfg, 0);
    CHECK(pc_update(&pc, 0, PC_SENSOR_WAITING, 0) == PC_WAIT_SENSOR);
    CHECK(pc_update(&pc, 100, PC_SENSOR_OK, 4500) == PC_IDLE);
    CHECK(pc_update(&pc, 200, PC_SENSOR_OK, 3000) == PC_IDLE);
    CHECK(pc_update(&pc, 300, PC_SENSOR_OK, 2999) == PC_PUMPING);
    CHECK(pc_update(&pc, 400, PC_SENSOR_OK, 4500) == PC_PUMPING);
    CHECK(pc_update(&pc, 500, PC_SENSOR_OK, 5999) == PC_PUMPING);
    CHECK(pc_update(&pc, 600, PC_SENSOR_OK, 6000) == PC_IDLE);
    CHECK(pc_update(&pc, 700, PC_SENSOR_OK, 4500) == PC_IDLE);
    CHECK(pc_update(&pc, 800, PC_SENSOR_OK, 2000) == PC_IDLE);   /* rest time */
    CHECK(pc_update(&pc, 2600, PC_SENSOR_OK, 2000) == PC_PUMPING);
}

static void test_faults(void)
{
    pc_t pc;
    pc_init(&pc, &cfg, 0);
    CHECK(pc_update(&pc, 0, PC_SENSOR_OK, 1000) == PC_PUMPING);
    CHECK(pc_update(&pc, 100, PC_SENSOR_BAD, 1000) == PC_FAULT_SENSOR);
    CHECK(!pc_pump_on(&pc));
    CHECK(pc_update(&pc, 3000, PC_SENSOR_OK, 1000) == PC_PUMPING);
    CHECK(pc_update(&pc, 3100, PC_SENSOR_OK, 7500) == PC_FAULT_OVERPRESSURE);
    CHECK(pc_valve_on(&pc, VALVE_VENT_NC) && !pc_valve_on(&pc, VALVE_VENT_NO));
    CHECK(!pc_valve_on(&pc, VALVE_INLET_NC) && !pc_valve_on(&pc, VALVE_UNUSED));
    CHECK(pc_update(&pc, 3200, PC_SENSOR_OK, 6500) == PC_FAULT_OVERPRESSURE);
    CHECK(pc_update(&pc, 3300, PC_SENSOR_OK, 6000) == PC_IDLE);
    CHECK(!pc_valve_on(&pc, VALVE_VENT_NC) && pc_valve_on(&pc, VALVE_VENT_NO));
}

static void test_timeout(void)
{
    pc_t pc;
    uint32_t t = 0xFFFFF000U;           /* also crosses the tick overflow */
    uint32_t on_time = 0;
    pc_init(&pc, &cfg, t);
    for (int i = 0; i < 20000 && pc.state != PC_FAULT_TIMEOUT; i++, t += 100) {
        /* the sensor drops out every 5 s and must not reset the timer */
        pc_update(&pc, t, i % 50 == 49 ? PC_SENSOR_BAD : PC_SENSOR_OK, 1000);
        on_time += pc_pump_on(&pc) ? 100 : 0;
    }
    CHECK(pc.state == PC_FAULT_TIMEOUT);
    CHECK(on_time >= 119000 && on_time <= 121000);
    CHECK(pc_update(&pc, t + 100000, PC_SENSOR_OK, 7000) == PC_FAULT_TIMEOUT);
    CHECK(!pc_pump_on(&pc));
}

static void test_uncalibrated(void)
{
    pc_config_t c = cfg;
    pc_t pc;
    c.calibrated = false;
    pc_init(&pc, &c, 0);
    CHECK(pc_update(&pc, 5000, PC_SENSOR_OK, 0) == PC_UNCALIBRATED);
    CHECK(!pc_pump_on(&pc));
}

/* Tank that fills while pumping and leaks all the time. */
static void test_tank_simulation(void)
{
    pc_t pc;
    double pa = 0;
    int starts = 0;
    bool was_on = false;
    pc_init(&pc, &cfg, 0);
    for (uint32_t t = 0; t < 600000; t += 100) {
        pc_update(&pc, t, PC_SENSOR_OK, (int32_t)pa);
        CHECK(!pc_is_fault(&pc));
        bool on = pc_pump_on(&pc);
        starts += on && !was_on;
        was_on = on;
        pa += on ? 30 : -5;
        CHECK(pa < 6100);
        CHECK(t < 60000 || pa > 2900);
    }
    CHECK(starts >= 5 && starts <= 12);
}

static int32_t read_hx(uint32_t word)
{
    hx_word = word;
    hx_pulses = 0;
    CHECK(hx710_ready());
    int32_t raw = hx710_read();
    CHECK(hx_pulses == 25 && irq_depth == 0);
    return raw;
}

static void test_hx710(void)
{
    CHECK(read_hx(0x000001) == 1);
    CHECK(read_hx(0xFFFFFF) == -1);
    CHECK(read_hx(0x123456) == 0x123456);
    CHECK(hx710_saturated(read_hx(0x7FFFFF)));
    CHECK(hx710_saturated(read_hx(0x800000)));
    CHECK(!hx710_saturated(read_hx(0x7FFFFE)));
}

static void test_sensor(void)
{
    sensor_t s;
    sensor_init(&s, 0);
    for (int i = 0; i < 7; i++) {
        sensor_add(&s, 100U * i, 1000 + i);
        CHECK(s.status == PC_SENSOR_WAITING);
    }
    sensor_add(&s, 700, 1009);
    CHECK(s.status == PC_SENSOR_OK && s.raw == (1004 + 1005 + 1006 + 1009) / 4);
    sensor_poll_timeout(&s, 1199, 500);
    CHECK(s.status == PC_SENSOR_OK);
    sensor_poll_timeout(&s, 1200, 500);
    CHECK(s.status == PC_SENSOR_BAD);
    for (int i = 0; i < 8; i++) sensor_add(&s, 1300, 5);
    CHECK(s.status == PC_SENSOR_OK);
    sensor_add(&s, 1400, HX710_RAW_MAX);
    CHECK(s.status == PC_SENSOR_BAD);

    CHECK(sensor_raw_to_pa(100, 100, 2100100, 5000) == 0);
    CHECK(sensor_raw_to_pa(2100100, 100, 2100100, 5000) == 5000);
    CHECK(sensor_raw_to_pa(-8000000, 8000000, 1000000, 5000) == 11428); /* swapped wires */
}

static void test_report(void)
{
    char buf[112], a[17], b[17];
    report_t r = { 12, -1234, 6050, true, true, false, PC_PUMPING };
    size_t n = report_uart(buf, sizeof buf, &r);
    const char *body = "$T=12,P=6.05,RAW=-1234,PUMP=1,VALVE=0,STATE=PUMPING*";
    CHECK(n == strlen(buf) && strncmp(buf, body, strlen(body)) == 0);
    unsigned sum = 0, got = 0;
    for (const char *p = buf + 1; *p != '*'; p++) sum ^= (unsigned char)*p;
    CHECK(sscanf(strchr(buf, '*'), "*%02X", &got) == 1 && got == sum);
    printf("example line: %s", buf);
    report_lcd(a, b, &r);
    CHECK(!strcmp(a, "P: 6.05 kPa") && !strcmp(b, "Pump ON"));
    r.pressure_pa = -50;
    report_lcd(a, b, &r);
    CHECK(!strcmp(a, "P: -0.05 kPa"));
    r = (report_t){ 4294967295U, -8388608, -2147483647, true, true, true, PC_FAULT_OVERPRESSURE };
    CHECK(report_uart(buf, sizeof buf, &r) > 0);
}

static void test_lcd(void)
{
    lcd_init();
    static const uint8_t init[] = { 3, 3, 3, 2, 2, 8, 0, 8, 0, 1, 0, 6, 0, 0xC };
    CHECK(lcd_nibbles == (int)sizeof init && !memcmp(lcd_log, init, sizeof init));
    lcd_nibbles = 0;
    lcd_write_line(1, "Hi");
    CHECK(lcd_nibbles == 34 && !lcd_owned);
    CHECK(lcd_log[0] == 0xC && lcd_log[1] == 0 && !lcd_rs_log[0]);
    CHECK(lcd_log[2] == 4 && lcd_log[3] == 8 && lcd_rs_log[2]);    /* 'H' */
    CHECK(lcd_log[32] == 2 && lcd_log[33] == 0);                   /* ' ' */
}

int main(void)
{
    test_cycle();
    test_faults();
    test_timeout();
    test_uncalibrated();
    test_tank_simulation();
    test_hx710();
    test_sensor();
    test_report();
    test_lcd();
    puts("all tests passed");
    return 0;
}
