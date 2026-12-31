/*
 * FCC_SYSTEM.h
 *
 * Which screen is fitted, the start of the parts of the device and the About page, GET /api/v1/about.
 * CHANGE 2026-12-28: the own storage of the screen and the contact page are removed.
 * REASON: they are in the settings topics DISPLAY and BRANDING.
 */
#ifndef MAIN_FCC_SYSTEM_H_
#define MAIN_FCC_SYSTEM_H_

#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>

/* CHANGE 2026-12-28: FCC_MODE removed.
 * REASON: no dispenser and tank parts. The type of operation is a setting, see SETUP_MENU.h. */
typedef enum { FCC_DISPLAY_NONE, FCC_DISPLAY_LCD_20X4, FCC_DISPLAY_OLED, FCC_DISPLAY_COUNT } FCC_DISPLAY_TYPE_t;

void        FCC_SYSTEM_START(void);                // RS485, change list, cloud, screen
void        FCC_SYSTEM_HTTP_REGISTER(void);    // all pages of these parts

FCC_DISPLAY_TYPE_t FCC_DISPLAY_TYPE(uint8_t *I2C_ADDRESS);

esp_err_t   FCC_DISPLAY_START(void);               // FCC_DISPLAY.c

#endif /* MAIN_FCC_SYSTEM_H_ */
