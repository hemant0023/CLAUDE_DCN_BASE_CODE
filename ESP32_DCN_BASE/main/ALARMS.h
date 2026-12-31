/*
 * ALARMS.h
 *
 * Watches the device and tells the people in the alarm settings by SMS and email when something is wrong and when it
 * is good again. An alarm must last a minute before it counts, and one alarm gives at most one message in 10 minutes.
 * Every change is in the activity log too.
 *   GET  /api/v1/alarms        settings, and in STATE the alarms and the result of the last messages
 *   POST /api/v1/alarms/test   {"WAY":"EMAIL"} or {"WAY":"SMS"}, a job: sends a test message to all receivers
 */
#ifndef MAIN_ALARMS_H_
#define MAIN_ALARMS_H_

#include <stdint.h>
#include <esp_err.h>

struct cJSON;

typedef enum {
    ALARM_NO_CONNECTION,
    ALARM_SD_CARD,
    ALARM_LOW_MEMORY,
    ALARM_DEVICE,
    ALARM_LIMIT,
    ALARM_WATER,
    ALARM_COUNT
} ALARM_t;

esp_err_t ALARMS_START(void);
void ALARMS_HTTP_REGISTER(void);
uint8_t ALARMS_BUTTON_PIN(void); // 15 or 16: the feedback button of the hooter, 0: none
uint8_t ALARMS_HOOTER_PIN(void); // 15 or 16 for the alarms of all slaves, 0: none
int ALARMS_ACTIVE_COUNT(void);
struct cJSON *ALARMS_STATE(void); // the caller deletes it

#endif /* MAIN_ALARMS_H_ */
