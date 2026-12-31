/*
 * REMOTE_DEBUG.h
 *
 * A serial monitor in the web page, for sites where nobody can connect a cable. Shows the
 * log lines of the firmware and every byte sent and received on the serial ports, also of a
 * dispenser whose protocol is not added yet. It only reads: nothing can be sent from here.
 * Lines that may hold a password, token or key are dropped.
 *
 *   GET  /REMOTE_DEBUG?AFTER=<seq>     newer lines
 *   POST /REMOTE_DEBUG {"REMOTE_DEBUG":{"ENABLED":true,"LEVEL":"INFO"}}
 */
#ifndef MAIN_REMOTE_DEBUG_H_
#define MAIN_REMOTE_DEBUG_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include <esp_http_server.h>

esp_err_t REMOTE_DEBUG_INIT(void);
void      REMOTE_DEBUG_BUS(const char *PORT, bool TX, const uint8_t *DATA, int LENGTH);
void      REMOTE_DEBUG_HTTP_REGISTER(httpd_handle_t server);

#endif /* MAIN_REMOTE_DEBUG_H_ */
