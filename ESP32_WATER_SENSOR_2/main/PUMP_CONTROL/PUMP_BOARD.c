#include "PUMP_PRIVATE.h"
#include "SD_CARD.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "I2C_CONFIGURATION.h"
#include "LCD_DISPLAY.h"
#include "PUMP_BOARD.h"
#include "PUMP_CONTROL.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static bool gate_ready;
static bool heartbeat;
static bool inhibited;
static portMUX_TYPE gate_lock = portMUX_INITIALIZER_UNLOCKED;
static const char *TAG_BOARD = "PUMP_BOARD";
/* GPIOs remain deliberately unassigned. Gate must be normally deenergized;
 * external pull-down and external watchdog in series with independent
 * E-stop, overload, phase monitor and independent dry-run permissive. */
static bool gate_off_locked(void) {
	if (!gate_ready)
		return true;
	esp_err_t gate = gpio_set_level(PUMP_BOARD_GATE_GPIO, 0);
	esp_err_t hb = gpio_set_level(PUMP_BOARD_HEARTBEAT_GPIO, 0);
	heartbeat = false;
	if (gate != ESP_OK || hb != ESP_OK) {
		inhibited = true;
		return false;
	}
	return true;
}
void PUMP_BOARD_GateOff(void) {
	portENTER_CRITICAL(&gate_lock);
	bool ok = gate_off_locked();
	portEXIT_CRITICAL(&gate_lock);
	if (!ok)
		PUMP_FAIL("Gate OFF GPIO write failed; inhibited");
}
void PUMP_BOARD_Inhibit(void) {
	portENTER_CRITICAL(&gate_lock);
	inhibited = true;
	bool ok = gate_off_locked();
	portEXIT_CRITICAL(&gate_lock);
	if (!ok)
		PUMP_FAIL("Inhibit: gate OFF GPIO write failed");
}
static bool safety_ok(void) {
	portENTER_CRITICAL(&gate_lock);
	bool safe =
		gate_ready && !inhibited && gpio_get_level(PUMP_BOARD_SAFETY_GPIO) == 1;
	portEXIT_CRITICAL(&gate_lock);
	return safe;
}
static bool gate_kick(void) {
	portENTER_CRITICAL(&gate_lock);
	bool ok =
		gate_ready && !inhibited && gpio_get_level(PUMP_BOARD_SAFETY_GPIO) == 1;
	if (ok) {
		heartbeat = !heartbeat;
		ok = gpio_set_level(PUMP_BOARD_HEARTBEAT_GPIO, heartbeat) == ESP_OK &&
			 gpio_set_level(PUMP_BOARD_GATE_GPIO, 1) == ESP_OK;
	}
	if (!ok)
		gate_off_locked();
	portEXIT_CRITICAL(&gate_lock);
	if (!ok)
		PUMP_FAIL("Gate kick failed: safety input or GPIO write");
	return ok;
}
static bool unused_gpio(int n) {

	/* Conservative candidate list. Verify actual PCB, module and peripheral
	 * assignments; uncomment/add only confirmed free GPIOs. */
#if defined(CONFIG_IDF_TARGET_ESP32)
	const int allowed[] = {
		18, 19, 34,
		35, 36, 39}; // add only verified spare pins (e.g. freed GPIO25)
#else
	const int allowed[] = {4, 5, 6, 7, 14, 15, 21}; // S3 candidates; verify PCB
#endif
	if (n < 0 || n >= GPIO_NUM_MAX || !GPIO_IS_VALID_GPIO(n))
		return false;
	for (unsigned i = 0; i < sizeof(allowed) / sizeof(allowed[0]); i++)
		if (n == allowed[i])
			return true;
	return false;

}
/* The IDF GPIO validity macros contain bit shifts. Keep the optional -1
 * board constants out of the shift expressions and reject them first. */
static bool usable_output_gpio(int pin) {
	return unused_gpio(pin) && GPIO_IS_VALID_OUTPUT_GPIO(pin);
}

static uint64_t gpio_pin_mask(int pin) {
	if (pin < 0 || pin >= GPIO_NUM_MAX || pin >= 64)
		return UINT64_C(0);
	return UINT64_C(1) << (unsigned)pin;
}

