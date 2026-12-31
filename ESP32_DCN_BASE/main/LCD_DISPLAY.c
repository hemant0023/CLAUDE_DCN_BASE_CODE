#include "LCD_DISPLAY.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_log.h"

/* Standard PCF8574 backpack: P0=RS, P1=RW, P2=E, P3=BL, P4..7=D4..7.
 * RW is always low. Use only on a standard 100 kHz PCF8574 bus. */
#define LCD_RS 0x01U
#define LCD_EN 0x04U
#define LCD_BL 0x08U
#define LCD_DISPLAY_BIT 0x04U
#define LCD_CURSOR_BIT  0x02U
#define LCD_BLINK_BIT   0x01U
#define LCD_BUFFER_BYTES ((LCD_COLS + 1U) * 6U)
static const uint8_t row_addr[LCD_ROWS] = {0x00, 0x40, 0x14, 0x54};
static const char *TAG = "LCD_20X4";

typedef struct {
    lcd_config_t cfg;
    SemaphoreHandle_t lock;
    bool online, raw, shifted, backlight;
    uint8_t control, row, col;
    uint8_t desired[LCD_ROWS][LCD_COLS];
    uint8_t shown[LCD_ROWS][LCD_COLS];
    uint8_t glyphs[8][8], glyph_mask;
    uint32_t errors, init_count;
    esp_err_t last_error;
    int64_t retry_at;
} lcd_state_t;
static lcd_state_t lcd;

