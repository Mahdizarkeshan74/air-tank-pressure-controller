#include "hx710.h"
#include "board.h"

bool hx710_ready(void)
{
    return !board_hx_dout();
}

int32_t hx710_read(void)
{
    uint32_t value = 0;
    /* PD_SCK high for more than 60 us would power the chip down. */
    uint32_t irq = board_irq_lock();

    for (int i = 0; i < 24; i++) {
        board_hx_sck(true);
        board_delay_us(1);
        value = (value << 1) | (board_hx_dout() ? 1U : 0U);
        board_hx_sck(false);
        board_delay_us(1);
    }
    /* 25th pulse: next conversion is the differential input at 10 Hz. */
    board_hx_sck(true);
    board_delay_us(1);
    board_hx_sck(false);
    board_irq_unlock(irq);

    return (int32_t)(value ^ 0x800000U) - 0x800000L;
}

bool hx710_saturated(int32_t raw)
{
    return raw >= HX710_RAW_MAX || raw <= HX710_RAW_MIN;
}
