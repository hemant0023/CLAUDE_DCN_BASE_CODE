/*
 * OLED_DISPLAY_SD1306.h
 *
 *  Created on: 26-Aug-2025
 *      Author: Acer
 */

#ifndef OLED_DISPLAY_SD1306_H
#define OLED_DISPLAY_SD1306_H

#include <stdbool.h>
#include <stdint.h>

// ---- Public APIs ----
void ssd1306_set_address(uint8_t address); // before ssd1306_init, 0x3C or 0x3D
void ssd1306_init(void);
void ssd1306_clear(void);
bool ssd1306_lost(void);                    // the last transfer had no answer
void ssd1306_set_contrast(uint8_t percent); // after ssd1306_init, 0 to 100
void ssd1306_draw_char(uint8_t x, uint8_t page, char c);
void ssd1306_draw_string(uint8_t x, uint8_t page, const char *str);
void ssd1306_clear_line(uint8_t page);
#endif