esp_err_t PUMP_BOARD_InitSafe(void) {
	const int g = PUMP_BOARD_GATE_GPIO, h = PUMP_BOARD_HEARTBEAT_GPIO, s = PUMP_BOARD_SAFETY_GPIO;
	
    if (!usable_output_gpio(g) || !usable_output_gpio(h) || !unused_gpio(s) ||
		g == h || g == s || h == s){
		ESP_LOGW(TAG_BOARD,"Safety GPIOs unassigned/conflicting; motors inhibited");
		PUMP_RETURN_ERROR(ESP_ERR_INVALID_STATE,"Safety GPIOs unassigned/conflicting");
	}
    
	if (gpio_set_level(g, 0) != ESP_OK || gpio_set_level(h, 0) != ESP_OK)
		PUMP_RETURN_ERROR(ESP_FAIL, "Safety GPIO initialization failed");
	gpio_config_t out = {.pin_bit_mask = gpio_pin_mask(g) | gpio_pin_mask(h),
						 .mode = GPIO_MODE_OUTPUT,
						 .pull_down_en = GPIO_PULLDOWN_ENABLE,
						 .intr_type = GPIO_INTR_DISABLE};
	gpio_config_t in = {.pin_bit_mask = gpio_pin_mask(s),
						.mode = GPIO_MODE_INPUT,
						.pull_down_en = GPIO_PULLDOWN_DISABLE,
						.intr_type = GPIO_INTR_DISABLE};
	if (gpio_config(&out) != ESP_OK || gpio_config(&in) != ESP_OK)
		PUMP_RETURN_ERROR(ESP_FAIL, "Safety GPIO initialization failed");
	gate_ready = true;
	PUMP_BOARD_GateOff();
	if (inhibited)
		PUMP_RETURN_ERROR(ESP_FAIL, "Initial gate OFF failed");
	return ESP_OK;
}
static void display(const char lines[4][21]) {
	const char *rows[4] = {lines[0], lines[1], lines[2], lines[3]};
	if (lcd_write_frame(rows) != ESP_OK)
		PUMP_FAIL("LCD frame write failed");
}
esp_err_t PUMP_BOARD_Start(void) {
	lcd_config_t cfg = LCD_DEFAULT_CONFIG();
	cfg.port = I2C_PORT;
	cfg.address = PUMP_BOARD_LCD_ADDRESS;
	cfg.bus_mutex = I2C_BusMutex();
	if (I2C_INIT_FLAG) {
		esp_err_t r = lcd_begin(&cfg);
		if (r != ESP_OK)
			PUMP_FAIL("LCD offline at startup");
	}
	esp_err_t r = PUMP_SYSTEM_Start(safety_ok, PUMP_BOARD_GateOff, gate_kick,
									I2C_INIT_FLAG ? display : NULL);
	if (r != ESP_OK) {
		PUMP_BOARD_GateOff();
		PUMP_FAIL("Pump startup failed");
		PUMP_BOARD_DrainErrors();
		return r;
	}
	const int t = PUMP_BOARD_JSN_TRIG_GPIO, e = PUMP_BOARD_JSN_ECHO_GPIO;
	if (usable_output_gpio(t) && unused_gpio(e) && t != e &&
		t != PUMP_BOARD_GATE_GPIO && t != PUMP_BOARD_HEARTBEAT_GPIO &&
		t != PUMP_BOARD_SAFETY_GPIO && e != PUMP_BOARD_GATE_GPIO &&
		e != PUMP_BOARD_HEARTBEAT_GPIO && e != PUMP_BOARD_SAFETY_GPIO) {
		r = JSN_SR04T_Start(t, e, PUMP_BOARD_SENSOR_HEIGHT_FT);
		if (r != ESP_OK)
			PUMP_ACTIVITY_LOG("ULTRASONIC_INIT_FAILED", "SYSTEM",
							  "Check probe configuration");
	} else {
		PUMP_ACTIVITY_LOG("ULTRASONIC_NOT_CONFIGURED", "SYSTEM",
						  "Assign verified TRIG/ECHO GPIOs");
		PUMP_FAIL("Ultrasonic GPIOs not configured");
	}
	return ESP_OK;
}

/* Activity, runtime, daily totals and SD persistence (moved from pasted file).
 */
static const char *PUMP_TAG = "PUMP_BOARD";
static QueueHandle_t PUMP_LOG_QUEUE;
uint32_t PUMP_LOG_ERRORS;
bool PUMP_LED[3], PUMP_LED_KNOWN[3];
static uint32_t PUMP_FLUSH_SEQ, PUMP_FLUSH_ACK;
bool PUMP_LogInit(void) {
	PUMP_LOG_QUEUE = xQueueCreate(24, sizeof(PUMP_EVENT_t));
	return PUMP_LOG_QUEUE != NULL ||
		   PUMP_FAIL("Activity queue allocation failed");
}
void PUMP_LogDeinit(void) {
	if (PUMP_LOG_QUEUE) {
		vQueueDelete(PUMP_LOG_QUEUE);
		PUMP_LOG_QUEUE = NULL;
	}
}
static void PUMP_LogError(void) {
	xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
	PUMP_LOG_ERRORS++;
	xSemaphoreGive(PUMP_LOCK);
	PUMP_FAIL("Activity queue or SD report write failed");
}

void PUMP_CsvText(char *dst, size_t cap, const char *src) {
	snprintf(dst, cap, "%s", src ? src : "");
	char *lead = dst;
	while (*lead == ' ' || *lead == '\t')
		lead++;
	if (*lead == '=' || *lead == '+' || *lead == '-' || *lead == '@')
		*lead = '_';
	for (char *s = dst; *s; s++) {
		if (*s == ',' || *s == '"' || (unsigned char)*s < 32)
			*s = '_';
	}
}

static bool PUMP_QueueEvent(PUMP_EVENT_t *e) {
	/* Snapshot meter values at event creation, never at delayed SD write. */
	xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
	e->meter = PUMP_ENERGY;
	xSemaphoreGive(PUMP_LOCK);
	if (xQueueSend(PUMP_LOG_QUEUE, e, 0) == pdTRUE)
		return true;
	PUMP_LogError();
	return false;
}

