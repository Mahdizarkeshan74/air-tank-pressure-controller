/* Board support: pin mapping taken from Sheet1.SchDoc. */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void board_init(void);
uint32_t board_millis(void);
void board_delay_ms(uint32_t ms);
void board_delay_us(uint32_t us);      /* up to 900 us, usable with IRQs off */
uint32_t board_irq_lock(void);
void board_irq_unlock(uint32_t saved);
void board_watchdog_refresh(void);

void board_pump(bool on);
void board_valve(bool on);
void board_led(bool on);

void board_hx_sck(bool high);
bool board_hx_dout(void);

void board_lcd_rs(bool high);
void board_lcd_en(bool high);
void board_lcd_nibble(uint8_t nibble);
void board_lcd_bus_acquire(void);      /* PA9 becomes a GPIO                 */
void board_lcd_bus_release(void);      /* PA9 becomes USART1_TX again        */

void board_uart_send(const char *data, size_t len);

#endif
