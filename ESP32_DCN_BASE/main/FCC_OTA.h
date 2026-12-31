/*
 * FCC_OTA.h
 *
 * Firmware and web page update from the browser.
 *   GET  /api/v1/update             state
 *   POST /api/v1/update/firmware    the .bin file, header X-File-SHA256 needed
 *   POST /api/v1/update/web         storage.bin, the same way
 *   POST /api/v1/update/search      asks the server for a newer version now, a job
 *   POST /api/v1/update/install     loads and installs it, a job. It is used after a restart
 *   GET, PUT /api/v1/update/settings, and /api/v1/update/certificate for the certificate that checks the server
 *   POST /api/v1/device/restart
 *
 * SERVER_URL of the settings is the address of a small JSON file. WEB may be left out. URL may be a full address or a
 * name beside this file:
 *   {"PROJECT":"DCN_BASE","VERSION":"1.1.0","NOTES":"What is new",
 *    "FIRMWARE":{"URL":"DCN_BASE.bin","SHA256":"..."},"WEB":{"URL":"storage.bin","SHA256":"..."}}
 * Only https. The certificate of the server is checked with the uploaded one, else with the public list. With
 * AUTO_SEARCH the device looks every SEARCH_HOURS and shows a newer version. It never installs by itself.
 */
#ifndef MAIN_FCC_OTA_H_
#define MAIN_FCC_OTA_H_

/* A new firmware is kept only when it still runs a minute after the start, else the old one comes back. */
void FCC_OTA_CONFIRM_LATER(void);
void FCC_OTA_HTTP_REGISTER(void);
void FCC_OTA_SEARCH_WORK(void);     // called every few seconds by the task of the jobs
const char *FCC_OTA_NEWER(void);    // version that waits on the server, else ""

#endif /* MAIN_FCC_OTA_H_ */
