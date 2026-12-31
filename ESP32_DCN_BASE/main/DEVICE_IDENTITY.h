/*
 * DEVICE_IDENTITY.h
 *
 * The secrets that are different for each device. They are made at the first start with the hardware
 * random generator and kept in NVS, so nothing secret is in the program file.
 *   setup code         for the first master admin
 *   hotspot password   WPA2 password of the hotspot of the device
 *   login key          signs the login tokens
 *   web certificate    own certificate and key, made by the device. Used until a DCN certificate is uploaded
 * None of them is ever written to the log.
 */
#ifndef MAIN_DEVICE_IDENTITY_H_
#define MAIN_DEVICE_IDENTITY_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>

#define DEVICE_LOGIN_KEY_LEN 32

esp_err_t   DEVICE_IDENTITY_INIT(void);                                       // after NVS, before WiFi and the web server
const char *DEVICE_SETUP_CODE(void);
const char *DEVICE_HOTSPOT_PASSWORD(void);
const char *DEVICE_WEB_CERT(void);                                            // PEM text, NULL when it could not be made
const char *DEVICE_WEB_KEY(void);
bool DEVICE_WEB_CERT_FITS(const char *CERT, const char *KEY); // PEM texts, true: the key belongs to the certificate
esp_err_t DEVICE_WEB_CERT_NEW(void);                               // makes and saves a self-signed one, about a second
/* CHANGE 2026-12-29: one uploaded DCN certificate with its key, for the web server and as the identity of the device at
 * the MQTT broker and the HTTP server. It is a file in SPIFFS, see CERT_FILES.h, and comes before the self-made one.
 * REASON: Czarai: one certificate for both, saved in SPIFFS, can be replaced. */
esp_err_t DEVICE_DCN_CERT_SAVE(const char *CERT, const char *KEY); // used after DEVICE_WEB_CERT_LOAD
esp_err_t DEVICE_DCN_CERT_DELETE(void);                            // back to the self-made one. ESP_ERR_NOT_FOUND
char *DEVICE_DCN_CHAIN_READ(void);    // the uploaded certificate and behind it DCN_CA, as it is sent to others
char *DEVICE_DCN_CERT_READ(bool KEY); // the uploaded certificate or its key, free() it. NULL: none uploaded
esp_err_t DEVICE_WEB_CERT_LOAD(void);                              // only while the web server is stopped
esp_err_t   DEVICE_LOGIN_KEY(uint8_t KEY[DEVICE_LOGIN_KEY_LEN], bool MAKE_NEW);
/* Factory reset. REQUEST only makes a mark, the device must restart then. RUN does the work at the start, before
 * DEVICE_IDENTITY_INIT, so a power cut in between does no harm. END is for after SETTINGS_INIT.
 * Kept are the setup code, the hotspot password and the serial number, and all files on the SD card. */
esp_err_t DEVICE_FACTORY_RESET_REQUEST(void);
void DEVICE_FACTORY_RESET_RUN(void);
void DEVICE_FACTORY_RESET_END(void);
void        DEVICE_SETUP_SHOW(void);                                          // only while there is no saved admin

#endif /* MAIN_DEVICE_IDENTITY_H_ */
