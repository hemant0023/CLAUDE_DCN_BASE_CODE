/*
 * CLOUD_HTTP.h
 *
 * Sends the live data of dispensers and tanks to a web service, settings in /FCC_HTTP_CONFIGURATION.
 * WiFi only.
 */
#ifndef MAIN_CLOUD_HTTP_H_
#define MAIN_CLOUD_HTTP_H_

#include <stdint.h>
#include <esp_err.h>

typedef struct { char TEXT[40], LAST_ERROR[80]; uint32_t LAST_SYNC; } CLOUD_HTTP_STATUS_t;

esp_err_t CLOUD_HTTP_START(void);
void      CLOUD_HTTP_STATUS(CLOUD_HTTP_STATUS_t *OUT);

#endif /* MAIN_CLOUD_HTTP_H_ */