bool PUMP_Event(const PUMP_STATUS_t *p, const char *type, const char *user,
				const char *message, unsigned motor, time_t start,
				uint64_t duration) {

	PUMP_EVENT_t e = {.status = *p,
					  .timestamp = time(NULL),
					  .monotonic_ms = PUMP_Now(),
					  .start_time = start,
					  .duration_ms = duration,
					  .motor = motor};
	PUMP_CsvText(e.reason, sizeof(e.reason), type);
	PUMP_CsvText(e.user, sizeof(e.user), user);
	PUMP_CsvText(e.message, sizeof(e.message), message);
	ESP_LOGI(PUMP_TAG, "%s | %s | %s", e.reason, e.user, e.message);
	return PUMP_QueueEvent(&e);
}

/* External hook: call after successful login/config commit, on rejection,
 * authenticated remote access, logout, and before an intentional reset.
 * NEVER pass passwords, JWTs, API keys or full request bodies/query strings.
 * Return true means queued, NOT durable on SD. Use from task context only.
 */
bool PUMP_ACTIVITY_LOG(const char *type, const char *user,
					   const char *message) {

	if (!PUMP_STARTED || !type || !message)
		return PUMP_FAIL("Activity log unavailable or invalid argument");
	xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
	PUMP_STATUS_t p = PUMP_STATUS;
	xSemaphoreGive(PUMP_LOCK);
	return PUMP_Event(&p, type, user, message, 0, 0, 0);
}

/* Call from the existing network/system LED functions on completed writes. */
void PUMP_SYSTEM_LEDUpdate(uint8_t pin, bool on) {

	if (!PUMP_STARTED || pin < C12 || pin > C14)
		return;
	xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
	PUMP_LED[pin - C12] = on;
	PUMP_LED_KNOWN[pin - C12] = true;
	xSemaphoreGive(PUMP_LOCK);
}

/* Bounded FIFO checkpoint before a deliberate restart. The gate is
 * already inhibited by the caller. No blocking SD operation in pump task.
 * False on timeout, queue full, or observed write failure. */
bool PUMP_SYSTEM_FlushLogs(uint32_t timeout_ms) {
	if (!PUMP_STARTED)
		return PUMP_FAIL("Cannot flush logs before startup");
	xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
	uint32_t id = ++PUMP_FLUSH_SEQ, errors = PUMP_LOG_ERRORS;
	xSemaphoreGive(PUMP_LOCK);
	PUMP_EVENT_t event = {.flush_id = id};
	if (xQueueSend(PUMP_LOG_QUEUE, &event, 0) != pdTRUE) {
		PUMP_LogError();
		return false;
	}
	uint64_t until = PUMP_Now() + timeout_ms;
	do {
		xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
		bool ack = PUMP_FLUSH_ACK >= id, ok = PUMP_LOG_ERRORS == errors;
		xSemaphoreGive(PUMP_LOCK);
		if (ack)
			return ok || PUMP_FAIL("Activity log write failed before flush");
		vTaskDelay(pdMS_TO_TICKS(20) + 1);
	} while (PUMP_Now() < until);
	return PUMP_FAIL("Activity log flush timeout");
}

/* Call after each complete, validated poll of the configured group meter.
 * V = documented average voltage; A = documented meter average current;
 * pass NAN if unavailable. kW total
 * active power, kWh cumulative active energy, PF total. Never guess missing
 * fields; use NAN. valid=false marks failed polling immediately.
 */
static bool PUMP_MeterFresh(const PUMP_EVENT_t *e) {
	return e->meter.configured && e->meter.valid &&
		   e->monotonic_ms >= e->meter.sample_ms &&
		   e->monotonic_ms - e->meter.sample_ms <= PUMP_ENERGY_MAX_AGE_MS;
}

static void PUMP_NumberText(char *out, size_t len, bool valid, double value) {
	if (valid && isfinite(value))
		snprintf(out, len, "%.4f", value);
	else
		out[0] = 0;
}

static void PUMP_DateTime(time_t t, char out[32]) {
	struct tm tm_now;
	strcpy(out, "RTC_NOT_SET");
	if (t > 1700000000 && localtime_r(&t, &tm_now))
		strftime(out, 32, "%Y-%m-%d %H:%M:%S", &tm_now);
}

void PUMP_Day(time_t t, char out[9]) {
	struct tm tm_now;
	strcpy(out, "UNDATED");
	if (t > 1700000000 && localtime_r(&t, &tm_now))
		strftime(out, 9, "%Y%m%d", &tm_now);
}

static bool PUMP_Rotate(const char *path, const char *old) {
	struct stat st;
	if (stat(path, &st) != 0 || st.st_size < PUMP_LOG_LIMIT)
		return true;
	remove(old);
	return rename(path, old) == 0;
}

