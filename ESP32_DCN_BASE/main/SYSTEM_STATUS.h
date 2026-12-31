/*
 * SYSTEM_STATUS.h
 *
 * The state of this device itself for the page Dashboard, GET /api/v1/system-status: load of the processor, memory,
 * temperature of the chip, answers of the web pages, errors, stored messages and the state of every connected part.
 * Nothing here belongs to a slave, see APP_DEVICE.h for those.
 */
#ifndef MAIN_SYSTEM_STATUS_H_
#define MAIN_SYSTEM_STATUS_H_

#include <esp_err.h>

esp_err_t SYSTEM_STATUS_START(void); // measures from now on, every 10 s
void SYSTEM_STATUS_HTTP_REGISTER(void);

#endif /* MAIN_SYSTEM_STATUS_H_ */