static TickType_t ticks(uint32_t ms)
{
    /* Round up, and never pass portMAX_DELAY to a mutex or I2C. */
    uint64_t t = ((uint64_t)ms * configTICK_RATE_HZ + 999U) / 1000U;
    if (t == 0) t = 1;
    if (t >= (uint64_t)portMAX_DELAY) t = (uint64_t)portMAX_DELAY - 1U;
    return (TickType_t)t;
}
static void wait_ms(uint32_t ms)
{
    /* A tick delay can end at the next tick boundary: add one tick. */
    TickType_t t = ticks(ms);
    vTaskDelay(t < portMAX_DELAY - 1U ? t + 1U : t);
}
static esp_err_t lock_lcd(void)
{
    if (!lcd.lock) return ESP_ERR_INVALID_STATE;
    return xSemaphoreTake(lcd.lock, ticks(lcd.cfg.lock_timeout_ms)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT;
}
static esp_err_t unlock_lcd(esp_err_t err)
{
    xSemaphoreGive(lcd.lock);
    return err;
}

#define TAKE_LCD() do { esp_err_t lock_err = lock_lcd(); if (lock_err != ESP_OK) return lock_err; } while (0)
#define CHECK_IO(expr) do { esp_err_t io_err = (expr); if (io_err != ESP_OK) return io_err; } while (0)

static esp_err_t fault(esp_err_t e)
{
    lcd.online = false;
    lcd.raw = false;
    if (lcd.errors != UINT32_MAX) ++lcd.errors;
    lcd.last_error = e;
    lcd.retry_at = esp_timer_get_time() + (int64_t)lcd.cfg.retry_ms * 1000;
    ESP_LOGW(TAG, "LCD I2C error: %s; retry delayed", esp_err_to_name(e));
    return e;
}
static uint8_t bl(void)
{
    return lcd.backlight == lcd.cfg.backlight_active_high ? LCD_BL : 0;
}
static esp_err_t tx(const uint8_t *data, size_t n)
{
    if (lcd.cfg.bus_mutex && xSemaphoreTake(lcd.cfg.bus_mutex, ticks(lcd.cfg.lock_timeout_ms)) != pdTRUE)
        return fault(ESP_ERR_TIMEOUT);

    esp_err_t e = i2c_master_write_to_device(lcd.cfg.port, lcd.cfg.address,data, n, ticks(lcd.cfg.io_timeout_ms));

    if (lcd.cfg.bus_mutex) xSemaphoreGive(lcd.cfg.bus_mutex);
    return e == ESP_OK ? ESP_OK : fault(e);
}

/* Set data & RS while E=0, then pulse E. Never change data on falling E. */
static void encode_nibble(uint8_t *p, uint8_t high, bool rs)
{
    uint8_t v = (high & 0xF0U) | bl() | (rs ? LCD_RS : 0U);
    p[0] = v;
    p[1] = v | LCD_EN;
    p[2] = v;
}
static void encode_byte(uint8_t *p, uint8_t byte, bool rs)
{
    encode_nibble(p, byte, rs);
    encode_nibble(p + 3, (uint8_t)(byte << 4), rs);
}
static esp_err_t nibble(uint8_t high)
{
    uint8_t b[3];
    encode_nibble(b, high, false);
    return tx(b, sizeof b);
}
static esp_err_t command(uint8_t c)
{
    uint8_t b[6];
    encode_byte(b, c, false);
    CHECK_IO(tx(b, sizeof b));
    if (c == 0x01 || c == 0x02 || c == 0x03) esp_rom_delay_us(2500);
    else esp_rom_delay_us(50);
    return ESP_OK;
}
/* Combine DDRAM/CGRAM address and data bytes into one I2C transaction.
 * At 100 kHz, low-to-next-rise spacing exceeds normal LCD instruction time. */
static esp_err_t address_data(uint8_t address_cmd, const uint8_t *data, size_t len)
{
    uint8_t b[LCD_BUFFER_BYTES];
    if (len > LCD_COLS) return ESP_ERR_INVALID_SIZE;
    encode_byte(b, address_cmd, false);
    for (size_t i = 0; i < len; ++i) encode_byte(b + 6U * (i + 1U), data[i], true);
    CHECK_IO(tx(b, (len + 1U) * 6U));
    esp_rom_delay_us(50);
    return ESP_OK;
}
static esp_err_t cursor_hw(void)
{
    uint8_t col = lcd.col < LCD_COLS ? lcd.col : LCD_COLS - 1;
    return command((uint8_t)(0x80U | (row_addr[lcd.row] + col)));
}
static esp_err_t home_hw(void)
{
    CHECK_IO(command(0x02));
    lcd.shifted = false;
    return ESP_OK;
}
/* One burst per changed row (first changed column through last changed column).
 * No shadow update until the entire I2C transaction succeeds. */
static esp_err_t update(void)
{
    bool changed = false;
    for (uint8_t r = 0; r < LCD_ROWS; ++r) {
        size_t first = 0, last = LCD_COLS;
        while (first < LCD_COLS && lcd.desired[r][first] == lcd.shown[r][first]) ++first;
        if (first == LCD_COLS) continue;
        if (lcd.shifted) CHECK_IO(home_hw());
        while (last > first && lcd.desired[r][last-1] == lcd.shown[r][last-1]) --last;
        CHECK_IO(address_data((uint8_t)(0x80U | (row_addr[r] + first)),
                             &lcd.desired[r][first], last - first));
        memcpy(&lcd.shown[r][first], &lcd.desired[r][first], last - first);
        changed = true;
    }
    /* Don't spend bus time repositioning an invisible cursor. */
    if (changed && (lcd.control & (LCD_CURSOR_BIT | LCD_BLINK_BIT))) CHECK_IO(cursor_hw());
    return ESP_OK;
}
static esp_err_t resync(void)
{
    lcd.online = false;
    lcd.raw = false;
    lcd.shifted = false;
    wait_ms(50); /* Also accommodates slow LCD power-on/reset. */

    uint8_t idle = bl();
    CHECK_IO(tx(&idle, 1)); /* Lower E and RW even if a prior transfer broke mid-pulse. */
    esp_rom_delay_us(2500);
    CHECK_IO(nibble(0x30)); wait_ms(5);
    CHECK_IO(nibble(0x30)); esp_rom_delay_us(200);
    CHECK_IO(nibble(0x30)); esp_rom_delay_us(200);
    CHECK_IO(nibble(0x20)); esp_rom_delay_us(200);
    CHECK_IO(command(0x28)); /* 4-bit, 2 internal lines, 5x8; correct for 20x4. */
    CHECK_IO(command(0x08)); /* Hide screen while restoring. */
    CHECK_IO(command(0x01));
    CHECK_IO(command(0x06)); /* Increment DDRAM address, no automatic display shift. */
    memset(lcd.shown, ' ', sizeof lcd.shown);
    for (uint8_t n = 0; n < 8; ++n) {
        if (lcd.glyph_mask & (1U << n))
            CHECK_IO(address_data((uint8_t)(0x40U | (n << 3)), lcd.glyphs[n], 8));
    }
    CHECK_IO(update());
    CHECK_IO(cursor_hw()); /* Always leave DDRAM selected, not CGRAM. */
    CHECK_IO(command((uint8_t)(0x08U | lcd.control)));
    lcd.online = true;
    lcd.last_error = ESP_OK;
    lcd.retry_at = 0;
    if (lcd.init_count != UINT32_MAX) ++lcd.init_count;
    return ESP_OK;
}
static esp_err_t ready(void)
{
    if (lcd.online && !lcd.raw) return ESP_OK;
    if (!lcd.online && esp_timer_get_time() < lcd.retry_at) return lcd.last_error;
    return resync();
}
static esp_err_t flush(void)
{
    CHECK_IO(ready());
    return update();
}

esp_err_t lcd_i2c_master_init(i2c_port_t port, int sda, int scl)
{
    i2c_config_t c = {
        .mode = I2C_MODE_MASTER, 
        .sda_io_num = sda, 
        .scl_io_num = scl,
        .sda_pullup_en = GPIO_PULLUP_DISABLE, 
        .scl_pullup_en = GPIO_PULLUP_DISABLE,
        .master.clk_speed = 100000
    };
    /* Caller must ensure no installed driver or competing bus initialization. */
    CHECK_IO(i2c_param_config(port, &c));
    return i2c_driver_install(port, c.mode, 0, 0, 0);
}
esp_err_t lcd_begin(const lcd_config_t *c)
{
    if (!c || c->port < 0 || c->port >= I2C_NUM_MAX || c->address < 0x08 || c->address > 0x77 || c->io_timeout_ms < 25 || !c->lock_timeout_ms || !c->retry_ms)
        return ESP_ERR_INVALID_ARG;
    if (lcd.lock) return ESP_ERR_INVALID_STATE;
    lcd.cfg = *c;
    lcd.lock = xSemaphoreCreateMutex();
    if (!lcd.lock) return ESP_ERR_NO_MEM;
    lcd.backlight = true;
    lcd.control = LCD_DISPLAY_BIT;
    memset(lcd.desired, ' ', sizeof lcd.desired);
    return lcd_init();
}
esp_err_t LCD_INITILIZED(void){
    lcd_config_t c = LCD_DEFAULT_CONFIG();
    if (lcd.lock) return lcd_init();
    CHECK_IO(lcd_i2c_master_init(c.port, 21, 22));
    return lcd_begin(&c);
}
esp_err_t lcd_init(void)
{
    TAKE_LCD();
    return unlock_lcd(resync());
}
esp_err_t lcd_service(void)
{
    TAKE_LCD();
    /* Service does not interrupt an intentional raw session. */
    esp_err_t e = lcd.online ? ESP_OK : ready();
    return unlock_lcd(e);
}
esp_err_t lcd_probe(void)
{
    TAKE_LCD();
    if (lcd.raw) return unlock_lcd(ESP_ERR_INVALID_STATE);
    esp_err_t e = ready();
    uint8_t idle = bl();
    if (e == ESP_OK) e = tx(&idle,1);
    return unlock_lcd(e);
}
esp_err_t lcd_get_status(lcd_status_t *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    *s = (lcd_status_t){lcd.online, lcd.raw, lcd.last_error, lcd.errors, lcd.init_count};
    return unlock_lcd(ESP_OK);
}


void lcd_print_status(void){
lcd_status_t status;
if (lcd_get_status(&status) == ESP_OK) {
    ESP_LOGI("LCD", "ONLINE: %d", status.online);
    ESP_LOGI("LCD", "ERROR COUNT: %lu",(unsigned long)status.error_count);
    ESP_LOGI("LCD", "INIT COUNT: %lu",(unsigned long)status.init_count);
    ESP_LOGI("LCD", "LAST ERROR: %s",esp_err_to_name(status.last_error));
}
}

static bool valid_pos(uint8_t r, uint8_t c) { return r < LCD_ROWS && c < LCD_COLS; }
static size_t text_len(const char *s, size_t max)
{
    size_t n = 0;
    while (n < max && s[n]) ++n;
    return n;
}
/* Text functions accept printable ASCII only. Use byte API for glyph codes. */
static uint8_t printable(uint8_t c)
{
    if (c == '\n' || c == '\r' || c == '\t') return ' ';
    return c >= 0x20 && c <= 0x7E ? c : '?';
}
static void copy_text(uint8_t *out, const char *s, size_t n)
{
    for (size_t i=0; i<n; ++i) out[i] = printable((uint8_t)s[i]);
}
static void write_at_locked(uint8_t r, uint8_t c, const uint8_t *s, size_t n)
{
    size_t room = LCD_COLS - c;
    if (n > room) n = room;
    if (n) memcpy(&lcd.desired[r][c], s, n);
    lcd.row = r;
    lcd.col = (uint8_t)(c + n); /* 20 = end of row, no wrap. */
}
static esp_err_t write_current(const uint8_t *s, size_t n)
{
    if (lcd.col < LCD_COLS) write_at_locked(lcd.row, lcd.col, s, n);
    CHECK_IO(flush());
    if (lcd.control & (LCD_CURSOR_BIT | LCD_BLINK_BIT)) return cursor_hw();
    return ESP_OK;
}
esp_err_t lcd_set_cursor(uint8_t r, uint8_t c)
{
    if (!valid_pos(r,c)) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    lcd.row = r; lcd.col = c;
    esp_err_t e = ready();
    if (e == ESP_OK) e = cursor_hw();
    return unlock_lcd(e);
}
esp_err_t lcd_write(const char *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    uint8_t b[LCD_COLS];
    size_t n = text_len(s, LCD_COLS);
    copy_text(b,s,n);
    TAKE_LCD();
    return unlock_lcd(write_current(b,n));
}
esp_err_t lcd_send_data(uint8_t data)
{
    TAKE_LCD();
    return unlock_lcd(write_current(&data, 1));
}
esp_err_t lcd_write_bytes_at(uint8_t r, uint8_t c, const uint8_t *s, size_t n)
{
    if (!valid_pos(r,c) || (!s && n)) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    write_at_locked(r,c,s,n);
    esp_err_t e = flush();
    if (e == ESP_OK && (lcd.control & (LCD_CURSOR_BIT | LCD_BLINK_BIT))) e = cursor_hw();
    return unlock_lcd(e);
}
esp_err_t lcd_write_at(uint8_t r, uint8_t c, const char *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    uint8_t b[LCD_COLS];
    size_t n = text_len(s,LCD_COLS);
    copy_text(b,s,n);
    return lcd_write_bytes_at(r,c,b,n);
}
static void fill_line(uint8_t row[LCD_COLS], const char *s)
{
    memset(row, ' ', LCD_COLS);
    copy_text(row, s, text_len(s, LCD_COLS));
}
esp_err_t lcd_write_line(uint8_t r, const char *s)
{
    if (r >= LCD_ROWS || !s) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    fill_line(lcd.desired[r], s);
    return unlock_lcd(flush());
}
esp_err_t lcd_write_frame(const char *const rows[LCD_ROWS])
{
    if (!rows) return ESP_ERR_INVALID_ARG;
    for (size_t r = 0; r < LCD_ROWS; ++r) if (!rows[r]) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    for (size_t r = 0; r < LCD_ROWS; ++r) fill_line(lcd.desired[r], rows[r]);
    return unlock_lcd(flush());
}
esp_err_t lcd_printf_at(uint8_t r, uint8_t c, const char *fmt, ...)
{
    if (!fmt) return ESP_ERR_INVALID_ARG;
    char b[LCD_COLS + 1];
    va_list ap; va_start(ap,fmt);
    int n = vsnprintf(b,sizeof b,fmt,ap); va_end(ap);
    return n < 0 ? ESP_ERR_INVALID_ARG : lcd_write_at(r,c,b);
}
esp_err_t lcd_printf_line(uint8_t r, const char *fmt, ...)
{
    if (!fmt) return ESP_ERR_INVALID_ARG;
    char b[LCD_COLS + 1];
    va_list ap; va_start(ap,fmt);
    int n = vsnprintf(b,sizeof b,fmt,ap); va_end(ap);
    return n < 0 ? ESP_ERR_INVALID_ARG : lcd_write_line(r,b);
}
esp_err_t clear_lcd(void)
{
    TAKE_LCD();
    memset(lcd.desired, ' ', sizeof lcd.desired);
    lcd.row = lcd.col = 0;
    esp_err_t e = ready();
    if (e == ESP_OK) e = command(0x01);
    if (e == ESP_OK) {
        memset(lcd.shown, ' ', sizeof lcd.shown);
        lcd.shifted = false;
    }
    return unlock_lcd(e);
}
esp_err_t lcd_home(void)
{
    TAKE_LCD();
    lcd.row = lcd.col = 0;
    esp_err_t e = ready();
    if (e == ESP_OK) e = home_hw();
    return unlock_lcd(e);
}
esp_err_t lcd_backlight(bool enable){

    TAKE_LCD();
    lcd.backlight = enable;
    esp_err_t e = ready();
    uint8_t idle = bl();
    if (e == ESP_OK) e = tx(&idle, 1); /* E stays low: no LCD instruction. */
    return unlock_lcd(e);
}


static esp_err_t control_locked(uint8_t c){
    lcd.control = c;
    CHECK_IO(ready());
    if (c & (LCD_CURSOR_BIT | LCD_BLINK_BIT)) CHECK_IO(cursor_hw());
    return command((uint8_t)(0x08U | c));
}
esp_err_t lcd_display_control(bool display, bool cursor, bool blink)
{
    TAKE_LCD();
    return unlock_lcd(control_locked((display ? LCD_DISPLAY_BIT : 0) |
                                     (cursor ? LCD_CURSOR_BIT : 0) |
                                     (blink ? LCD_BLINK_BIT : 0)));
}
static esp_err_t control_bit(uint8_t mask, bool enable)
{
    TAKE_LCD();
    uint8_t c = enable ? lcd.control | mask : lcd.control & (uint8_t)~mask;
    return unlock_lcd(control_locked(c));
}
esp_err_t lcd_display_on(bool enable) { return control_bit(LCD_DISPLAY_BIT,enable); }
esp_err_t lcd_cursor_on(bool enable) { return control_bit(LCD_CURSOR_BIT,enable); }
esp_err_t lcd_blink_on(bool enable) { return control_bit(LCD_BLINK_BIT,enable); }

esp_err_t lcd_create_char(uint8_t slot, const uint8_t pattern[8])
{
    if (slot >= 8 || !pattern) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    for (size_t i = 0; i < 8; ++i) lcd.glyphs[slot][i] = pattern[i] & 0x1FU;
    lcd.glyph_mask |= (uint8_t)(1U << slot);
    esp_err_t e = ready();
    if (e == ESP_OK) e = address_data((uint8_t)(0x40U | (slot << 3)), lcd.glyphs[slot],8);
    if (e == ESP_OK) e = cursor_hw();
    return unlock_lcd(e);
}
esp_err_t lcd_shift_display(bool right, uint8_t steps)
{
    TAKE_LCD();
    esp_err_t e = ready();
    /* HD44780's two internal lines each hold 40 DDRAM positions.
       Send only bounded chunks, each containing normal-duration commands. */
    steps %= 40;
    while (e == ESP_OK && steps) {
        uint8_t b[LCD_COLS * 6];
        size_t n = steps > LCD_COLS ? LCD_COLS : steps;
        for (size_t i = 0; i < n; ++i) encode_byte(b+6*i, right ? 0x1C : 0x18, false);
        e = tx(b,n*6);
        if (e == ESP_OK) {
            esp_rom_delay_us(50);
            lcd.shifted = true;
        }
        steps -= (uint8_t)n;
    }
    return unlock_lcd(e);
}
esp_err_t lcd_shift_cursor(bool right)
{
    TAKE_LCD();
    if (lcd.col >= LCD_COLS) lcd.col = LCD_COLS-1;
    if (right) { if (lcd.col < LCD_COLS-1) ++lcd.col; }
    else { if (lcd.col > 0) --lcd.col; }
    esp_err_t e = ready();
    if (e == ESP_OK) e = cursor_hw();
    return unlock_lcd(e);
}
esp_err_t lcd_write_aligned(uint8_t r, const char *s, lcd_align_t align)
{
    if (r >= LCD_ROWS || !s || align < LCD_ALIGN_LEFT || align > LCD_ALIGN_RIGHT)
        return ESP_ERR_INVALID_ARG;
    size_t n = text_len(s,LCD_COLS);
    size_t start = align == LCD_ALIGN_CENTER ? (LCD_COLS-n)/2 :
                   align == LCD_ALIGN_RIGHT ? LCD_COLS-n : 0;
    TAKE_LCD();
    memset(lcd.desired[r], ' ', LCD_COLS);
    copy_text(lcd.desired[r]+start, s, n);
    return unlock_lcd(flush());
}
esp_err_t lcd_scroll_step(uint8_t r, const char *s, size_t offset, uint8_t gap)
{
    if (r >= LCD_ROWS || !s) return ESP_ERR_INVALID_ARG;
    size_t n = strlen(s); /* Caller supplies a valid terminated string. */
    if (n == 0) return lcd_write_line(r,"");
    if (n <= LCD_COLS) return lcd_write_line(r,s);
    if (n > SIZE_MAX - gap) return ESP_ERR_INVALID_SIZE;
    size_t period = n + gap, pos = offset % period;
    TAKE_LCD();
    for (size_t i = 0; i < LCD_COLS; ++i) {
        lcd.desired[r][i] = pos < n ? printable((uint8_t)s[pos]) : ' ';
        if (++pos == period) pos = 0;
    }
    return unlock_lcd(flush());
}

/* Managed commands keep the framebuffer and controller mode coherent.
 * For other opcodes explicitly use raw mode. */
esp_err_t lcd_send_cmd(uint8_t c)
{
    if (c == 0x01) return clear_lcd();
    if (c == 0x02 || c == 0x03) return lcd_home();
    if ((c & 0xF8U) == 0x08U) return lcd_display_control(c&4U,c&2U,c&1U);
    if ((c & 0xF0U) == 0x10U)
        return (c & 8U) ? lcd_shift_display((c&4U)!=0,1) : lcd_shift_cursor((c&4U)!=0);
    if (c & 0x80U) {
        uint8_t a = c & 0x7FU;
        for (uint8_t r = 0; r < LCD_ROWS; ++r)
            if (a >= row_addr[r] && a < row_addr[r]+LCD_COLS)
                return lcd_set_cursor(r,(uint8_t)(a-row_addr[r]));
        return ESP_ERR_INVALID_ARG;
    }
    if (c == 0x28) return lcd_init();
    if (c == 0x06) { TAKE_LCD(); esp_err_t e = ready(); if (e == ESP_OK) e = command(c); return unlock_lcd(e); }
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t lcd_raw_cmd(uint8_t c)
{
    /* No arbitrary function-set: always keep standard 4-bit, 2-line, 5x8 mode. */
    if ((c & 0xE0U) == 0x20U && c != 0x28) return ESP_ERR_NOT_SUPPORTED;
    TAKE_LCD();
    esp_err_t e = lcd.online ? ESP_OK : ready();
    if (e == ESP_OK) { lcd.raw = true; e = command(c); }
    return unlock_lcd(e);
}
esp_err_t lcd_raw_data(const uint8_t *data, size_t len)
{
    if ((!data && len) || len > LCD_COLS) return ESP_ERR_INVALID_ARG;
    TAKE_LCD();
    if (!lcd.raw || !lcd.online) return unlock_lcd(ESP_ERR_INVALID_STATE);
    uint8_t b[LCD_COLS*6];
    for (size_t i=0; i<len; ++i) encode_byte(b+6*i,data[i],true);
    esp_err_t e = len ? tx(b,len*6) : ESP_OK;
    if (e == ESP_OK && len) esp_rom_delay_us(50);
    return unlock_lcd(e);
}
esp_err_t lcd_raw_end(void){

    TAKE_LCD();
    return unlock_lcd(ready()); /* Restores managed state if raw or offline. */
}
// 6. All available LCD functions
// Text and data writing
// Function	Purpose
// lcd_set_cursor(row, col)	Position cursor
// lcd_write(str)	Write text
// lcd_send_data(data)	Write a character
// lcd_write_at(row, col, str)	Write at a specified position
// lcd_write_line(row, str)	Write and pad a complete row
// lcd_write_frame(rows)	Update complete 20×4 display
// lcd_printf_at(row, col, fmt, ...)	Formatted text
// lcd_printf_line(row, fmt, ...)	Formatted complete row
// lcd_write_bytes_at(...)	Binary and custom character writing
// lcd_write_aligned(...)	Text alignment

// Display configuration
// Function	Purpose
// clear_lcd()	Clear complete display
// lcd_home()	Return cursor and display to home
// lcd_backlight(true)	Backlight ON
// lcd_backlight(false)	Backlight OFF
// lcd_display_on(true)	Display ON
// lcd_cursor_on(true)	Enable cursor
// lcd_blink_on(true)	Enable blinking
// lcd_display_control(...)	Set all three display settings
// lcd_create_char(...)	Create custom character
// lcd_shift_display(...)	Shift complete display
// lcd_shift_cursor(...)	Move cursor
// lcd_scroll_step(...)	Scroll individual row


// Error handling and configuration
// Function	Purpose
// lcd_begin()	Configure and initialize LCD
// lcd_init()	Force reinitialization
// lcd_service()	Recover LCD if offline
// lcd_probe()	Check PCF8574 communication
// lcd_get_status()	Get diagnostic information
// lcd_send_cmd()	Send supported managed LCD commands
// lcd_raw_cmd()	Send raw HD44780 command
// lcd_raw_data()	Write raw character data
// lcd_raw_end()	Restore normal managed operation
// All functions return esp_err_t, allowing proper error handling.