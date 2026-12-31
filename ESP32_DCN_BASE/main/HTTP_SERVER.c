/*
 * HTTP_SERVER.c
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */


#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "sys/stat.h"
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_log.h>
#include <esp_err.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "HTTP_SERVER.h"
#include <esp_timer.h>
#include "APP_DEVICE.h"
#include "DCN_API.h"
#include "USERS_AUTH_API.h"
#include "GLOBAL_VARIABLE.h"
#include "DEVICE_IDENTITY.h"
#include "CUSTUM_EVENT.h"
#include <CUSTUM_NVS_CONFIGURATION.h>
#include "esp_event.h"
#include "cJSON.h"

#define HTTP_SERVER_TAG "HTTP_SERVER"
#include "esp_tls.h"
#include <esp_https_server.h>
#include <esp_http_server.h>
#include "esp_http_client.h"
#include "esp_tls_crypto.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "esp_spiffs.h"

#include "DCN_CONFIGURATION.h"
#include "HEAP_DEBUG.h"
#include "CERT_FILES.h"
#include "FCC_NETWORK.h"
#include "SETTINGS_TABLE.h"
#include "ACTIVITY_LOG.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include <esp_rom_crc.h>
#include <esp_timer.h>


 HTTP_RESPONSE_STRUCT *http_res = NULL; // Make it persistent

httpd_handle_t server = NULL;
httpd_handle_t HTTP_server = NULL;
bool HTTP_CLIENT_RESPOND_DATA_FLAG =  false;


int ws_client_count = 0;
static void remove_ws_client(int sockfd);

void   STOP_START_HTTP_SERVER(httpd_handle_t *server, bool STOP_SERVER, bool RESTART_SERVER);
void   HTTP_disconnect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
void   HTTP_connect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
int    PERFORM_HTTP_REQUEST(uint8_t HTTP_REQUEST_MAX_RETRIES,const char *url,  esp_http_client_method_t http_method , const char *post_data, const char * content_type, const char **headers, int num_headers);

void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG);
void print_server_cert_info(const unsigned char *cert_pem, size_t cert_len);
void print_peer_cert_info( mbedtls_ssl_context *ssl);

void INIT_SPIFFS(void);

/* ==================== files of the web pages (SPIFFS, /storage) ==================== */

/* Sends one file in parts. COMPRESS_GZIP: the stored file is already compressed. */
esp_err_t serve_file(httpd_req_t *req, const char *path, const char *type, bool COMPRESS_GZIP){
    
    FILE *file = fopen(path, "rb");
    if (!file){ ESP_LOGE("SERVE_FILE", "Failed to open file: %s", path); return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "FILE NOT FOUND ON THE DEVICE"); }
    char *buffer = MEMORY_GET(FILE_BUFFER_SIZE);
    if (!buffer){ fclose(file); return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "NOT ENOUGH MEMORY"); }

    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    if (COMPRESS_GZIP) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");

    size_t len;
    esp_err_t r = ESP_OK;
    while (r == ESP_OK && (len = fread(buffer, 1, FILE_BUFFER_SIZE, file)) > 0) r = httpd_resp_send_chunk(req, buffer, len);
    if (ferror(file)) r = ESP_FAIL;
    if (r == ESP_OK) r = httpd_resp_sendstr_chunk(req, NULL);        // end of the answer
    else ESP_LOGE("SERVE_FILE", "%s not sent completely: %s", path, esp_err_to_name(r));    // the connection is closed, so the browser sees it too
    free(buffer);
    fclose(file);
    return r;
}

typedef struct { const char *URI, *FILE_NAME, *TYPE; bool GZIP; } WEB_FILE_t;

static const WEB_FILE_t WEB_FILES[] = {
    {"/",             "/storage/index.html",   "text/html",              false},
#if COMPRESS_GZIP_FILE
    {"/styles.gz",    "/storage/styles.gz",    "text/css",               true},
    {"/scripts.gz",   "/storage/scripts.gz",   "application/javascript", true},
#else
    {"/styles.css",   "/storage/styles.css",   "text/css",               false},
    {"/scripts.js",   "/storage/scripts.js",   "application/javascript", false},
#endif
    {"/fileIcon.png", "/storage/fileIcon.png", "image/png",              false},
    {"/folder.png",   "/storage/folder.png",   "image/png",              false},
    {"/tick.png",     "/storage/tick.png",     "image/png",              false},
    {"/error.png",    "/storage/error.png",    "image/png",              false},
    {"/favicon.ico",  "/storage/favicon.ico",  "image/x-icon",           false},
};

/* A small page inside the program that installs the web pages again. Also at "/" when index.html is missing. */
static esp_err_t RESCUE_GET(httpd_req_t *req) {
    extern const char RESCUE_PAGE[] asm("_binary_RESCUE_html_start");
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, RESCUE_PAGE);
}

/* CHANGE 2026-12-28: the first page is always index.html.
 * REASON: the serial number is a field of /api/v1/device now, and the first setup is /api/v1/setup. */
static esp_err_t WEB_FILE_GET(httpd_req_t *req){
    const WEB_FILE_t *F = req->user_ctx;
    /* CHANGE 2026-12-29: stat() in place of access().
     * REASON: SPIFFS has no access(), so the rescue page came in place of the web pages. */
    struct stat FILE_STATE;
    if (F == &WEB_FILES[0] && stat(F->FILE_NAME, &FILE_STATE) != 0) {
        return RESCUE_GET(req);
    }
    return serve_file(req, F->FILE_NAME, F->TYPE, F->GZIP);
}

static void WEB_FILES_REGISTER(httpd_handle_t SERVER){
    httpd_uri_t RESCUE = {.uri = "/rescue", .method = HTTP_GET, .handler = RESCUE_GET};
    httpd_register_uri_handler(SERVER, &RESCUE);
    for (size_t i = 0; i < sizeof(WEB_FILES) / sizeof(WEB_FILES[0]); i++){
        httpd_uri_t U = {.uri = WEB_FILES[i].URI, .method = HTTP_GET, .handler = WEB_FILE_GET, .user_ctx = (void *)&WEB_FILES[i]};
        httpd_register_uri_handler(SERVER, &U);
    }
}

/* CHANGE 2026-12-28: a file system with an error is checked and repaired, never formatted.
 * REASON: with HTTP_SERVER_DEBUG on, one read error deleted all web pages. */
void INIT_SPIFFS(void) {
    esp_vfs_spiffs_conf_t CONF = {.base_path = "/storage", .max_files = 20, .format_if_mount_failed = false};
    size_t TOTAL = 0;
    size_t USED = 0;
    esp_err_t r = esp_vfs_spiffs_register(&CONF);
    if (r != ESP_OK) {
        ESP_LOGE("WEB_FILES", "no web pages, open /rescue to install them: %s", esp_err_to_name(r));
        return;
    }
    r = esp_spiffs_info(NULL, &TOTAL, &USED);
    if (r != ESP_OK || USED > TOTAL) {
        ESP_LOGW("WEB_FILES", "the file system has an error, it is checked");
        r = esp_spiffs_check(NULL);
    }
    ESP_LOGI("WEB_FILES", "%u of %u bytes used, %s", (unsigned)USED, (unsigned)TOTAL, esp_err_to_name(r));
}

