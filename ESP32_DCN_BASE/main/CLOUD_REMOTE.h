/*
 * CLOUD_REMOTE.h
 *
 * Requests of the cloud server: each address below /api/v1 that the web pages use, with the same answers, checks and
 * rights. The request runs in the task of the web server, like a request of a browser, so nothing is done twice.
 *   request  {"id":"a1","method":"PUT","path":"/devices/1","body":{...},"user":"name of the end user"}
 *   answer   "id":"a1","status":200,"body":{...}
 * The rights are those of REMOTE_USER in the settings of the cloud server. Never possible: login, first setup, and
 * sending of files. All messages: docs/CLOUD_SERVER.md
 *
 * CHANGE 2026-12-30: new file.
 * REASON: Czarai: the end user sees all data on the cloud server and handles everything from there.
 */
#ifndef MAIN_CLOUD_REMOTE_H_
#define MAIN_CLOUD_REMOTE_H_

#include "cJSON.h"

/* Both wait for the web server, 15 s at most, and may be called by several tasks. The caller frees the text. */
/* The answer without the { } around it. NULL: no memory. REMOTE_USER empty: every request is refused. */
char *CLOUD_REMOTE_RUN(const cJSON *REQUEST, const char *REMOTE_USER);
/* DATA of a GET as JSON text, read by the device itself for its own messages. NULL: not possible now. */
char *CLOUD_REMOTE_READ(const char *PATH);

#endif /* MAIN_CLOUD_REMOTE_H_ */
