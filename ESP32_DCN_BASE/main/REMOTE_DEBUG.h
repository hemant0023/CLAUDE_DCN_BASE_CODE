/*
 * REMOTE_DEBUG.h
 *
 * A serial monitor in the web page, for sites where nobody can connect a cable. Shows the
 * log lines of the firmware and every byte sent and received on the serial ports, also of a
 * device whose protocol is not added yet. It only reads: nothing can be sent from here.
 * Lines that may hold a password, token or key are dropped.
 *
 *   GET /api/v1/debug/lines?AFTER=<seq>     newer lines
 *   GET /api/v1/debug/file                  all lines that are still there, as a text file
 * Filter for both: PORT=RS485_1 (LOG: only log lines), LEVEL=WARNING (this level and worse), TEXT=part of a line.
 * On, off and level are in the settings topic DEBUG.
 */
#ifndef MAIN_REMOTE_DEBUG_H_
#define MAIN_REMOTE_DEBUG_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>

esp_err_t REMOTE_DEBUG_INIT(void);
void      REMOTE_DEBUG_BUS(const char *PORT, bool TX, const uint8_t *DATA, int LENGTH);
void      REMOTE_DEBUG_HTTP_REGISTER(void);
void      REMOTE_DEBUG_SET(bool ENABLED, char LEVEL);           // LEVEL: E W I D V

#endif /* MAIN_REMOTE_DEBUG_H_ */
