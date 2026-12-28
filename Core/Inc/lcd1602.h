/* HD44780 16x2 display, 4-bit mode, write only. */
#ifndef LCD1602_H
#define LCD1602_H

#include <stdint.h>

#define LCD_COLUMNS 16

void lcd_init(void);
void lcd_write_line(uint8_t row, const char *text);  /* pads to 16 columns */

#endif
