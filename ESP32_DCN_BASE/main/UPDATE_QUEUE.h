/*
 * UPDATE_QUEUE.h
 *
 * Jobs: requests that wait for a slave, a modem, a scan or a server. The browser gets 202 with the number of the
 * job at once, and one task runs the jobs one after the other. A route says it with .JOB = true, see DCN_API.h.
 *   GET    /api/v1/jobs            the own jobs, a master admin sees all
 *   GET    /api/v1/jobs/<number>   state and answer
 *   DELETE /api/v1/jobs/<number>   stops a job that has not started
 *
 * CHANGE 2026-12-28: only jobs in RAM, with their answer. The list on the SD card is removed.
 * REASON: normal settings are saved at once now, and the activity log keeps who changed what.
 */
#ifndef MAIN_UPDATE_QUEUE_H_
#define MAIN_UPDATE_QUEUE_H_

#include <esp_err.h>
#include "DCN_API.h"

esp_err_t UPDATE_QUEUE_START(void);
void UPDATE_QUEUE_HTTP_REGISTER(void);

/* Copies the request. Writes the answer 202 with the number, or 429 when the list is full. */
void UPDATE_QUEUE_ADD(const DCN_CHANGE_t *C, DCN_ANSWER_t *A);

#endif /* MAIN_UPDATE_QUEUE_H_ */