static bool PUMP_WriteEventCSV(const PUMP_EVENT_t *e, const char *path,
							   const char *old) {
	if (!PUMP_Rotate(path, old))
		return false;
	FILE *f = fopen(path, "a");
	if (!f)
		return false;
	bool ok = true;
	if (ftell(f) == 0)
		ok = fprintf(f,
					 "TIME,UPTIME_MS,EVENT,USER,MESSAGE,SOURCE,MODE,REMOTE,"
					 "S1,S2,S3,S4,SW1,SW2,SW3,M1,M2,M3,OUTPUT_KNOWN,LEVEL_FEET,"
					 "LEVEL_VALID,IO_ERROR,SENSOR_ERROR,MISMATCH,LOW,HIGH,"
					 "CRITICAL,INTERLOCK,"
					 "SELECTOR_ERROR,ALARM,ERROR_TEXT,MOTOR,START_TIME,"
					 "DURATION_MS,METER_ID,"
					 "METER_FRESH,METER_AGE_MS,V_AVG_V,I_REPORTED_A,TOTAL_KW,"
					 "TOTAL_KWH,PF\n") >= 0;

	char date[32], start[32] = "", ft[24], v[24], a[24], kw[24], kwh[32],
				   pf[24], age[24] = "";
	PUMP_DateTime(e->timestamp, date);
	if (e->motor && e->start_time)
		PUMP_DateTime(e->start_time, start);
	bool meter_ok = PUMP_MeterFresh(e);
	if (e->meter.configured && e->monotonic_ms >= e->meter.sample_ms)
		snprintf(age, sizeof(age), "%llu",
				 (unsigned long long)(e->monotonic_ms - e->meter.sample_ms));
	PUMP_NumberText(ft, sizeof(ft), e->status.LEVEL_VALID,
					e->status.LEVEL_FEET);
	PUMP_NumberText(v, sizeof(v), meter_ok, e->meter.voltage_v);
	PUMP_NumberText(a, sizeof(a), meter_ok, e->meter.current_a);
	PUMP_NumberText(kw, sizeof(kw), meter_ok, e->meter.power_kw);
	PUMP_NumberText(kwh, sizeof(kwh), meter_ok, e->meter.energy_kwh);
	PUMP_NumberText(pf, sizeof(pf), meter_ok, e->meter.pf);

	const PUMP_STATUS_t *p = &e->status;

	if (fprintf(f,
				"%s,%llu,%s,%s,%s,%s,%s,%d,"
				"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,"
				"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%u,%s,%llu,%s,%d,%s,%s,%s,%s,"
				"%s,%s\n",
				date, (unsigned long long)e->monotonic_ms, e->reason, e->user,
				e->message, PUMP_SourceText(p->SOURCE), PUMP_ModeText(p),
				p->REMOTE, p->SENSOR[0], p->SENSOR[1], p->SENSOR[2],
				p->SENSOR[3], p->SWITCH[0], p->SWITCH[1], p->SWITCH[2],
				p->MOTOR[0], p->MOTOR[1], p->MOTOR[2], p->OUTPUT_KNOWN, ft,
				p->LEVEL_VALID, p->IO_ERROR, p->SENSOR_ERROR, p->LEVEL_MISMATCH,
				p->LEVEL_TOO_LOW, p->LEVEL_TOO_HIGH, p->CRITICAL_LEVEL,
				p->INTERLOCK_ERROR, p->SELECTOR_ERROR, PUMP_Alarm(p),
				PUMP_ErrorText(p), e->motor, start,
				(unsigned long long)e->duration_ms,
				e->meter.configured ? e->meter.id : "", meter_ok, age, v, a, kw,
				kwh, pf) < 0)
		ok = false;
	if (fclose(f) != 0)
		ok = false;
	return ok;
}

/* Daily totals are append-only snapshots. Reload last complete snapshot
 * when rejoining a date after reboot; an incomplete final line is ignored.
 * No fabricated run time across reset/power loss. Keep each calendar file.
 */
bool PUMP_DailyPath(const char *day, char *path, size_t cap) {
	if (strcmp(day, "UNDATED") != 0) {
		if (strlen(day) != 8)
			return false;
		for (int i = 0; i < 8; i++)
			if (day[i] < '0' || day[i] > '9')
				return false;
	}
	return snprintf(path, cap, MOUNT_POINT "/PUMP_DAY_%s.csv", day) < (int)cap;
}

static bool PUMP_WriteDaily(const PUMP_EVENT_t *e) {
	char path[96], line[160], date[32];
	if (!PUMP_DailyPath(e->day, path, sizeof(path)))
		return false;
	FILE *f = fopen(path, "a+");
	if (!f)
		return false;
	// Re-read the last valid persisted totals, not a boot-relative total.
	// Read only bounded tail; a checkpoint row is <160 bytes.
	if (fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return false;
	}
	long size = ftell(f);
	if (size < 0) {
		fclose(f);
		return false;
	}
	long offset = size > 512 ? size - 512 : 0;
	if (fseek(f, offset, SEEK_SET) != 0) {
		fclose(f);
		return false;
	}
	if (offset)
		(void)fgets(line, sizeof(line), f);
	unsigned long long total[3] = {0}, a, b, c;
	char previous_time[32];
	bool trailing_partial = false;
	while (fgets(line, sizeof(line), f)) {
		trailing_partial = strchr(line, '\n') == NULL;
		if (!trailing_partial && sscanf(line, "%31[^,],%llu,%llu,%llu",
										previous_time, &a, &b, &c) == 4) {
			total[0] = a;
			total[1] = b;
			total[2] = c;
		}
	}
	if (ferror(f) || fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return false;
	}
	bool ok = true;
	if (size == 0)
		ok = fprintf(f, "TIME,M1_TOTAL_MS,M2_TOTAL_MS,M3_TOTAL_MS\n") >= 0;
	if (trailing_partial && fputc('\n', f) == EOF)
		ok = false;
	for (int i = 0; i < 3; i++)
		total[i] += e->day_delta[i];
	PUMP_DateTime(e->timestamp, date);
	if (fprintf(f, "%s,%llu,%llu,%llu\n", date, total[0], total[1], total[2]) <
		0)
		ok = false;
	if (fclose(f) != 0)
		ok = false;
	return ok;
}

