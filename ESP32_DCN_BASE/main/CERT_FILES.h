/*
 * CERT_FILES.h
 *
 * Keeps the uploaded certificates as files in a small SPIFFS part of its own ("certs" in the partition table).
 * It is not the SPIFFS part of the web pages: an update of the pages replaces that one completely, and the web server
 * sends its files to everybody. Nothing sends the files of this part.
 *
 * A new text is written beside the old one first, so a power cut never leaves half a certificate.
 * When the part is missing or damaged the device works on with the certificate that it made itself.
 */
#ifndef MAIN_CERT_FILES_H_
#define MAIN_CERT_FILES_H_

#include <stddef.h>
#include <esp_err.h>

#define CERT_FILE_DCN "DCN"          // certificate and private key of this device, one behind the other
#define CERT_FILE_DCN_CA "DCN_CA"    // the certificates above it
#define CERT_FILE_CLIENT_CA "CLIENT" // checks the other side
#define CERT_FILE_CLOUD_CA "CLOUD"   // checks the cloud server
#define CERT_FILE_UPDATE_CA "UPDATE" // checks the server with the updates

esp_err_t CERT_FILES_INIT(void);                            // before DEVICE_IDENTITY_INIT and the factory reset
char *CERT_FILE_READ(const char *NAME);                     // free() it. NULL: not stored, or no memory
esp_err_t CERT_FILE_WRITE(const char *NAME, const char *TEXT);
esp_err_t CERT_FILE_DELETE(const char *NAME);               // ESP_ERR_NOT_FOUND: was not stored
esp_err_t CERT_FILES_ERASE(void);                           // all of them, for the factory reset

#endif /* MAIN_CERT_FILES_H_ */
