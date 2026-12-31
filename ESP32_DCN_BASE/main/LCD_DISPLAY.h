#ifndef LCD_DISPLAY_H
#define LCD_DISPLAY_H

#include "BOARD_CONFIG.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LCD_ROWS 4
#define LCD_COLS 20
#define LCD_DEFAULT_CONFIG() { .port = I2C_PORT, .address = 0x27, \
    .io_timeout_ms = 50, .lock_timeout_ms = 100, .retry_ms = 1000, \
    .backlight_active_high = true, .bus_mutex = NULL }

typedef struct {
    i2c_port_t port;
    uint8_t address;             /* 7-bit address, NOT shifted */
    uint32_t io_timeout_ms;      /* Per I2C transaction */
    uint32_t lock_timeout_ms;    /* LCD and optional shared-bus mutex waits */
    uint32_t retry_ms;           /* Minimum interval between recovery attempts */
    bool backlight_active_high;
    SemaphoreHandle_t bus_mutex; /* Optional: SAME mutex used by other bus clients */
} lcd_config_t;

typedef struct {
    bool online;                 /* Last communication was successful */
    bool raw_mode;
    esp_err_t last_error;        /* Last communication/recovery error */
    uint32_t error_count;
    uint32_t init_count;         /* Successful initializations (including recovery) */
} lcd_status_t;

/* Call begin once from the startup task after the legacy I2C bus is installed.
 * If begin returns a communication error, service() will retry later.
 * Do not call begin concurrently; do not delete/reconfigure the bus while in use. */
esp_err_t lcd_begin(const lcd_config_t *config);
esp_err_t lcd_init(void);         /* Explicit reinitialization; preserves desired screen */
esp_err_t lcd_service(void);      /* Periodic recovery when offline; no bus traffic if healthy */
esp_err_t lcd_probe(void);        /* Optional PCF8574 ACK check; cannot confirm LCD contents */
esp_err_t lcd_get_status(lcd_status_t *status);

/* Standalone bus setup ONLY. Do not call on a bus already used by other devices. */
esp_err_t lcd_i2c_master_init(i2c_port_t port, int sda, int scl);
esp_err_t LCD_INITILIZED(void);   /* Standalone GPIO21/22 convenience wrapper */

/* Zero-based coordinates. Printable ASCII text; clipped at column 20, no wrap. */
esp_err_t lcd_set_cursor(uint8_t row, uint8_t col);
esp_err_t lcd_write(const char *str);
esp_err_t lcd_send_data(uint8_t data);
esp_err_t lcd_write_at(uint8_t row, uint8_t col, const char *str);
esp_err_t lcd_write_line(uint8_t row, const char *str); /* Pads remaining columns */
esp_err_t lcd_write_frame(const char *const rows[LCD_ROWS]);
esp_err_t lcd_printf_at(uint8_t row, uint8_t col, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
esp_err_t lcd_printf_line(uint8_t row, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
/* Write binary character codes, including custom glyph 0. */
esp_err_t lcd_write_bytes_at(uint8_t row, uint8_t col, const uint8_t *data, size_t len);

/* Control */
esp_err_t clear_lcd(void);
esp_err_t lcd_home(void);
esp_err_t lcd_backlight(bool enable);
esp_err_t lcd_display_on(bool enable);
esp_err_t lcd_cursor_on(bool enable);
esp_err_t lcd_blink_on(bool enable);
esp_err_t lcd_display_control(bool display, bool cursor, bool blink);
esp_err_t lcd_create_char(uint8_t slot, const uint8_t pattern[8]);
esp_err_t lcd_shift_display(bool right, uint8_t steps); /* Temporary hardware shift */
esp_err_t lcd_shift_cursor(bool right);
typedef enum { LCD_ALIGN_LEFT, LCD_ALIGN_CENTER, LCD_ALIGN_RIGHT } lcd_align_t;
esp_err_t lcd_write_aligned(uint8_t row, const char *str, lcd_align_t align);
/* One software marquee frame; caller advances offset periodically. */
esp_err_t lcd_scroll_step(uint8_t row, const char *text, size_t offset, uint8_t gap);

/* Compatibility: supported managed HD44780 commands (see README).
 * Raw mode for unusual entry modes, CGRAM/DDRAM addressing, etc.
 * Raw writes are NOT cached; next managed operation reinitializes and restores
 * the managed screen. Use raw mode only with exclusive application ownership. */
esp_err_t lcd_send_cmd(uint8_t cmd);
esp_err_t lcd_raw_cmd(uint8_t cmd);
esp_err_t lcd_raw_data(const uint8_t *data, size_t len);
esp_err_t lcd_raw_end(void);

#ifdef __cplusplus
}
#endif
#endif