static bool PUMP_WriteLog(const PUMP_EVENT_t *e) {
	if (!SD_CARD_INITALIZE_SUCCESS_FLAG)
		return false;
	if (e->daily_checkpoint)
		return PUMP_WriteDaily(e);
	bool ok = PUMP_WriteEventCSV(e, PUMP_LOG_FILE, PUMP_LOG_OLD);
	if (e->motor && (strcmp(e->reason, "MOTOR_START") == 0 ||
					 strcmp(e->reason, "MOTOR_STOP") == 0 ||
					 strcmp(e->reason, "MOTOR_RUN_UNCERTAIN") == 0))
		ok = PUMP_WriteEventCSV(e, PUMP_RUN_FILE, PUMP_RUN_OLD) && ok;
	return ok;
}
static bool PUMP_DailyFlush(PUMP_RUNTIME_t *r, const PUMP_STATUS_t *p,
							bool force) {
	if (!force && !(r->pending[0] || r->pending[1] || r->pending[2]))
		return true;
	PUMP_EVENT_t e = {.status = *p,
					  .timestamp = time(NULL),
					  .monotonic_ms = PUMP_Now(),
					  .daily_checkpoint = true};
	snprintf(e.day, sizeof(e.day), "%s", r->day);
	memcpy(e.day_delta, r->pending, sizeof(e.day_delta));
	if (!PUMP_QueueEvent(&e))
		return false;
	memset(r->pending, 0, sizeof(r->pending));
	r->last_checkpoint = e.monotonic_ms;
	return true;
}

/* Account for elapsed monotonic time while the previous relay command
 * was confirmed. Wall-clock is used ONLY to select day, not duration.
 * Daily checkpoints are separate from the event-only activity file.
 */
void PUMP_RuntimeTick(PUMP_RUNTIME_t *r, const PUMP_STATUS_t *p,
					  const char actor[3][16], bool first) {
	uint64_t now = PUMP_Now();
	time_t wall = time(NULL);
	char day[9];
	PUMP_Day(wall, day);
	if (first) {
		r->last_ms = now;
		r->last_wall = wall;
		r->last_checkpoint = now;
		snprintf(r->day, sizeof(r->day), "%s", day);
		(void)PUMP_DailyFlush(
			r, p, true); // Keep a daily record even with zero run time.
	} else {
		uint64_t elapsed = now - r->last_ms;
		// Clock jumps must not make hours of fictional motor operation.
		bool clock_jump = llabs((long long)(wall - r->last_wall) * 1000 -
								(long long)elapsed) > 3000;
		if (clock_jump) {
			if (!PUMP_DailyFlush(r, p, false)) {
				memset(r->pending, 0, sizeof(r->pending));
				PUMP_Event(p, "REPORT_GAP", "SYSTEM",
						   "Checkpoint lost during clock adjustment", 0, 0, 0);
			}
			snprintf(r->day, sizeof(r->day), "UNDATED");
			PUMP_Event(p, "CLOCK_CHANGE", "SYSTEM",
					   "Clock adjustment; interval attributed to UNDATED", 0, 0,
					   0);
		}
		for (int i = 0; i < 3; i++)
			if (r->active[i])
				r->pending[i] += elapsed;
		if (strcmp(r->day, day) != 0) {
			if (!PUMP_DailyFlush(r, p, false)) {
				// Do not misattribute prior-day pending time to a new day.
				memset(r->pending, 0, sizeof(r->pending));
				PUMP_Event(p, "REPORT_GAP", "SYSTEM",
						   "Daily checkpoint lost; totals incomplete", 0, 0, 0);
			}
			snprintf(r->day, sizeof(r->day), "%s", day);
			(void)PUMP_DailyFlush(r, p, true);
		}
		r->last_ms = now;
		r->last_wall = wall;
	}

	bool transition = false;
	for (int i = 0; i < 3; i++) {
		bool on = p->OUTPUT_KNOWN && p->MOTOR[i] && !p->INTERLOCK_ERROR &&
				  !p->IO_ERROR;
		if (on == r->active[i])
			continue;
		transition = true;
		char msg[96];
		if (on) {
			r->start_ms[i] = now;
			r->start_time[i] = wall;
			snprintf(msg, sizeof(msg), "Motor %d relay ON (command verified)",
					 i + 1);
			PUMP_Event(p, "MOTOR_START", actor[i], msg, i + 1, wall, 0);
		} else {
			bool uncertain = !p->OUTPUT_KNOWN;
			snprintf(msg, sizeof(msg), "Motor %d %s; command interval %llu ms",
					 i + 1, uncertain ? "output unknown" : "relay OFF",
					 (unsigned long long)(now - r->start_ms[i]));
			PUMP_Event(p, uncertain ? "MOTOR_RUN_UNCERTAIN" : "MOTOR_STOP",
					   actor[i], msg, i + 1, r->start_time[i],
					   now - r->start_ms[i]);
		}
		r->active[i] = on;
	}
	if (transition || now - r->last_checkpoint >= PUMP_DAILY_CHECKPOINT_MS)
		(void)PUMP_DailyFlush(r, p, false);
}

