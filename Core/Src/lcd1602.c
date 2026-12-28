#include "lcd1602.h"
#include "board.h"

static void send_nibble(uint8_t nibble)
{
    /* DB5 shares PA9 with UART TX. It is low for a few microseconds only,
     * far less than half a UART bit, so a receiver rejects it as noise. */
    uint32_t irq = board_irq_lock();
    board_lcd_nibble(nibble);
    board_delay_us(1);
    board_lcd_en(true);
    board_delay_us(1);
    board_lcd_en(false);
    board_delay_us(1);
    board_lcd_nibble(0x0F);
    board_irq_unlock(irq);
}

static void send_byte(uint8_t value, bool is_data)
{
    board_lcd_rs(is_data);
    send_nibble(value >> 4);
    send_nibble(value & 0x0F);
    board_delay_us(50);
}

void lcd_init(void)
{
    board_delay_ms(50);
    board_lcd_bus_acquire();
    board_lcd_rs(false);
    send_nibble(0x3);
    board_delay_ms(5);
    send_nibble(0x3);
    board_delay_ms(1);
    send_nibble(0x3);
    board_delay_ms(1);
    send_nibble(0x2);            /* switch to 4-bit mode      */
    board_delay_us(50);
    send_byte(0x28, false);      /* 2 lines, 5x8 font         */
    send_byte(0x08, false);      /* display off               */
    send_byte(0x01, false);      /* clear                     */
    board_delay_ms(2);
    send_byte(0x06, false);      /* cursor moves right        */
    send_byte(0x0C, false);      /* display on, cursor hidden */
    board_lcd_bus_release();
}

void lcd_write_line(uint8_t row, const char *text)
{
    board_lcd_bus_acquire();
    send_byte(row == 0 ? 0x80 : 0xC0, false);
    for (int i = 0; i < LCD_COLUMNS; i++) {
        send_byte(*text ? (uint8_t)*text++ : ' ', true);
    }
    board_lcd_bus_release();
}
