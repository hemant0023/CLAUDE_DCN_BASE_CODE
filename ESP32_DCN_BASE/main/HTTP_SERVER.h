/*
 * HTTP_SERVER.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_HTTP_SERVER_H_
#define MAIN_HTTP_SERVER_H_


#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_err.h>
#include "esp_event.h"
#include "cJSON.h"
#include "GLOBAL_VARIABLE.h"
//server

#define HTTP_SERVER_TAG "HTTP_SERVER"

#include "esp_tls.h"
#include "cJSON.h"
#include <esp_https_server.h>
#include <esp_http_server.h>
#include "esp_http_client.h"
#include "esp_tls_crypto.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "esp_spiffs.h"

extern bool HTTP_CLIENT_RESPOND_DATA_FLAG;
#define HTTP_CLIENT_TAG "DCN_HTTP_CLIENT_REQUEST"

#define COMPRESS_GZIP_FILE 1
#define SPIFF_MAX_NVS_OPEN_READ_RETRIES 3

#define     MAX(a,b) ((a) > (b) ? (a) : (b))
#define     MIN(a,b) ((a) < (b) ? (a) : (b))

 #define HTTPD_401        "401 UNAUTHORIZED"
extern httpd_handle_t server;
extern httpd_handle_t HTTP_server ;


/* CHANGE 2026-12-28: buffer sizes and number of connections are in BOARD_CONFIG.h.
 * REASON: they depend on the memory of the board. */
#include "BOARD_CONFIG.h"
#define WEB_SOCKET_FLAG 1

extern int ws_client_count;

/* CHANGE 2026-12-28: the linked certificates are gone, see DEVICE_IDENTITY.h.
 * REASON: one private key for all devices was part of the program file. */
void   STOP_START_HTTP_SERVER(httpd_handle_t *server, bool STOP_SERVER, bool RESTART_SERVER);

/* CHANGE 2026-12-29: ports, time limit and the check of clients are settings, topic SET_WEB. */
void WEB_SERVER_AGAIN(void);                // starts it again with new settings, after the answer is sent
bool WEB_CHECK_ON(void);                    // CLIENT_CHECK is set
bool WEB_CHECK_OFF(const char *REASON);     // true: it was on
const char *WEB_CHECK_TEXT(void);           // for the page
void WEB_CHECK_LATE(void);                  // event WEB_CHECK_TIME_OVER

void HTTP_disconnect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
void HTTP_connect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);

esp_err_t   serve_file(httpd_req_t *req, const char *path, const char *type, bool COMPRESS_GZIP);


//////HTTP CLIENT //////////////////////////////////////
typedef struct {
	
    char *response;
    int   response_len;
    int   buffer_size;
    
} HTTP_RESPONSE_STRUCT;

extern HTTP_RESPONSE_STRUCT *http_res; // Make it persistent
int         PERFORM_HTTP_REQUEST(uint8_t HTTP_REQUEST_MAX_RETRIES,const char *url,  esp_http_client_method_t http_method , const char *post_data, const char * content_type, const char **headers, int num_headers);

void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG);
void print_server_cert_info(const unsigned char *cert_pem, size_t cert_len);
void print_peer_cert_info( mbedtls_ssl_context *ssl);

/* Live data for all open WebSocket connections. Returns at once, the task of the web server sends. */
esp_err_t WEBSOCKET_DATA_SEND(const char *DATA);
void LIVE_REGISTER(httpd_handle_t SERVER);

void INIT_SPIFFS();


void FREE_HTTP_CLIENT_RESPONSE(void);


#endif /* MAIN_HTTP_SERVER_H_ */