/* Log EACH changed switch/input, not just the first change in a loop. */
void PUMP_LogChanges(const PUMP_STATUS_t *p, const PUMP_STATUS_t *old) {
	char msg[96];
	if (p->OFF != old->OFF || p->MANUAL != old->MANUAL ||
		p->SELECTOR_ERROR != old->SELECTOR_ERROR ||
		p->PHYSICAL_MANUAL != old->PHYSICAL_MANUAL ||
		p->PHYSICAL_AUTO != old->PHYSICAL_AUTO) {
		snprintf(msg, sizeof(msg), "Selector %s -> %s", PUMP_ModeText(old),
				 PUMP_ModeText(p));
		PUMP_Event(p, "MODE_CHANGE", "LOCAL", msg, 0, 0, 0);
	}
	for (int i = 0; i < PUMP_CONFIG.SENSOR_COUNT; i++)
		if (p->SENSOR[i] != old->SENSOR[i]) {
			snprintf(msg, sizeof(msg), "Float S%d %s", i + 1,
					 p->SENSOR[i] ? "WET (logical 1)" : "DRY (logical 0)");
			PUMP_Event(p, "SENSOR_CHANGE", "LOCAL", msg, 0, 0, 0);
		}
	for (int i = 0; i < PUMP_CONFIG.MOTOR_COUNT; i++)
		if (p->SWITCH[i] != old->SWITCH[i]) {
			snprintf(msg, sizeof(msg), "Motor %d toggle %s", i + 1,
					 p->SWITCH[i] ? "ON" : "OFF");
			PUMP_Event(p, "SWITCH_CHANGE", "LOCAL", msg, i + 1, 0, 0);
		}
#define LOG_FLAG(field, label)                                                 \
	do {                                                                       \
		if (p->field != old->field) {                                          \
			snprintf(msg, sizeof(msg), "%s %s", label,                         \
					 p->field ? "TRUE" : "FALSE");                             \
			PUMP_Event(p, "STATUS_CHANGE", "SYSTEM", msg, 0, 0, 0);            \
		}                                                                      \
	} while (0)
	LOG_FLAG(INPUT_READY, "Inputs ready");
	LOG_FLAG(FLOAT_READY, "Floats ready");
	LOG_FLAG(OUTPUT_KNOWN, "Relay output known");
	LOG_FLAG(IO_ERROR, "TCA I/O fault");
	LOG_FLAG(SELECTOR_ERROR, "Selector fault");
	LOG_FLAG(SENSOR_ERROR, "Float sequence fault");
	LOG_FLAG(LEVEL_VALID, "Ultrasonic valid");
	LOG_FLAG(LEVEL_MISMATCH, "Level mismatch");
	LOG_FLAG(LEVEL_TOO_LOW, "Low level");
	LOG_FLAG(LEVEL_TOO_HIGH, "High level");
	LOG_FLAG(CRITICAL_LEVEL, "Critical level");
	LOG_FLAG(INTERLOCK_ERROR, "Hardware interlock fault");
	LOG_FLAG(REMOTE, "Remote override active");
#undef LOG_FLAG
	if (p->IO_ERROR && !old->IO_ERROR)
		PUMP_FAIL("TCA I/O fault (latched)");
	if (p->SELECTOR_ERROR && !old->SELECTOR_ERROR)
		PUMP_FAIL("Selector contact conflict");
	if (p->SENSOR_ERROR && !old->SENSOR_ERROR) {
		snprintf(msg, sizeof(msg),
				 "Float sequence fault S1=%d S2=%d S3=%d S4=%d", p->SENSOR[0],
				 p->SENSOR[1], p->SENSOR[2], p->SENSOR[3]);
		PUMP_FAIL(msg);
	}
	if (p->LEVEL_MISMATCH && !old->LEVEL_MISMATCH) {
		snprintf(msg, sizeof(msg), "Float/ultrasonic mismatch at %.2f ft",
				 p->LEVEL_FEET);
		PUMP_FAIL(msg);
	}
	if (p->INTERLOCK_ERROR && !old->INTERLOCK_ERROR)
		PUMP_FAIL("Automatic safety permissive lost");
	if (p->SOURCE != PUMP_FLOAT_ONLY && !p->LEVEL_VALID && old->LEVEL_VALID)
		PUMP_FAIL("Required ultrasonic reading invalid");

	if (PUMP_Alarm(p) != PUMP_Alarm(old))
		PUMP_Event(p, "ALARM_CHANGE", "SYSTEM",
				   PUMP_Alarm(p) ? "Alarm command ON" : "Alarm command OFF", 0,
				   0, 0);
}
void PUMP_LogTask(void *arg) {
	(void)arg;
	PUMP_WaitForStartup();
	PUMP_EVENT_t event;

	while (1) {
		PUMP_BOARD_DrainErrors();
		if (xQueueReceive(PUMP_LOG_QUEUE, &event, pdMS_TO_TICKS(500)) ==
			pdTRUE) {
			if (event.flush_id) {
				xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
				PUMP_FLUSH_ACK = event.flush_id;
				xSemaphoreGive(PUMP_LOCK);
				continue;
			}
			bool written = false;
			if (SD_CARD_Lock()) {
				written = PUMP_WriteLog(&event);
				SD_CARD_Unlock();
			}
			if (!written) {
				PUMP_LogError();
				ESP_LOGE(PUMP_TAG, "SD event record failed");
			}
		}
	}
}