esp_err_t http_event_handler(esp_http_client_event_t *event){
	
	
#define INITIAL_BUFFER_SIZE 2048  

    switch (event->event_id){
        
        case HTTP_EVENT_ERROR:
            ESP_LOGE(HTTP_CLIENT_TAG, "HTTP_EVENT_ERROR");
            break;

        case HTTP_EVENT_ON_CONNECTED:

            ESP_LOGW(HTTP_CLIENT_TAG, "HTTP_EVENT_ON_CONNECTED");
           
            if (HTTP_CLIENT_RESPOND_DATA_FLAG && !http_res ){
			    http_res = (HTTP_RESPONSE_STRUCT *) MEMORY_GET(sizeof(HTTP_RESPONSE_STRUCT));
                if(!http_res){
                    ESP_LOGE(HTTP_CLIENT_TAG, "Failed to allocate memory for http_res");
                    return ESP_FAIL;
                } 
                
                http_res->response_len = 0;
                http_res->buffer_size = INITIAL_BUFFER_SIZE;
                http_res->response = (char *) MEMORY_GET(http_res->buffer_size);
               
                if(!http_res->response){
			       ESP_LOGE(HTTP_CLIENT_TAG, "http_res->response");
                   if(http_res){
                   free(http_res);
                   http_res = NULL;}
                   return ESP_FAIL;
                }
            }
            
            break;

        case HTTP_EVENT_ON_HEADER:
            ESP_LOGI(HTTP_CLIENT_TAG, "HTTP_EVENT_ON_HEADER, key=%s", event->header_key);
            break;

        case HTTP_EVENT_ON_DATA:
        
           if (!HTTP_CLIENT_RESPOND_DATA_FLAG){
			    ESP_LOGI(HTTP_CLIENT_TAG, "STORAGE HTTP_CLIENT_RESPOND_DATA_FLAG IS FALSE");
			    return ESP_FAIL;
		   }
		   
            if ( !http_res || !event->data){
                ESP_LOGE(HTTP_CLIENT_TAG, "SYSTEM DATA http_res buffer NULL");
                return ESP_FAIL;
            }


            if (http_res->response && http_res->response_len + event->data_len + 1 >= http_res->buffer_size && http_res->response_len + event->data_len + 10 < esp_get_free_heap_size()  ){
            
                http_res->buffer_size = http_res->response_len + event->data_len + 2;
                ESP_LOGW(HTTP_CLIENT_TAG, "CLIENT REALLOCATED BUFFER size [%d] REALLOCATED SIZE [%d]  EVENT DATA SIZE [%d]",http_res->buffer_size,http_res->response_len + event->data_len + 10 , event->data_len);
                
                char *new_buf = MEMORY_OK(http_res->buffer_size, __func__) ? (char *)realloc(http_res->response, http_res->buffer_size) : NULL;
                if(!new_buf){
                    ESP_LOGE(HTTP_CLIENT_TAG, "Failed to expand response buffer [%d]",event->data_len);
			      if(http_res){
					if(http_res->response){
                    free(http_res->response);}
                    free(http_res);
                    http_res = NULL;
                    }
                    return ESP_FAIL;
                }

                http_res->response = new_buf;
            }

            // Append received data
            memcpy(http_res->response + http_res->response_len, event->data, event->data_len);
            http_res->response_len += event->data_len;
            http_res->response[http_res->response_len] = '\0';  // Ensure null termination
            break;
            
        case HTTP_EVENT_ON_FINISH:
         
           ESP_LOGI(HTTP_CLIENT_TAG, "HTTP_EVENT_ON_FINISH");
          
            if (http_res && http_res->response){
                ESP_LOGI(HTTP_CLIENT_TAG, "HTTP CLIENT-SERVER Response: %d bytes", http_res->response_len);
              }
            
            break;

        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGE(HTTP_CLIENT_TAG, "HTTP_client_EVENT_DISCONNECTED");
            

            break;

        default:
            ESP_LOGE(HTTP_CLIENT_TAG, "HTTP_EVENT_DEFAULT %d",event->event_id);
       }
    return ESP_OK;
}


int PERFORM_HTTP_REQUEST(uint8_t HTTP_REQUEST_MAX_RETRIES,const char *url,  esp_http_client_method_t http_method , const char *post_data, const char * content_type, const char **headers, int num_headers) {
	
	int status_code=0;
	uint8_t retry_count = 0;
	char *header_value = NULL;


    esp_http_client_config_t config = {
		
       .url = url,
     //.path
     //.query
      //.port
       .method =        http_method,
       .event_handler = http_event_handler,
    // .transport_type
       .timeout_ms = 10000,
       .disable_auto_redirect = false,
       .use_global_ca_store = false,
       .skip_cert_common_name_check = true,
       .keep_alive_enable = true,
     
     
    };


    esp_http_client_handle_t HTTP_client = esp_http_client_init(&config);
    if (HTTP_client == NULL) {
    ESP_LOGE("HTTP", "Client handle is NULL! Aborting HTTP request.");
    return ESP_FAIL;
  }
  
  if(headers != NULL && num_headers > 0){
	  
    for (int i = 0; i < num_headers; i += 2) {
        if (headers[i] && headers[i + 1]) {
            esp_http_client_set_header(HTTP_client, headers[i], headers[i + 1]);
        } else {
            ESP_LOGE(HTTP_CLIENT_TAG, "Invalid header key-value pair at index %d", i);
        }
    }
    
   }else{
        }


    if ((http_method == HTTP_METHOD_POST || http_method== HTTP_METHOD_PUT)){
		
      if (content_type != NULL){
			esp_http_client_set_header(HTTP_client, "Content-Type", content_type);
        }
        
       if (post_data && post_data != NULL){
             esp_http_client_set_post_field(HTTP_client, post_data, strlen(post_data));
             }
    }

    while (retry_count < HTTP_REQUEST_MAX_RETRIES){
       
       ESP_LOGW(HTTP_CLIENT_TAG, "SENDING HTTP CLIENT REQUEST TO URL:%s",url);
       err = esp_http_client_perform(HTTP_client);
      if(err == ESP_OK){
            status_code = esp_http_client_get_status_code(HTTP_client);
           ESP_LOGI(HTTP_CLIENT_TAG, "HTTP STATUS CODE  = %d, CONTENT LEN  = %"PRIu64,status_code,esp_http_client_get_content_length(HTTP_client));           
            
          if (status_code == 200 || status_code == 201){
			 err = esp_http_client_get_header(HTTP_client, "Content-Type", &header_value);
                 if(err == ESP_OK && header_value != NULL) {
					   ESP_LOGI(HTTP_CLIENT_TAG, "Content-Type: %s", header_value);
              }else{
               ESP_LOGE(HTTP_CLIENT_TAG, "Content-Type Header not found IN HTTP CLIENT RESPOND");
                  }
           
               if (HTTP_client != NULL) { esp_http_client_cleanup(HTTP_client) ;}
               return status_code;
             
       }else if (status_code == 301 || status_code == 302){
		   
              char *location=NULL;
              esp_http_client_get_header(HTTP_client, "Location", &location);

           if (strlen(location) > 0){
			   
              ESP_LOGI(HTTP_CLIENT_TAG, "Redirecting to: %s", location);
              if (HTTP_client != NULL) { esp_http_client_cleanup(HTTP_client) ;}
              HTTP_CLIENT_RESPOND_DATA_FLAG = true;
              return PERFORM_HTTP_REQUEST(HTTP_REQUEST_MAX_RETRIES, location, http_method, NULL, NULL,NULL, 0);
              }
              
        }else{
                ESP_LOGE(HTTP_CLIENT_TAG, "DCN UNEXPECTED RESPONSE, ATTEMPTING RETRY[%d/%d] : Status: %d",retry_count +1,HTTP_REQUEST_MAX_RETRIES,  status_code);
             }
       
       
        }else{
            ESP_LOGE(HTTP_CLIENT_TAG, "DCN HTTP CLIENT REQUEST FAILED: ATTEMPTING RETRY [%d/%d] ERROR REASON :%s",retry_count +1 ,HTTP_REQUEST_MAX_RETRIES, esp_err_to_name(err));
          }
                   
    
       retry_count++;
       
       if (HTTP_REQUEST_MAX_RETRIES > 1){  
		    vTaskDelay(2000 / portTICK_PERIOD_MS); }
    
    }


    if (retry_count == HTTP_REQUEST_MAX_RETRIES){
		
        ESP_LOGE(HTTP_CLIENT_TAG,"DCN HTTP CLIENT REQUEST FAILED MAX RETRIES REACH FAILED GIVE UP");
 
   }else{
	
       
        }


   if (HTTP_client != NULL){ 
	   esp_http_client_cleanup(HTTP_client) ;
   }
   
    return status_code;
}


