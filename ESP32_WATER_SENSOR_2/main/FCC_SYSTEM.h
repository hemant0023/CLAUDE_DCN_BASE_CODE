/*
 * FCC_SYSTEM.h
 *
 * What this device is used for and which screen is fitted.
 *   GET/PUT /FCC_SYSTEM_CONFIGURATION
 *   {"SYSTEM_CONFIGURATION":{"FCC_MODE":"DISPENSER_ATG","DISPLAY_TYPE":"LCD_20X4","DISPLAY_I2C_ADDRESS":39}}
 */
#ifndef MAIN_FCC_SYSTEM_H_
#define MAIN_FCC_SYSTEM_H_

#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>
#include <esp_http_server.h>

typedef enum { FCC_MODE_ONLY_DISPENSER, FCC_MODE_ONLY_ATG, FCC_MODE_DISPENSER_ATG, FCC_MODE_COUNT } FCC_MODE_t;
typedef enum { FCC_DISPLAY_NONE, FCC_DISPLAY_LCD_20X4, FCC_DISPLAY_OLED, FCC_DISPLAY_COUNT } FCC_DISPLAY_TYPE_t;

void        FCC_SYSTEM_LOAD(void);                 // after NVS, before everything else of the FCC
void        FCC_SYSTEM_START(void);                // dispensers, tanks, cloud, screen
void        FCC_SYSTEM_HTTP_REGISTER(httpd_handle_t server);    // all FCC pages

bool        FCC_HAS_DISPENSER(void);               // a change of the mode works at once, without restart
bool        FCC_HAS_ATG(void);
const char *FCC_MODE_NAME(void);
FCC_DISPLAY_TYPE_t FCC_DISPLAY_TYPE(uint8_t *I2C_ADDRESS);

esp_err_t   FCC_DISPLAY_START(void);               // FCC_DISPLAY.c

#endif /* MAIN_FCC_SYSTEM_H_ */