/* Debug errors: independent bounded RAM queue, safe even before PUMP_LOCK
 * exists and when callers hold TCA/PUMP_LOCK. No SD I/O in control task.
 * Repeated identical faults are printed/queued at most once per 30 s.
 * Normal false predicates (e.g. S1 dry) are not errors. */
#define ERROR_CAP 32
typedef struct {
	time_t wall;
	uint64_t ms;
	char function[40], message[128];
} BOARD_ERROR_t;
static BOARD_ERROR_t errors[ERROR_CAP];
static struct {
	uint64_t ms;
	char function[40], message[128];
	bool used;
} recent[16];
static unsigned error_head, error_count, recent_next;
static uint32_t error_dropped;
static bool error_sd_offline;
static portMUX_TYPE error_lock = portMUX_INITIALIZER_UNLOCKED;
bool PUMP_BOARD_ErrorSDOffline(void) {
	portENTER_CRITICAL(&error_lock);
	bool offline = error_sd_offline;
	portEXIT_CRITICAL(&error_lock);
	return offline;
}
static void set_error_sd_offline(bool value) {
	portENTER_CRITICAL(&error_lock);
	error_sd_offline = value;
	portEXIT_CRITICAL(&error_lock);
}

bool PUMP_BOARD_Error(const char *function, const char *message) {
	BOARD_ERROR_t e = {.wall = time(NULL), .ms = PUMP_Now()};
	PUMP_CsvText(e.function, sizeof(e.function), function);
	PUMP_CsvText(e.message, sizeof(e.message), message);
	portENTER_CRITICAL(&error_lock);
	for (unsigned i = 0; i < 16; i++) {
		if (recent[i].used && !strcmp(recent[i].function, e.function) &&
			!strcmp(recent[i].message, e.message)) {
			if (e.ms - recent[i].ms < 30000) {
				portEXIT_CRITICAL(&error_lock);
				return false;
			}
			recent[i].used = false;
			break;
		}
	}
	unsigned j = recent_next++ % 16;
	recent[j].used = true;
	recent[j].ms = e.ms;
	memcpy(recent[j].function, e.function, sizeof(e.function));
	memcpy(recent[j].message, e.message, sizeof(e.message));
	if (error_count < ERROR_CAP) {
		errors[(error_head + error_count) % ERROR_CAP] = e;
		error_count++;
	} else
		error_dropped++;
	portEXIT_CRITICAL(&error_lock);
	ESP_LOGE("PUMP_ERROR", "%s: %s", e.function, e.message);
	return false;
}
uint32_t PUMP_BOARD_ErrorDrops(void) {
	portENTER_CRITICAL(&error_lock);
	uint32_t n = error_dropped;
	portEXIT_CRITICAL(&error_lock);
	return n;
}
/* Only logger task, or startup failure before logger exists.
 * Keep failed SD record buffered; no recursive error log on SD failure. */
void PUMP_BOARD_DrainErrors(void) {
	static bool sd_failed;
	for (unsigned i = 0; i < 8; i++) {
		BOARD_ERROR_t e;
		portENTER_CRITICAL(&error_lock);
		bool pending = error_count != 0;
		if (pending)
			e = errors[error_head];
		portEXIT_CRITICAL(&error_lock);
		if (!pending)
			return;
		if (!SD_CARD_INITALIZE_SUCCESS_FLAG || !SD_CARD_Lock()) {
			if (!sd_failed)
				ESP_LOGE("PUMP_ERROR", "Error report SD unavailable");
			sd_failed = true;
			set_error_sd_offline(true);
			return;
		}
		bool ok = PUMP_Rotate(PUMP_ERROR_FILE, PUMP_ERROR_OLD);
		FILE *f = ok ? fopen(PUMP_ERROR_FILE, "a") : NULL;
		if (f) {
			if (ftell(f) == 0)
				ok = fprintf(f, "TIME,UPTIME_MS,FUNCTION,MESSAGE\n") >= 0;
			char date[32];
			PUMP_DateTime(e.wall, date);
			if (fprintf(f, "%s,%llu,%s,%s\n", date, (unsigned long long)e.ms,
						e.function, e.message) < 0)
				ok = false;
			if (fclose(f) != 0)
				ok = false;
		} else
			ok = false;
		SD_CARD_Unlock();
		if (!ok) {
			if (!sd_failed)
				ESP_LOGE("PUMP_ERROR", "Error report write failed");
			sd_failed = true;
			set_error_sd_offline(true);
			return;
		}
		sd_failed = false;
		set_error_sd_offline(false);
		portENTER_CRITICAL(&error_lock);
		error_head = (error_head + 1) % ERROR_CAP;
		error_count--;
		portEXIT_CRITICAL(&error_lock);
	}
}