void http_server_event_handler(void *event_handler_arg, esp_event_base_t event_base, int32_t event_id, void *event_data){

 #define HTTPS_SERVER_TAG "DCN_HTTPS_EVENT_SERVER"
 #define EVENT_SERVER_TAG "DCN_HTTP_EVENT_SERVER"

   if(event_base == ESP_HTTP_SERVER_EVENT){

	
    switch (event_id){
		
        case HTTP_SERVER_EVENT_ERROR:
            ESP_LOGE(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_ERROR \n");
            
            break;
        case HTTP_SERVER_EVENT_START:
           ESP_LOGI(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_START \n");
            break;
        case HTTP_SERVER_EVENT_ON_CONNECTED:
            break;
        case HTTP_SERVER_EVENT_ON_HEADER:
            break;
        case HTTP_SERVER_EVENT_HEADERS_SENT:
            break;
        case HTTP_SERVER_EVENT_ON_DATA:
         break;
       case HTTP_SERVER_EVENT_SENT_DATA:
           break;
        case HTTP_SERVER_EVENT_DISCONNECTED:
            ESP_LOGW(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_DISCONNECTED\n");
            break;
        case HTTP_SERVER_EVENT_STOP:
            ESP_LOGE(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_STOP \n");
            break;
        default:
            break;
    }


  }else if(event_base == ESP_HTTPS_SERVER_EVENT){
  
  switch (event_id){


        case HTTPS_SERVER_EVENT_ERROR:
        
            ESP_LOGE(HTTPS_SERVER_TAG, "HTTP_SERVER_EVENT_ERROR \n");
          
           esp_https_server_last_error_t *last_error = (esp_tls_last_error_t *) event_data;
            ESP_LOGE(HTTPS_SERVER_TAG, "ERROR NAME = %s, last_tls_err CODE = %d, tls_FLAG= %d", esp_err_to_name(last_error->last_error), last_error->esp_tls_error_code, last_error->esp_tls_flags);
            
            ESP_LOGW(HTTPS_SERVER_TAG, "FREE HEAP: %u", xPortGetFreeHeapSize());
            char buf[128];
            mbedtls_strerror(last_error->esp_tls_error_code, buf, sizeof(buf));
            ESP_LOGW(HTTPS_SERVER_TAG, "mbedtls_strerror : %s", buf);


            break;
           case HTTPS_SERVER_EVENT_START:
            ESP_LOGI(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_START\n");
            break;
           case HTTPS_SERVER_EVENT_ON_CONNECTED:
            ESP_LOGW(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_ON_CONNECTED\n");
            break;
            case HTTPS_SERVER_EVENT_ON_DATA:
            break;
           case HTTPS_SERVER_EVENT_SENT_DATA:
           break;
           case HTTPS_SERVER_EVENT_DISCONNECTED:
            ESP_LOGW(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_DISCONNECTED\n");
            break;
           case HTTPS_SERVER_EVENT_STOP:
            ESP_LOGW(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_STOP\n");
            break;
           default:
            break;
    }


  }else if (event_base == ESP_HTTPS_OTA_EVENT){
        switch (event_id) {
            case ESP_HTTPS_OTA_START:
                ESP_LOGI(EVENT_SERVER_TAG, "OTA started");
                break;
            case ESP_HTTPS_OTA_CONNECTED:
                ESP_LOGI(EVENT_SERVER_TAG, "Connected to server");
                break;
            case ESP_HTTPS_OTA_GET_IMG_DESC:
                ESP_LOGI(EVENT_SERVER_TAG, "Reading Image Description");
                break;
            case ESP_HTTPS_OTA_VERIFY_CHIP_ID:
                ESP_LOGI(EVENT_SERVER_TAG, "Verifying chip id of new image: %d", *(esp_chip_id_t *)event_data);
                break;
            case ESP_HTTPS_OTA_DECRYPT_CB:
                ESP_LOGI(EVENT_SERVER_TAG, "Callback to decrypt function");
                break;
            case ESP_HTTPS_OTA_WRITE_FLASH:
                ESP_LOGD(EVENT_SERVER_TAG, "Writing to flash: %d written", *(int *)event_data);
                break;
            case ESP_HTTPS_OTA_UPDATE_BOOT_PARTITION:
                ESP_LOGI(EVENT_SERVER_TAG, "Boot partition updated. Next Partition: %d", *(esp_partition_subtype_t *)event_data);
                break;
            case ESP_HTTPS_OTA_FINISH:
                ESP_LOGI(EVENT_SERVER_TAG, "OTA finish");
                break;
            case ESP_HTTPS_OTA_ABORT:
                ESP_LOGI(EVENT_SERVER_TAG, "OTA abort");
                break;
              default:
            break;   
        }
   
   
    }else{ 
    }


}
void print_server_cert_info(const unsigned char *cert_pem, size_t cert_len){
	
char err_buf[100];
printf("----- Server Certificate Size :%d bytes \n", cert_len);
 mbedtls_x509_crt cert;
 mbedtls_x509_crt_init(&cert);
 
    int ret = mbedtls_x509_crt_parse(&cert, cert_pem, cert_len);
    if (ret == 0) {
		const size_t buf_size = 3024;
       char *buf = MEMORY_GET(buf_size);
        if (buf == NULL) {
         ESP_LOGE("print_server_cert_info", "Out of memory - Callback execution failed!");
         return;
       }
  
        mbedtls_x509_crt_info((char *) buf, buf_size - 1, "DCN SERVER  ", &cert);
        printf("ESP SEVER Certificate Info:\n%s\n", buf);
        if (buf != NULL) {
         free(buf);
         buf = NULL;
        }
    
    }else{
	
        mbedtls_strerror(ret, err_buf, sizeof(err_buf));
        printf("Failed to parse certificate. Error: %s\n", err_buf);
    }
   
    mbedtls_x509_crt_free(&cert);
}


 void print_peer_cert_info( mbedtls_ssl_context *ssl){
  
  
    const mbedtls_x509_crt *cert;
    #define  buf_size  3024
    
    char *buf = MEMORY_GET(buf_size);
    if (buf == NULL) {
        ESP_LOGE("print_peer_cert_info", "Out of memory - Callback execution failed!");
        return;
    }

    cert = mbedtls_ssl_get_peer_cert(ssl);
    if (cert != NULL) {
        mbedtls_x509_crt_info( buf, buf_size - 1, "PEER CLIENT   ", cert);
        ESP_LOGI("print_peer_cert_info", "Peer certificate info:\n%s", buf);
    } else {
        ESP_LOGW("print_peer_cert_info", "Could not obtain the peer certificate!");
    }

    if (buf != NULL){
         free(buf);
         buf = NULL;
        }
        
        
}

int sockfd = -1;
mbedtls_ssl_context *ssl_ctx = NULL;

void https_server_user_callback(esp_https_server_user_cb_arg_t *user_cb){
 
 if (!user_cb) return;

    ESP_LOGW(" ", "===========================User callback invoked===================!");


  esp_tls_conn_state_t state;
   err = esp_tls_get_conn_state(user_cb->tls, &state);
if (err == ESP_OK){
    switch (state) {
        case ESP_TLS_INIT:
            ESP_LOGI("HTTPS User STATE ", "TLS State: INIT");
            break;
        case ESP_TLS_CONNECTING:
            ESP_LOGI("HTTPS User STATE ", "TLS State: CONNECTING");
            break;
        case ESP_TLS_HANDSHAKE:
            ESP_LOGI("HTTPS User STATE ", "TLS State: HANDSHAKE");
            break;
        case ESP_TLS_DONE:
            ESP_LOGI("HTTPS User STATE ", "TLS State: DONE (Connection Established)");
            break;
        case ESP_TLS_FAIL:
            ESP_LOGI("HTTPS User STATE ", "TLS State: FAIL");
            // Handle failure or retry
            break;
        default:
            ESP_LOGI("HTTPS UserSTATE ", "TLS State: Unknown");
            break;
    }
}else{
    ESP_LOGE("HTTPS UserSTATE ", "Failed to get TLS connection state");
     }


    switch(user_cb->user_cb_state){
		
    case HTTPD_SSL_USER_CB_SESS_CREATE:
           ESP_LOGW("HTTPD_SSL_USER_CB_SESS_CREATE", "SESSION USER CALL BACK Session CREATE ");

            // Logging the socket FD
              ESP_LOGI("HTTPS User callback ", "esp_tls_get_bytes_avail: %d",  esp_tls_get_bytes_avail(user_cb->tls));
            
              
            err = esp_tls_get_conn_sockfd(user_cb->tls, &sockfd);
            if(err != ESP_OK){
                ESP_LOGE("HTTPS User callback ", "Error in obtaining the sockfd from tls context");
                break;
            } ESP_LOGI("HTTPS User callback ", "TLS CREATE Socket FD: %d", sockfd);
            
          
            ssl_ctx = (mbedtls_ssl_context *) esp_tls_get_ssl_context(user_cb->tls);
            if (ssl_ctx) {
                 
                 ESP_LOGI("HTTPS User callback ", "Current Ciphersuite: %s", mbedtls_ssl_get_ciphersuite(ssl_ctx));
                 ESP_LOGI("HTTPS User callback ", "Current Ciphersuite: %d", mbedtls_ssl_get_ciphersuite_id_from_ssl(ssl_ctx));
                 ESP_LOGI("HTTPS User callback ", "ciphersuite_name: %s",   mbedtls_ssl_get_ciphersuite_name(mbedtls_ssl_get_ciphersuite_id_from_ssl(ssl_ctx)));
                 ESP_LOGI("HTTPS User callback ", "TLS version: %s", mbedtls_ssl_get_version( ssl_ctx));
                ESP_LOGI("HTTPS User callback ", "max_in_record_payload: %d", mbedtls_ssl_get_max_in_record_payload(ssl_ctx));
                ESP_LOGI("HTTPS User callback ", "mbedtls_ssl_get_bytes_avail: %d", mbedtls_ssl_get_bytes_avail(ssl_ctx));
                ESP_LOGI("HTTPS User callback ", "mbedtls_ssl_get_user_data_n: %d", mbedtls_ssl_get_user_data_n(ssl_ctx));


                     print_peer_cert_info(ssl_ctx);


   }//SSL
    
    break;
    
    case HTTPD_SSL_USER_CB_SESS_CLOSE:
    
         ESP_LOGW("HTTPD_SSL_USER_CB_SESS_CLOSE", "HTTPD_SSL_USER_CB_SESS_CLOSE At session close");
         
             err = esp_tls_get_conn_sockfd(user_cb->tls, &sockfd);
             if(err == ESP_OK){  
               ESP_LOGI("HTTPS User callback ", "TLS CLOSE Socket FD: %d", sockfd);
             }  
           
             if(ssl_ctx){  mbedtls_ssl_close_notify(ssl_ctx);  }
             
              
            break;
         
        default:
            ESP_LOGE("HTTPS User callback ", "Illegal state!");
            return;
    }
    
   
}


/* ==================== live data (WebSocket) ==================== */
/*
 * CHANGE 2026-12-28: a ticket is needed, and all of this runs in the task of the web server.
 * REASON: everybody could read the live data. The watchdog task sent over a connection that the web server task
 *         used at the same moment. Now it only hands over the text, so the list needs no lock.
 */
static struct {
    int FD;
    AUTH_CONTEXT_t USER;
} LIVE[MAX_WSS_CLIENTS];
static volatile bool LIVE_WAITS;          // one text is on its way to the web server task
static int64_t LIVE_SENT_US;
#define LIVE_LOST_US (30 * 1000000LL) // a text that did not arrive by then was lost, the next one is sent

/* CHANGE 2026-12-29: the values of the connected devices are sent too.
 * REASON: the home page shows them live, and it is the only page with this connection. */
typedef struct {
    char *SYSTEM;
    char *DEVICES; // NULL: not this time
} LIVE_TEXTS_t;
#define LIVE_DEVICES_EVERY_MS 1000
#define LIVE_BYTES_PER_MS 32 // a long list of values is sent less often, so the other pages stay quick

static void LIVE_TEXTS_FREE(LIVE_TEXTS_t *T) {
    if (T != NULL) {
        free(T->SYSTEM);
        free(T->DEVICES);
        free(T);
    }
}

static void remove_ws_client(int sockfd) {
    for (int i = 0; i < ws_client_count; i++) {
        if (LIVE[i].FD == sockfd) {
            LIVE[i] = LIVE[--ws_client_count];
            return;
        }
    }
}

static esp_err_t LIVE_SEND_ONE(httpd_handle_t SERVER, int FD, const char *TEXT) {
    httpd_ws_frame_t F = {.type = HTTPD_WS_TYPE_TEXT, .payload = (uint8_t *)TEXT, .len = strlen(TEXT), .final = true};
    return httpd_ws_send_frame_async(SERVER, FD, &F);
}

/* The user is read again each time: a disabled user or a new password closes the connection. */
static void LIVE_SEND_ALL(void *ARG) {
    LIVE_TEXTS_t *T = ARG;
    for (int i = ws_client_count - 1; i >= 0; i--) {
        int FD = LIVE[i].FD;
        bool OK = USERS_CONTEXT(LIVE[i].USER.USER_ID, LIVE[i].USER.LOGIN_NUMBER, &LIVE[i].USER) &&
                  USER_MAY(&LIVE[i].USER, MODULE_DEVICES, RIGHT_VIEW) && httpd_ws_get_fd_info(server, FD) == HTTPD_WS_CLIENT_WEBSOCKET;
        OK = OK && LIVE_SEND_ONE(server, FD, T->SYSTEM) == ESP_OK;
        if (OK && T->DEVICES != NULL) {
            OK = LIVE_SEND_ONE(server, FD, T->DEVICES) == ESP_OK;
        }
        if (!OK) {
            remove_ws_client(FD);
            httpd_sess_trigger_close(server, FD);
        }
    }
    LIVE_TEXTS_FREE(T);
    LIVE_WAITS = false;
}

/* NULL when it is not time yet. Only the watchdog task comes here. */
static char *LIVE_DEVICES_NOW(void) {
    static int64_t NEXT_MS;
    int64_t NOW_MS = esp_timer_get_time() / 1000;
    if (NOW_MS < NEXT_MS) {
        return NULL;
    }
    char *TEXT = DEVICES_LIVE_TEXT();
    NEXT_MS = NOW_MS + LIVE_DEVICES_EVERY_MS + (TEXT != NULL ? strlen(TEXT) / LIVE_BYTES_PER_MS : 0);
    return TEXT;
}

esp_err_t WEBSOCKET_DATA_SEND(const char *DATA) {
    if (ws_client_count <= 0 || server == NULL || DATA == NULL ||
        (LIVE_WAITS && esp_timer_get_time() - LIVE_SENT_US < LIVE_LOST_US)) {
        return ESP_ERR_INVALID_STATE;
    }
    LIVE_TEXTS_t *T = calloc(1, sizeof(*T));
    if (T == NULL || (T->SYSTEM = strdup(DATA)) == NULL) {
        LIVE_TEXTS_FREE(T);
        return ESP_ERR_NO_MEM;
    }
    T->DEVICES = LIVE_DEVICES_NOW();
    LIVE_WAITS = true;
    LIVE_SENT_US = esp_timer_get_time();
    esp_err_t r = httpd_queue_work(server, LIVE_SEND_ALL, T);
    if (r != ESP_OK) {
        LIVE_WAITS = false;
        LIVE_TEXTS_FREE(T);
    }
    return r;
}

/* The connection was opened. ESP_FAIL closes it. */
static esp_err_t LIVE_OPEN(httpd_req_t *req) {
    char QUERY[64] = "";
    char TICKET[40];
    int FD = httpd_req_to_sockfd(req);
    AUTH_CONTEXT_t U;
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    if (!DCN_API_ORIGIN_OK(req) || !DCN_API_QUERY(QUERY, "TICKET", TICKET, sizeof(TICKET)) || !LIVE_TICKET_USE(TICKET, &U) ||
        !USER_MAY(&U, MODULE_DEVICES, RIGHT_VIEW)) {
        ESP_LOGW("LIVE", "connection refused, no valid ticket");
        return ESP_FAIL;
    }
    if (ws_client_count >= MAX_WSS_CLIENTS) {
        ESP_LOGW("LIVE", "connection refused, already %d", ws_client_count);
        return ESP_FAIL;
    }
    LIVE_WAITS = false;                                   // a text that was lost when the server stopped
    LIVE[ws_client_count].FD = FD;
    LIVE[ws_client_count].USER = U;
    ws_client_count++;
    char *COPY = LIVE_DATA_CONVERT_JSON() == ESP_OK ? LIVE_DATA_Copy() : NULL;
    esp_err_t r = COPY != NULL ? LIVE_SEND_ONE(req->handle, FD, COPY) : ESP_OK;
    free(COPY);
    COPY = r == ESP_OK ? DEVICES_LIVE_TEXT() : NULL;
    if (COPY != NULL) {
        r = LIVE_SEND_ONE(req->handle, FD, COPY);
        free(COPY);
    }
    return r;
}

/* The browser sends nothing that is used, only signs of life. */
static esp_err_t LIVE_READ(httpd_req_t *req) {
    uint8_t B[128];
    httpd_ws_frame_t F = {.payload = B};
    esp_err_t r = httpd_ws_recv_frame(req, &F, 0);
    if (r != ESP_OK || F.len > sizeof(B)) {
        return ESP_FAIL;
    }
    if (F.len > 0) {
        r = httpd_ws_recv_frame(req, &F, sizeof(B));
    }
    if (r == ESP_OK && (F.type == HTTPD_WS_TYPE_PING || F.type == HTTPD_WS_TYPE_CLOSE)) {
        F.type = F.type == HTTPD_WS_TYPE_PING ? HTTPD_WS_TYPE_PONG : F.type;
        F.final = true;
        r = httpd_ws_send_frame(req, &F);
    }
    return r;
}

static esp_err_t LIVE_HANDLER(httpd_req_t *req) {
    /* CHANGE 2026-12-29: only a request with a method can be a plain GET.
     * REASON: the sign that a browser closes was answered with a web page inside the live connection. */
    if (req->method == HTTP_GET &&
        httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) != HTTPD_WS_CLIENT_WEBSOCKET) {
        return DCN_API_HANDLE(req);                       // a plain GET
    }
    return req->method == HTTP_GET ? LIVE_OPEN(req) : LIVE_READ(req);
}

static esp_err_t LIVE_GET(httpd_req_t *req) {
    char *COPY = LIVE_DATA_CONVERT_JSON() == ESP_OK ? LIVE_DATA_Copy() : NULL;
    cJSON *D = COPY != NULL ? cJSON_Parse(COPY) : NULL;
    free(COPY);
    return DCN_API_DATA(req, D);
}

/* Before DCN_API_START, because the first address that fits is taken. */
void LIVE_REGISTER(httpd_handle_t SERVER) {
    static const DCN_ROUTE_t R = {.URI = "/live", .PLACE = "LIVE", .GET = LIVE_GET, .MODULE = MODULE_DEVICES};
    httpd_uri_t U = {
        .uri = DCN_API_BASE "/live",
        .method = HTTP_GET,
        .handler = LIVE_HANDLER,
        .is_websocket = true,
        .handle_ws_control_frames = true,
    };
    DCN_API_REGISTER(&R, 1);
    httpd_register_uri_handler(SERVER, &U);
}

/* ==================== CLIENT_CHECK ==================== */
/* CHANGE 2026-12-29: only clients with a certificate that CLIENT_CA has signed, setting CLIENT_CHECK of /web-server.
 * REASON: Czarai wants a second certificate for the verification of clients.
 * Nobody may be locked out for ever: when no such client connects within CHECK_WAIT_S after the change, the setting goes
 * off again. Once a client was there, this is saved for that CLIENT_CA. */
#define CHECK_WAIT_S 300
#define CHECK_SPACE "WEB_CHECK"
#define CHECK_KEY "PROVEN"
static uint32_t CHECK_CRC; // of the CLIENT_CA in use. 0: no check
static volatile bool CHECK_PROVEN;
static esp_timer_handle_t CHECK_TIMER;

bool WEB_CHECK_ON(void) {
    WEB_SET_t S;
    SETTINGS_GET(SET_WEB, &S);
    return S.CLIENT_CHECK;
}

const char *WEB_CHECK_TEXT(void) {
    return !WEB_CHECK_ON()  ? "OFF"
           : CHECK_CRC == 0 ? "CLIENT_CA IS MISSING, NOBODY IS CHECKED"
           : CHECK_PROVEN   ? "ON"
                            : "WAITING FOR THE FIRST CLIENT WITH A CERTIFICATE";
}

bool WEB_CHECK_OFF(const char *REASON) {
    SETTINGS_RESULT_t R;
    JSON_WHY_t WHY;
    if (!WEB_CHECK_ON()) {
        return false;
    }
    cJSON *O = cJSON_CreateObject();
    cJSON_AddFalseToObject(O, "CLIENT_CHECK");
    esp_err_t r = SETTINGS_CHANGE(SET_WEB, O, &R, &WHY); // the web server starts again with the event of the change
    cJSON_Delete(O);
    ACTIVITY_LOGF(r == ESP_OK ? "CONFIG_CHANGE" : "ERROR", "SYSTEM", "CLIENT_CHECK switched off: %s", REASON);
    return r == ESP_OK;
}

void WEB_CHECK_LATE(void) {
    if (CHECK_CRC != 0 && !CHECK_PROVEN) {
        WEB_CHECK_OFF("no client with a certificate came");
    }
}

static void CHECK_TIME_OVER(void *ARG) {
    (void)ARG;
    esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, WEB_CHECK_TIME_OVER, NULL, 0, 0);
}

/* The text of CLIENT_CA when clients are checked, free() it after the start of the server. */
static char *CHECK_PREPARE(void) {
    uint32_t SAVED_CRC = 0;
    if (CHECK_TIMER != NULL) {
        esp_timer_stop(CHECK_TIMER); // an error only says that it was not running
    }
    char *CA = WEB_CHECK_ON() ? FCC_CERT_LOAD(CERT_CLIENT_CA) : NULL;
    CHECK_CRC = 0;
    CHECK_PROVEN = false;
    if (CA == NULL) {
        return NULL;
    }
    CHECK_CRC = esp_rom_crc32_le(0, (const uint8_t *)CA, strlen(CA)) | 1;
    READ_BLOB_TO_NVS(CHECK_SPACE, CHECK_KEY, &SAVED_CRC, sizeof(SAVED_CRC));
    CHECK_PROVEN = SAVED_CRC == CHECK_CRC;
    ESP_LOGI("WEB_CHECK", "clients need a certificate, %s", CHECK_PROVEN ? "as before" : "first use");
    if (CHECK_PROVEN) {
        return CA;
    }
    const esp_timer_create_args_t A = {.callback = CHECK_TIME_OVER, .name = "WEB_CHECK"};
    bool OK = CHECK_TIMER != NULL || esp_timer_create(&A, &CHECK_TIMER) == ESP_OK;
    if (!OK || esp_timer_start_once(CHECK_TIMER, CHECK_WAIT_S * 1000000ULL) != ESP_OK) {
        ESP_LOGE("WEB_CHECK", "no timer, so no check");
        free(CA);
        CHECK_CRC = 0;
        return NULL;
    }
    return CA;
}

/* A connection is there, so its certificate was good. */
static void CHECK_CLIENT_CAME(void) {
    if (CHECK_CRC == 0 || CHECK_PROVEN) {
        return;
    }
    CHECK_PROVEN = true;
    esp_timer_stop(CHECK_TIMER);
    STORE_BLOB_TO_NVS(CHECK_SPACE, CHECK_KEY, &CHECK_CRC, sizeof(CHECK_CRC));
    ACTIVITY_LOG("CONFIG_CHANGE", "SYSTEM", "CLIENT_CHECK: the first client with a certificate connected");
}

void WEB_SERVER_AGAIN(void) {
    if (server == NULL) {
        return; // it starts with the new values
    }
    if (esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, WEB_CERT_CHANGED, NULL, 0, 0) != ESP_OK) {
        ESP_LOGE("WEB_SERVER", "the new settings are used after the next restart");
    }
}

esp_err_t http_socket_open_fd(httpd_handle_t hd, int sockfd){

  CHECK_CLIENT_CAME();


  if(HTTP_SERVER_DEBUG){

   struct sockaddr_in6 client_addr;
   socklen_t addr_len = sizeof(client_addr);
   char ip_str[INET6_ADDRSTRLEN]; 
   getpeername(sockfd, (struct sockaddr *)&client_addr, &addr_len);
   inet_ntop(AF_INET6, &client_addr.sin6_addr, ip_str, sizeof(ip_str));
  
    
    ESP_LOGW("wss_close_fd", "======== OPEN Client SOCKET ID:  %d ||  Client  IP: %s ========", sockfd , ip_str);
  
  
   }

 
   int clients[10]; // max 10 clients
   size_t client_count = 10;


    esp_err_t ret = httpd_get_client_list( hd , &client_count, clients);
    if(ret == ESP_OK){
    for (int i = 0; i < client_count; i++){
    if(HTTP_SERVER_DEBUG){ ESP_LOGI("wss_open_fd","ACTIVE CLIENT : [%d]|  FD: %d | CLIENT TOT : %d  ",i + 1 ,clients[i],client_count); }
    }
    
  }else{
    ESP_LOGE("wss_open_fd", "Failed to get client list\n");
       }
   
  if(httpd_ws_get_fd_info(hd, sockfd) == HTTPD_WS_CLIENT_WEBSOCKET){ 
    if(HTTP_SERVER_DEBUG){ ESP_LOGI("wss_open_fd", "Active client (fd=%d) -> WEBSOCKET CONNECTION", sockfd); }
  }else if(httpd_ws_get_fd_info(hd, sockfd) == HTTPD_WS_CLIENT_HTTP){
	  if(HTTP_SERVER_DEBUG){ ESP_LOGI("wss_open_fd", "Active client (fd=%d) ==TYPE [%d] -> HTTP CONNECTION", sockfd,httpd_ws_get_fd_info(hd, sockfd)); }
 }
    
    return   ESP_OK;

}

void http_socket_close_fd(httpd_handle_t hd, int sockfd){

  if(HTTP_SERVER_DEBUG){ 
    
    char ip_str[INET6_ADDRSTRLEN]; 
    struct sockaddr_in6 client_addr;
    socklen_t addr_len = sizeof(client_addr);
    getpeername(sockfd, (struct sockaddr *)&client_addr, &addr_len);
  inet_ntop(AF_INET6, &client_addr.sin6_addr, ip_str, sizeof(ip_str));
   
ESP_LOGW("wss_close_fd", "======== CLOSE Client SOCKET ID:  %d ||  Client  IP: %s ========", sockfd , ip_str);


   int clients[10]; // max 10 clients
   size_t client_count = 10;

    esp_err_t ret = httpd_get_client_list( hd , &client_count, clients);
    if(ret == ESP_OK){
    for (int i = 0; i < client_count; i++){
    if(HTTP_SERVER_DEBUG){  ESP_LOGI("wss_close_fd","ACTIVE CLIENT : [%d]|  FD: %d | CLIENT TOT : %d  ",i + 1 ,clients[i],client_count); }
       }
    }else{
    ESP_LOGE("wss_close_fd", "Failed to get client list\n");
         }
       
    }


     if(HTTP_SERVER_DEBUG){ HEAP_STACK_MEMORY_PRINT("======HEAP BEFORE close(sockfd)=================");  }
   
    remove_ws_client(sockfd);     
   close(sockfd);     
    
    if(HTTP_SERVER_DEBUG){  HEAP_STACK_MEMORY_PRINT("======HEAP AFTER close(sockfd)================="); }


}	


static uint16_t REDIRECT_TO = 443; // HTTPS_PORT

esp_err_t redirect_get_handler(httpd_req_t *req){
	
    ESP_LOGW("redirect_get_handler", "========================================redirect_get_handler URI=====================");
    char host[64];
    const size_t location_size = sizeof(host) + strlen(req->uri) + 16;
    int location_len = -1;
    char *location = MEMORY_GET(location_size);
    if (location == NULL){
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Insufficient memory");
    }
    
    ESP_LOGI("redirect_get_handler", "URL URI: %s", req->uri);
    ESP_LOGI("redirect_get_handler", "URLREQUEST CONNTENT LEN: %d", req->content_len);
    ESP_LOGI("redirect_get_handler", "URL METHOD: %d", req->method);
   
    // Get "Host" header from HTTP request
    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) == ESP_OK){
		
        ESP_LOGI("redirect_get_handler", "REQUEST HOST: %s", host);
        /* CHANGE 2026-12-29: the port of the request is cut off, and the own one added.
         * REASON: both ports are settings now. */
        host[strcspn(host, ":")] = '\0';
        location_len = snprintf(location, location_size, "https://%s:%u%s", host, (unsigned)REDIRECT_TO, req->uri);
   
    }else{

        // Fallback if Host header not found
        location_len = snprintf(location, location_size, "https://%s:%u%s", NVS_STORAGE.DCN_IP_ADDRESS, (unsigned)REDIRECT_TO, req->uri);
        
       
    }
    
    if (location_len < 0 || (size_t)location_len >= location_size){
        free(location);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Address too long");
    }

    ESP_LOGE("redirect_get_handler", "Redirecting REQUEST DERIVE LOCATION : %s", location);
     
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", location);
    httpd_resp_send(req, NULL, 0);  // No body
    free(location);                 // the header text must live until the reply is sent
  
  // CLOSE SESSION
   // httpd_sess_trigger_close(req->handle,sockfd); BECAUSE IT WILL CLOSE THE SOCKET BEFORE SENDING THE RESPONSE, SO WE CANNOT CLOSE THE SOCKET HERE.
   // Closing the HTTP connection after redirecting is not necessarily incorrect, but it can cause additional connection creation when the browser follows the redirect.
    return ESP_OK;
    
}

esp_err_t start_http_redirect_server(uint16_t PORT){
	
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = PORT;
    config.uri_match_fn = httpd_uri_match_wildcard; // for the address /* below
    config.task_priority  = tskIDLE_PRIORITY + 2;
    config.stack_size = 4 * 1024; // 
    config.keep_alive_enable = true;      // Enable keep-alive
    config.keep_alive_idle =     5;         // Idle time before sending keep-alive packets
    config.keep_alive_interval = 2;      // Send keep-alive every 5 seconds
    config.keep_alive_count =    3;         // Retry 3 times before closing connection
    config.recv_wait_timeout =   5;        // Lower if ESP32 gets slow
    config.send_wait_timeout =   5;        // Prevent long waits
    config.max_open_sockets   =  2;
    config.lru_purge_enable = true;
    config.core_id  = 0;

    if (httpd_start(&HTTP_server, &config) == ESP_OK){
	
		  esp_event_handler_register(ESP_HTTP_SERVER_EVENT,ESP_EVENT_ANY_ID  ,http_server_event_handler, NULL);
      
        httpd_uri_t redirect_uri = {
            .uri      = "/*",  // Wildcard for all URIs
            .method   = HTTP_GET,
            .handler  = redirect_get_handler,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(HTTP_server, &redirect_uri);
      
        return ESP_OK;
    }
    return ESP_FAIL;
}


void http_server_task(void *arg){
	

 if(HTTP_SERVER_DEBUG){
   printf("-----------------DCN EPS32 SERVER SSL CERTIFICATE----------------\n");
   if (DEVICE_WEB_CERT()) print_server_cert_info((const unsigned char *)DEVICE_WEB_CERT(), strlen(DEVICE_WEB_CERT()) + 1);
   }


    httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();
    WEB_SET_t SET;
    SETTINGS_GET(SET_WEB, &SET);
    REDIRECT_TO = SET.HTTPS_PORT;
   
   
    /* CHANGE 2026-12-28: certificate and key of this device from NVS.
     * REASON: the key was linked into the program and the same in all devices. */
    const char *CERT = DEVICE_WEB_CERT();
    const char *KEY = DEVICE_WEB_KEY();
    if (CERT == NULL || KEY == NULL){
        ESP_LOGE("http_server_task", "no web certificate, the web server does not start");
        vTaskDelete(NULL);
        return;
    }
    conf.servercert = (const uint8_t *)CERT;
    conf.servercert_len = strlen(CERT) + 1;
    conf.prvtkey_pem = (const uint8_t *)KEY;
    conf.prvtkey_len = strlen(KEY) + 1;
    char *CLIENT_CA = CHECK_PREPARE();
    if (CLIENT_CA != NULL) {
        conf.cacert_pem = (const uint8_t *)CLIENT_CA;
        conf.cacert_len = strlen(CLIENT_CA) + 1;
    }


    conf.httpd.keep_alive_enable = SET.KEEP_ALIVE;
    conf.httpd.keep_alive_idle = SET.KEEP_ALIVE_S; // a client that is silent this long is asked
    conf.httpd.keep_alive_interval = 10;         // Send keep-alive every 5 seconds
    conf.httpd.keep_alive_count =    3;         // Retry 3 times before closing connection
    /* CHANGE 2026-12-29: 10 s in place of 30 s.
     * REASON: a client that stops in the middle of a request blocked the web server for all others for 30 s. */
    conf.httpd.recv_wait_timeout = SET.WAIT_S;
    conf.httpd.send_wait_timeout = SET.WAIT_S;         //  Prevent long waits
             
    conf.httpd.lru_purge_enable = true;  // Enable LRU purging of idle connections


    conf.httpd.max_uri_handlers = 24;
    conf.httpd.uri_match_fn = httpd_uri_match_wildcard;   // for /api/v1/*
    conf.httpd.max_resp_headers = 30;
    conf.httpd.task_priority  = tskIDLE_PRIORITY + 3;
  
    conf.httpd.core_id  = 0;
    conf.httpd.open_fn =  http_socket_open_fd;
    conf.httpd.close_fn = http_socket_close_fd;
    conf.session_tickets = false;
        conf.port_secure = SET.HTTPS_PORT;
    conf.transport_mode  = HTTPD_SSL_TRANSPORT_SECURE;


  if(conf.transport_mode  == HTTPD_SSL_TRANSPORT_SECURE){ 

	 conf.httpd.max_open_sockets =    MAX_HTTPS_OPEN_SOCKETS;
     conf.httpd.backlog_conn      =   5;
       conf.httpd.stack_size =   HTTPS_STACK_SIZE * 1024; 
     
	
	}else{
		
    conf.httpd.max_open_sockets =  MAX_HTTP_OPEN_SOCKETS; 
    conf.httpd.backlog_conn      = 5;
    conf.httpd.stack_size =   HTTP_STACK_SIZE * 1024; 
   
    err = ESP_OK;
     }  
      HEAP_STACK_MEMORY_PRINT("before starting httpd_ssl_start");
    if(err == ESP_OK && httpd_ssl_start(&server, &conf) == ESP_OK){
   
    if(conf.transport_mode  == HTTPD_SSL_TRANSPORT_SECURE){ 
	 esp_event_handler_register(ESP_HTTPS_SERVER_EVENT, ESP_EVENT_ANY_ID, &http_server_event_handler, NULL);
   }else{ 
	 esp_event_handler_register(ESP_HTTP_SERVER_EVENT, ESP_EVENT_ANY_ID, &http_server_event_handler, NULL);
	 }

    HEAP_STACK_MEMORY_PRINT("after starting httpd_ssl_start");


    if (SET.HTTP_REDIRECT && start_http_redirect_server(SET.HTTP_PORT) != ESP_OK) {
        ESP_LOGE("HTTP SERVER", "port %u does not send browsers to HTTPS", (unsigned)SET.HTTP_PORT);
    }

    WEB_FILES_REGISTER(server);
      API_http_server_task();


    ////////////// //////////////UI end point /////////////////////////////////////////////////////////


       }else{
         ESP_LOGE("HTTP SERVER", "Failed to start server");
         server = NULL;
        
             }

    free(CLIENT_CA); // the server has its own copy
    vTaskDelete(NULL);  // Delete the task once server starts
  
  
 }


esp_err_t stop_webserver(httpd_handle_t server){
	
      if( HTTP_server != NULL){
		 err =  httpd_stop(HTTP_server);
		if (err == ESP_OK) {
			 HTTP_server = NULL;  
          }
		}
		
	esp_event_handler_unregister(ESP_HTTP_SERVER_EVENT, ESP_EVENT_ANY_ID, &http_server_event_handler);
 
  return httpd_ssl_stop(server);
    
}

void STOP_START_HTTP_SERVER(httpd_handle_t *server, bool STOP_SERVER, bool RESTART_SERVER){
   
    
    if (STOP_SERVER && *server != NULL ){
        ESP_LOGW("HTTP SERVER", "HTTP SERVER STOPPING......."); 
		err = stop_webserver(*server); 
        if (err == ESP_OK) {
			 *server = NULL; 
		  ESP_LOGW("HTTP SERVER", "HTTP SERVER STOPPED"); 
         }
       
    }

    if(RESTART_SERVER && *server == NULL){
        ESP_LOGW("HTTP SERVER", "HTTP SERVER STARTING...");
          vTaskDelay(100 / portTICK_PERIOD_MS);
          if(xTaskCreatePinnedToCore(http_server_task, "http_server_task", 6144, NULL, tskIDLE_PRIORITY + 4, NULL, 0)!= pdPASS) {   // CHANGED: was 3*1024, with about 450 bytes left before all pages were registered
          ESP_LOGE("HTTP SERVER ", "Failed to create http_server  task HTTP SERVER  FAILED TO START");

        }else{
            ESP_LOGW("HTTP SERVER", "HTTP SERVER STARTED");
           }
     
    }
    
}


 void HTTP_disconnect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data){
 
    httpd_handle_t* server = (httpd_handle_t*) arg;
    if (*server != NULL){
        ESP_LOGI("HTTP disconnect_handler", "Stopping webserver");
        err = stop_webserver(*server); 
        if (err == ESP_OK){
			 *server = NULL;  
			 ESP_LOGW("HTTP disconnect_handler", "HTTP SERVER STOPPED");
         }
     }

}

 void HTTP_connect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data){
	
	ESP_LOGW("HTTP connect_handler", "HTTP_connect_handler");
    vTaskDelay(50 / portTICK_PERIOD_MS);
    httpd_handle_t* server = (httpd_handle_t*) arg;
    if(*server == NULL){
         ESP_LOGW("HTTP connect_handler", "HTTP SERVER STARTING...");
   
          if(xTaskCreatePinnedToCore(http_server_task, "http_server_task", 6144, NULL, tskIDLE_PRIORITY + 4, NULL, 0)!= pdPASS){   // CHANGED: was 3192, with about 450 bytes left before all pages were registered
          ESP_LOGE("HTTP connect_handler ", "Failed to create http_server  task HTTP SERVER  FAILED TO START");

        }else{
            ESP_LOGW("HTTP connect_handler", "HTTP SERVER STARTED");
             }
    }
    
}


//CHANGE-MOHIT
void FREE_HTTP_CLIENT_RESPONSE(void)
{
    if (http_res != NULL) {
        if (http_res->response != NULL) {
            free(http_res->response);
            http_res->response = NULL;
        }
        free(http_res);
        http_res = NULL;
    }
    HTTP_CLIENT_RESPOND_DATA_FLAG = false;
}