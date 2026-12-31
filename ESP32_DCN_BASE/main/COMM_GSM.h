/*
 * COMM_GSM.h
 *
 * The mobile network module on UART2: state of the module, SMS, and MQTT for COMM_MANAGER.c.
 *   GET  /api/v1/gsm/state   module, SIM card, operator, signal
 *   POST /api/v1/gsm/sms     {"NUMBER":"+919812345678","TEXT":"..."}, a job
 */
#ifndef MAIN_COMM_GSM_H_
#define MAIN_COMM_GSM_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>

#define GSM_NUMBER_MAX 16
#define GSM_SMS_MAX 160

typedef struct {
    char TEXT[48];     // READY, or what is wrong
    char OPERATOR[32]; // empty: not known
    bool REGISTERED, ROAMING;
    int SIGNAL_DBM; // 0: not known. -51 is best, -113 worst
    uint32_t SMS_SENT, SMS_FAILED;
} GSM_STATE_t;

esp_err_t GSM_START(void);
void GSM_HTTP_REGISTER(void);
void GSM_RELOAD(void); // after the settings changed
void GSM_STATE_GET(GSM_STATE_t *OUT);
/* Waits up to 80 s. Only for a job or a task of its own, not for a web request. WHY is the result as a text. */
bool GSM_SMS_SEND(const char *NUMBER, const char *TEXT, char *WHY, size_t N);

#endif /* MAIN_COMM_GSM_H_ */