/* Authorized SD report download, called by the pump HTTP registrar. */
#include "USERS_AUTH_API.h"
/* GET /PUMP_LOG, /PUMP_RUN_LOG, /PUMP_DAILY?DATE=YYYYMMDD.
 * Optional OLD=1 chooses the rotated event/run report.
 * OFFSET is a byte cursor returned as X-Next-Offset; default is recent tail.
 * Each response ends at complete CSV row, with bounded memory and SD lock.
 */
esp_err_t PUMP_LOG_HANDLER(httpd_req_t *req) {

	AUTH_CONTEXT_t ctx;
	if (JWT_AUTHORIZE_PERMISSION(req, PERM_VIEW_DEVICE, &ctx) != ESP_OK) {
		PUMP_FAIL("Log download authorization rejected");
		return ESP_OK;
	}
	AUTH_SET_RESPONSE_HEADERS(req);

	if (!PUMP_STARTED)
		return PUMP_HTTP_ERROR(req, HTTPD_404_NOT_FOUND, "Pump not ready");
	char query[100] = "", day[9], path_buf[96], value[24];
	size_t uri_len = strcspn(req->uri, "?");
	bool run = uri_len == strlen("/PUMP_RUN_LOG") &&
			   !strncmp(req->uri, "/PUMP_RUN_LOG", uri_len);
	bool daily = uri_len == strlen("/PUMP_DAILY") &&
				 !strncmp(req->uri, "/PUMP_DAILY", uri_len);
	size_t qlen = httpd_req_get_url_query_len(req);
	if (qlen >= sizeof(query) ||
		(qlen &&
		 httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK))
		return PUMP_HTTP_ERROR(req, HTTPD_400_BAD_REQUEST, "Invalid query");
	bool old =
		httpd_query_key_value(query, "OLD", value, sizeof(value)) == ESP_OK &&
		!strcmp(value, "1");
	bool error_log = uri_len == strlen("/PUMP_ERROR_LOG") &&
					 !strncmp(req->uri, "/PUMP_ERROR_LOG", uri_len);
	const char *path = run ? (old ? PUMP_RUN_OLD : PUMP_RUN_FILE)
						   : (old ? PUMP_LOG_OLD : PUMP_LOG_FILE);
	if (error_log)
		path = old ? PUMP_ERROR_OLD : PUMP_ERROR_FILE;
	if (daily) {
		PUMP_Day(time(NULL), day);
		if (httpd_query_key_value(query, "DATE", value, sizeof(value)) ==
			ESP_OK) {
			if (strlen(value) > 8)
				return PUMP_HTTP_ERROR(req, HTTPD_400_BAD_REQUEST,
									   "Invalid date");
			memcpy(day, value, strlen(value) + 1);
		}
		if (!PUMP_DailyPath(day, path_buf, sizeof(path_buf)))
			return PUMP_HTTP_ERROR(req, HTTPD_400_BAD_REQUEST, "Invalid date");
		path = path_buf;
	}
	long offset = -1;
	if (httpd_query_key_value(query, "OFFSET", value, sizeof(value)) ==
		ESP_OK) {
		char *end;
		offset = strtol(value, &end, 10);
		if (!value[0] || *end || offset < 0)
			return PUMP_HTTP_ERROR(req, HTTPD_400_BAD_REQUEST,
								   "Invalid offset");
	}
	char *data = malloc(8192);
	if (!data)
		return PUMP_HTTP_ERROR(req, HTTPD_500_INTERNAL_SERVER_ERROR,
							   "No memory");
	if (!SD_CARD_Lock()) {
		free(data);
		return PUMP_HTTP_ERROR(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SD busy");
	}
	bool ok = false;
	size_t len = 0, skip = 0;
	long file_size = 0, start = 0, next = 0;
	FILE *f = SD_CARD_INITALIZE_SUCCESS_FLAG ? fopen(path, "r") : NULL;
	if (f) {
		if (fseek(f, 0, SEEK_END) == 0 && (file_size = ftell(f)) >= 0) {
			start =
				offset < 0 ? (file_size > 8192 ? file_size - 8192 : 0) : offset;
			if (start <= file_size && fseek(f, start, SEEK_SET) == 0) {
				len = fread(data, 1, 8192, f);
				ok = !ferror(f);
				if (offset < 0 && start > 0)
					while (skip < len && data[skip++] != '\n') {
					}
				/* Only send complete rows. Byte cursor for subsequent page. */
				while (len > skip && data[len - 1] != '\n')
					len--;
				next = start + (long)len;
			}
		}
		fclose(f);
	}
	SD_CARD_Unlock();
	if (!ok) {
		free(data);
		return PUMP_HTTP_ERROR(req, HTTPD_404_NOT_FOUND,
							   "Log unavailable or cursor invalid");
	}
	char head[32];
	snprintf(head, sizeof(head), "%ld", file_size);
	httpd_resp_set_hdr(req, "X-File-Size", head);
	snprintf(head, sizeof(head), "%ld", next);
	httpd_resp_set_hdr(req, "X-Next-Offset", head);
	httpd_resp_set_hdr(req, "Access-Control-Expose-Headers",
					   "X-File-Size, X-Next-Offset");
	httpd_resp_set_type(req, "text/csv");
	esp_err_t r = httpd_resp_send(req, data + skip, len - skip);
	free(data);
	return r;
}
