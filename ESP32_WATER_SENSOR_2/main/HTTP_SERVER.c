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
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_log.h>
#include <esp_err.h>
//esp_err_t err;
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "HTTP_SERVER.h"
#include "GLOBAL_VARIABLE.h"
#include "CUSTUM_EVENT.h"
//#include <WIFI_CONFIGURATION.h>
#include <CUSTUM_NVS_CONFIGURATION.h>
#include "mbedtls/base64.h"
#include "esp_event.h"
#include "cJSON.h"

#define HTTP_SERVER_TAG "HTTP_SERVER"
#define CONFIG_EXAMPLE_BASIC_AUTH 1
//#include "http_parser.h"
//#include "keep_alive.h"
//#include "esp_crt_bundle.h"
///TLS_CRYPTO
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


/*typedef struct {
	
    char *response;
    int   response_len;
    int   buffer_size;
    
} http_response_t;*/


 HTTP_RESPONSE_STRUCT *http_res = NULL; // Make it persistent

httpd_handle_t server = NULL;
httpd_handle_t HTTP_server = NULL;
bool HTTP_CLIENT_RESPOND_DATA_FLAG =  false;
char *HTTP_POST_CONTENT = NULL;



static int ws_clients_fd[MAX_WSS_CLIENTS];
int ws_client_count = 0;

httpd_ws_frame_t ws_pkt;
static void add_ws_client(int sockfd);
static void remove_ws_client(int sockfd);



void   REQUEST_HEADER( httpd_req_t *req);
void   STOP_START_HTTP_SERVER(httpd_handle_t *server, bool STOP_SERVER, bool RESTART_SERVER);

void HTTP_disconnect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
void HTTP_connect_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);

char * http_auth_basic(const char *username, const char *password);
esp_err_t   serve_file(httpd_req_t *req, const char *path, const char *type, bool COMPRESS_GZIP);

int         PERFORM_HTTP_REQUEST(uint8_t HTTP_REQUEST_MAX_RETRIES,const char *url,  esp_http_client_method_t http_method , const char *post_data, const char * content_type, const char **headers, int num_headers);
esp_err_t   FETCH_HTTP_POST_CONTENT(httpd_req_t *req, char **content_out);

void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG);
void print_server_cert_info(const unsigned char *cert_pem, size_t cert_len);
void print_peer_cert_info( mbedtls_ssl_context *ssl);

esp_err_t  WEBSOCKET_TASK(httpd_req_t *req);
esp_err_t WEBSOCKET_DATA_SEND( const char *DATA);

esp_err_t cors_handle(httpd_req_t *req);
esp_err_t serve_INDEX_html(httpd_req_t *req) ;
void INIT_SPIFFS();



/*
typedef enum 
    HTTPD_WS_TYPE_CONTINUE   = 0x0,
    HTTPD_WS_TYPE_TEXT       = 0x1,
    HTTPD_WS_TYPE_BINARY     = 0x2,
    HTTPD_WS_TYPE_CLOSE      = 0x8,
    HTTPD_WS_TYPE_PING       = 0x9,
    HTTPD_WS_TYPE_PONG       = 0xA
 httpd_ws_type_t;

    HTTPD_WS_CLIENT_INVALID        = 0x0,
    HTTPD_WS_CLIENT_HTTP           = 0x1,
    HTTPD_WS_CLIENT_WEBSOCKET      = 0x2,
 httpd_ws_client_info_t;

*/

/* #define HTTPD_200      "200 OK"                     !< HTTP Response 200 
#define HTTPD_204      "204 No Content"             !< HTTP Response 204 
#define HTTPD_207      "207 Multi-Status"           !< HTTP Response 207 
#define HTTPD_400      "400 Bad Request"            !< HTTP Response 400 
#define HTTPD_404      "404 Not Found"              !< HTTP Response 404 
#define HTTPD_408      "408 Request Timeout"        !< HTTP Response 408 
#define HTTPD_500      "500 Internal Server Error"  !< HTTP Response 500 

#define HTTPD_TYPE_JSON   "application/json"            //!< HTTP Content type JSON 
#define HTTPD_TYPE_TEXT   "text/html"                   //!< HTTP Content type text/HTML 
#define HTTPD_TYPE_OCTET  "application/octet-stream"    //!< HTTP Content type octext-stream */

//httpd_resp_send_408(httpd_req_t *r)  == httpd_resp_send_err(r, HTTPD_408_REQ_TIMEOUT, NULL);
// httpd_resp_send_500(httpd_req_t *r )= httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, NULL);
//httpd_resp_send_404(httpd_req_t *r) == httpd_resp_send_err(r, HTTPD_404_NOT_FOUND, NULL);

/*
typedef enum {
	
    HTTP_METHOD_GET,     // GET request (retrieve data)
    HTTP_METHOD_POST,    // POST request (send data)
    HTTP_METHOD_PUT,     // PUT request (update data)
    HTTP_METHOD_PATCH,   // PATCH request (partially update data)
    HTTP_METHOD_DELETE,  // DELETE request (delete data)
    HTTP_METHOD_HEAD,    // HEAD request (retrieve headers only)
    HTTP_METHOD_NOTIFY,  // NOTIFY (used in event-based systems)
    HTTP_METHOD_SUBSCRIBE,  // SUBSCRIBE (for event-based updates)
    HTTP_METHOD_UNSUBSCRIBE,  // UNSUBSCRIBE (stop receiving events)
    HTTP_METHOD_OPTIONS, // OPTIONS request (query server capabilities)
    HTTP_METHOD_COPY,    // COPY request (not commonly used)
    HTTP_METHOD_MOVE,    // MOVE request (not commonly used)
    HTTP_METHOD_LOCK,    // LOCK request (for WebDAV)
    HTTP_METHOD_UNLOCK,  // UNLOCK request (for WebDAV)
    HTTP_METHOD_PROPFIND, // PROPFIND (WebDAV method)
    HTTP_METHOD_PROPPATCH,// PROPPATCH (WebDAV method)
    HTTP_METHOD_MKCOL,   // MKCOL (make collection in WebDAV)
    HTTP_METHOD_MAX      // Maximum enum value (internal use)
    
} esp_http_client_method_t;*/

      // req->content_len
	  // req->uri
	   //req->method
	   //req->handle
	 // req->user_ctx

esp_err_t serve_file(httpd_req_t *req, const char *path, const char *type, bool COMPRESS_GZIP){
	
	//struct sockaddr_in6 client_addr;
    //socklen_t addr_len = sizeof(client_addr);
    int sockfd = httpd_req_to_sockfd(req);
   // getpeername(sockfd, (struct sockaddr *)&client_addr, &addr_len);

  // char ip_str[INET6_ADDRSTRLEN];
  // inet_ntop(AF_INET6, &client_addr.sin6_addr, ip_str, sizeof(ip_str));
  // ESP_LOGI("SERVE_FILE", "REQUEST Client sock Id: %d", sockfd);
  // ESP_LOGI("SERVE_FILE", "REQUEST Client IP: %s", ip_str);

  

   ESP_LOGI("serve_file","Request: URI=%s, fd=%d, method=%d",req->uri, sockfd, req->method);
    
   uint8_t retry_count = 0;
    file_restart:
    
    if (retry_count >= SPIFF_MAX_NVS_OPEN_READ_RETRIES){
         ESP_LOGE("SERVE HTTP FILE"," Max retries reached. Aborting operation");
          //SETTING_TRANSMISSION_STATUS_FLAG = true;
          //MQTT_REPORT_TASK_FLAG = true;
          return ESP_FAIL;
    }
   // Uses "rb" to read files in binary mode, which is appropriate for both compressed and uncompressed files.
   FILE *file = fopen(path, "rb");
    if (file == NULL) {
        ESP_LOGE("SERVE_FILE", "Failed to open file: %s", path);
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File not found");
        retry_count++;
        vTaskDelay(200/ portTICK_PERIOD_MS);
        goto file_restart;
           
    }
    
  retry_count =0;
    restart:
    
    if (retry_count >= SPIFF_MAX_NVS_OPEN_READ_RETRIES){
		
         ESP_LOGE("SERVE HTTP FILE"," Max retries reached. Aborting operation.\n");
           if(file) { fclose(file); file = NULL; }
         return ESP_FAIL;
    }


        // if (buffer != NULL) {free(buffer); buffer = NULL;
        //  vTaskDelay(200/ portTICK_PERIOD_MS);
        // }
   
       HEAP_STACK_MEMORY_PRINT("serve_file before allocation");
       char * buffer = malloc(FILE_BUFFER_SIZE);
        if (buffer == NULL){
			ESP_LOGE("SERVE_FILE", "Failed to allocate memory for file buffer");
          // if(file) { fclose(file); file = NULL; }
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Memory allocation failed");
            retry_count++;
            vTaskDelay(200/ portTICK_PERIOD_MS);
            goto restart;
           
        }
           memset(buffer,0,FILE_BUFFER_SIZE);
         HEAP_STACK_MEMORY_PRINT("serve_file after allocation");
       
            httpd_resp_set_type(req, type); //Set the response content type (e.g., text/html, application/json, etc.)
            httpd_resp_set_hdr(req, "Transfer-Encoding", "chunked");
            httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
            httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
            httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
            httpd_resp_set_hdr(req, "Connection", "keep-alive");
            httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
            httpd_resp_set_hdr(req, "Pragma", "no-cache");
            httpd_resp_set_hdr(req, "Expires", "0"); 

       if (COMPRESS_GZIP){
		  httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
      
       }else{

		    // fseek(file, 0, SEEK_END);
            // size_t file_size = ftell(file);
            // rewind(file);
            // char content_len_str[16];
            // snprintf(content_len_str, sizeof(content_len_str), "%zu", file_size);
            // httpd_resp_set_hdr(req, "Content-Length", content_len_str);
            
            }
      
      
    size_t len = 0;
    while (file && (len = fread(buffer, 1, FILE_BUFFER_SIZE, file)) > 0){ 
		
        if(httpd_resp_send_chunk(req, buffer, len) != ESP_OK){
            ESP_LOGE("SERVE_FILE", "Error sending file chunk");
            httpd_resp_send_404(req);
            httpd_resp_sendstr_chunk(req, NULL);  // End response
             if(file) { fclose(file); file = NULL; }
             if(buffer !=NULL){free(buffer); buffer = NULL; }
            return ESP_FAIL;
        }
        
      memset(buffer,0,FILE_BUFFER_SIZE);
    }
    
    if (ferror(file)) {
        ESP_LOGE("SERVE_FILE", "File read error");
        //ret = ESP_FAIL;
    }
    httpd_resp_sendstr_chunk(req, NULL);  // End the HTTP response
   // ESP_LOGI("SERVE_FILE", "File %s served successfully", path);

    if(file) { fclose(file); file = NULL; }
    if(buffer !=NULL){free(buffer); buffer = NULL; }
    
   
    HEAP_STACK_MEMORY_PRINT("serve_file after allocation and free");
    return ESP_OK;
}


esp_err_t SERVE_SERIAL_NUMBER_WIFI_CRENDENTIALS_CONFIGURATION_PAGE_HANDLER(httpd_req_t *req){

 ESP_LOGI("SERVE HTTP FILE handler"," SERVE_SERIAL_NUMBER_WIFI_CRENDENTIALS_CONFIGURATION_PAGE_HANDLER .\n");
    
	if(strlen(NVS_STORAGE.SERIAL_NUMBER_STRING)  < 12 || strcmp(NVS_STORAGE.SERIAL_NUMBER_STRING,"NOT_CONFIGUARED") == 0){
		
	    serve_file(req, "/storage/SERIAL_NUMBER.html", "text/html",false);
	
	}else{
		
	    if(COMPRESS_GZIP_FILE){
	   
	    // serve_file(req, "/storage/index.html.gz", "text/html",false);
		serve_file(req, "/storage/index.html", "text/html",false);
        
        }else{
			
         serve_file(req, "/storage/index.html", "text/html",false);
        }
        
        }
	    
	    
	return ESP_OK;
}

esp_err_t serve_WIFI_CONFIG_html(httpd_req_t *req){
	
	
     if(strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) >= 12 && strcmp(NVS_STORAGE.SERIAL_NUMBER_STRING,"NOT_CONFIGUARED")!=0){
		 
	  serve_file(req, "/storage/WIFI_CREDENTIALS.html", "text/html",false);
      }
      
  	return ESP_OK;
  	
}




esp_err_t serve_INDEX_html(httpd_req_t *req) {
	
	ESP_LOGI("SERVE HTTP FILE handler"," serve_INDEX_html\n");
	
      if(strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) >= 12 && strcmp(NVS_STORAGE.SERIAL_NUMBER_STRING,"NOT_CONFIGUARED")!=0){
	
      if(COMPRESS_GZIP_FILE){
		//serve_file(req, "/storage/index.html.gz", "text/html",true);
         serve_file(req, "/storage/index.html", "text/html",false);
       }else{
		  serve_file(req, "/storage/index.html", "text/html",false);
       }
 
      }
      
  	return ESP_OK;
}

esp_err_t serve_css(httpd_req_t *req){
	
	ESP_LOGI("SERVE HTTP FILE handler"," serve_css\n");
	
	 if (COMPRESS_GZIP_FILE){
		  serve_file(req, "/storage/styles.gz", "text/css",true);
     }else{
         serve_file(req, "/storage/styles.css", "text/css",false);
          }

	return ESP_OK;
}

esp_err_t serve_js(httpd_req_t *req) {
	
		ESP_LOGI("SERVE HTTP FILE handler"," serve_js\n");

	 if(COMPRESS_GZIP_FILE){
		 serve_file(req, "/storage/scripts.gz", "application/javascript",true);
     }else{
		serve_file(req, "/storage/scripts.js", "application/javascript",false);
          }


	return ESP_OK;
}

esp_err_t serve_svg(httpd_req_t *req, const char *path){
	
	return serve_file(req, path, "image/svg+xml",false);
}

esp_err_t serve_react_svg(httpd_req_t *req){

	return serve_svg(req, "/storage/react.svg");
	
}

esp_err_t serve_vite_svg(httpd_req_t *req) {

    return serve_svg(req, "/storage/vite.svg");
}


esp_err_t SVG_LOGO_handle(httpd_req_t *req) {


	//REQUEST_HEADER(req);
    return serve_file(req, "/storage/SENSEWELL_LOGO.svg","image/svg+xml",false);
}

esp_err_t JPG_LOGO_handle(httpd_req_t *req) {


    return serve_file(req, "/storage/SENSEWELL_LOGO.jpg","image/jpg",false);
}
esp_err_t PNG_LOGO_handle(httpd_req_t *req) {


    return serve_file(req, "/storage/GWSSB_LOGO.png","image/png",false);
}


esp_err_t TICK_logo_handle(httpd_req_t *req) {


    return serve_file(req, "/storage/tick.png","image/png",false);
}

esp_err_t file_icon_logo_handle(httpd_req_t *req) {

    return serve_file(req, "/storage/fileIcon.png","image/png",false);
}

esp_err_t folder_icon_logo_handle(httpd_req_t *req) {

    return serve_file(req, "/storage/folder.png","image/png",false);
}

esp_err_t ERROR_logo_handle(httpd_req_t *req) {

    return serve_file(req, "/storage/error.png","image/png",false);
}

esp_err_t favicon_get_handler(httpd_req_t *req) {

 return serve_file(req, "/storage/favicon.ico","image/x-icon",false);
 
}


//#define  CONFIG_EXAMPLE_SPIFFS_CHECK_ON_START

void INIT_SPIFFS(){
	
	
    esp_vfs_spiffs_conf_t config = {

        .base_path = "/storage",
        .partition_label = NULL,
        .max_files = 20,
        .format_if_mount_failed = false
        
    };

    esp_err_t err =  esp_vfs_spiffs_register(&config);
    if(err != ESP_OK) {
            if (err == ESP_FAIL) {
                ESP_LOGE("SPIFFS", "Failed to mount or format filesystem");
            } else if (err == ESP_ERR_NOT_FOUND) {
                ESP_LOGE("SPIFFS", "Failed to find SPIFFS partition");
            } else {
                ESP_LOGE("SPIFFS", "Failed to initialize SPIFFS (%s)", esp_err_to_name(err));
            }

        }



#ifdef CONFIG_EXAMPLE_SPIFFS_CHECK_ON_START

    ESP_LOGI("SPIFFS", "Performing SPIFFS_check().");
    err = esp_spiffs_check(NULL);
    if (err != ESP_OK) {
        ESP_LOGE("SPIFFS", "SPIFFS_check() failed (%s)", esp_err_to_name(err));
        return;
    } else {
        ESP_LOGI("SPIFFS", "SPIFFS_check() successful");
    }
    
#endif
    if(HTTP_SERVER_DEBUG){
    
        size_t total = 0, used = 0;
        err = esp_spiffs_info(NULL, &total, &used);
       if (err != ESP_OK){
			
            ESP_LOGE("SPIFFS", "Failed to get SPIFFS partition information (%s)", esp_err_to_name(err));
            esp_spiffs_format(NULL);
            
        }else {
             ESP_LOGI("SPIFFS","SPIFFS = Partition size: total:   %d/%d \n", used,total);
               }

       if (used > total){
		   
            ESP_LOGI("SPIFFS", "Number of used bytes cannot be larger than total. Performing SPIFFS_check().\n");
            err = esp_spiffs_check(NULL);

        if (err != ESP_OK){
			
                ESP_LOGE("SPIFFS", "SPIFFS_check() failed (%s)", esp_err_to_name(err));
                  return;
              } else {
                  ESP_LOGI("SPIFFS", "SPIFFS_check() successful\n");
              }
          }
    }
/*

	     FILE* f;

	     f= fopen("/storage/WIFI_CREDENTIALS.html","r");
	       if(f == NULL)
	        {
	            //printf("WIFI_CRENDENTIALS_CONFIGURATION File Not Found \n");
	        }else{
	               //printf("WIFI_CRENDENTIALS_CONFIGURATION  File Found \n ");
	          }

	    fclose(f);

        f= fopen("/storage/SERIAL_NUMBER.html","r");
        if(f == NULL)
                 {
                      //printf("SERIAL_NUMBER.html File Not Found \n");
                   }else
                   {
                        //printf("SERIAL_NUMBER_CONFIGURATION.html  File Found \n ");
                   }

         fclose(f);

        f= fopen("/storage/index.html","r");
        if(f == NULL)
           {
              //printf("Index File Not Found \n");
           }else
           {
                //printf("Index.html File Found\n ");
           }

           fclose(f);



           f = fopen("/storage/style.css","r");
           if(f == NULL)
              {
                   //printf("style.css File Not Found \n");
              }
           else
           {
              //printf("style.css File Found *****\n ");
            }
            fclose(f);


             f = fopen("/storage/SENSEWELL_LOGO.jpg","r");
             if(f == NULL)
              {
               //printf("SENSEWELL_LOGO.jpg Not Found \n");
              }else
              {
               //printf("SENSEWELL_LOGO jpg File Found \n ");
              }
              fclose(f);


              f = fopen("/storage/script.js","r");
              if(f == NULL)
              {
               //printf("script JS File Not Found \n");
              }
              else
              {
               //printf("script JS File Found *****\n ");
              }


              f = fopen("/storage/FILETEXT.txt","r");
              if(f == NULL)
              {
               //printf("FILETEST. Not Found \n");
              }
              else
              {
               //printf("FILETEST.File Found \n ");
              }
              fclose(f);*/




}

 

esp_err_t cors_handle(httpd_req_t *req){


          httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
          httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
          httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

         httpd_resp_send(req, NULL, 0); // No content response

   return ESP_OK;
}






typedef struct {
    char*     username;
    char*     password;
} basic_auth_info_t;



// esp_err_t PARSE_BASIC_AUTH(const char *auth_header, char *username,size_t username_size, char *password,size_t password_size) {
	
//     if(!auth_header || !username || !password){
// 		return ESP_ERR_INVALID_ARG;
// 	}

// 	if(strncmp(auth_header, "Basic ", 6) != 0){
// 		return ESP_ERR_INVALID_ARG;
// 	}
   
// 	const char *encoded = auth_header + 6;

// 	size_t encoded_len = strlen(encoded);

// 	size_t decoded_len = 0;
// 	esp_crypto_base64_decode(NULL, 0, &decoded_len,(const unsigned char *)encoded, encoded_len);
// 	if (decoded_len == 0){
// 		return ESP_FAIL;
// 	}

// 	char *decoded = calloc(1, decoded_len + 1);
// 	if (!decoded){
// 		return ESP_ERR_NO_MEM;
// 	}
//    esp_err_t err = ESP_FAIL;
// 	size_t actual_len = 0;
// 	//err = esp_crypto_base64_decode((unsigned char *)decoded, decoded_len, &actual_len,(const unsigned char *)encoded, encoded_len);
// 	if (err != ESP_OK){
// 		if(decoded){free(decoded); decoded = NULL;}
// 		return err;
// 	}

// 	decoded[actual_len] = '\0';

// 	char *separator = strchr(decoded, ':');
// 	if (!separator) {
// 		if(decoded){free(decoded); decoded = NULL;}
// 		return ESP_ERR_INVALID_ARG;
// 	}

// 	*separator = '\0';

// 	if (strlen(decoded) >= username_size ||strlen(separator + 1) >= password_size){
// 		if(decoded){free(decoded); decoded = NULL;}
// 		return ESP_ERR_INVALID_SIZE;
// 	}

// 	strcpy(username, decoded);
// 	strcpy(password, separator + 1);

// 	if(decoded){free(decoded); decoded = NULL;}

// 	return ESP_OK;


// }
          


esp_err_t PARSE_BASIC_AUTH(const char *auth_header, char *username,size_t username_size, char *password,size_t password_size){

	if (auth_header == NULL || username == NULL || password == NULL) {
		return ESP_ERR_INVALID_ARG;
	}

	/*
	 * Expected:
	 * Authorization: Basic aGVtYW50OjEyMzQ1
	 * We receive:
	 * "Basic aGVtYW50OjEyMzQ1"
	 */

	if (strncmp(auth_header, "Basic ", 6) != 0){
		ESP_LOGW("PARSE_BASIC_AUTH", "Authorization is not Basic");
		return ESP_ERR_INVALID_ARG;
	}
	
    /*
	 * Skip "Basic "
	 */

	const char *encoded = auth_header + 6;
	size_t encoded_len = strlen(encoded);
	if (encoded_len == 0){
		ESP_LOGW("PARSE_BASIC_AUTH", "Empty Base64 data");
		return ESP_ERR_INVALID_ARG;
	}

	/*
	 * Calculate maximum decoded buffer size.
	 *
	 * Base64:
	 *
	 * 4 characters -> 3 bytes
	 */
     

    //size_t decoded_size = (encoded_len * 3) / 4 + 1;

	size_t decoded_size = ((encoded_len + 3) / 4) * 3 + 1;

	unsigned char *decoded = calloc(1, decoded_size);
	if (decoded == NULL) {
		ESP_LOGE("PARSE_BASIC_AUTH", "Memory allocation failed");
		return ESP_ERR_NO_MEM;
	}

	size_t decoded_len = 0;
	int ret = mbedtls_base64_decode(decoded, decoded_size - 1, &decoded_len,(const unsigned char *)encoded, encoded_len);
	if (ret != 0) {
		ESP_LOGE("PARSE_BASIC_AUTH", "Base64 decode failed: -0x%04X", -ret);
		free(decoded);
		return ESP_FAIL;
	}

	/*
	 * Make decoded data a C string.
	 */
	decoded[decoded_len] = '\0';

	/*
	 * Expected decoded format:
	 *
	 * username:password
	 *
	 * Example:
	 *
	 * hemant:12345
	 */

	char *separator = strchr((char *)decoded, ':');
	if (separator == NULL) {
		ESP_LOGE("PARSE_BASIC_AUTH", "Invalid credentials format");
		free(decoded);
		return ESP_ERR_INVALID_ARG;
	}

	/*
	 * Replace ':' with '\0'
	 * Before:
	 * hemant:12345
	 *      ^
	 * After:
	 * hemant\012345
	 */

	*separator = '\0';
	const char *decoded_username = (char *)decoded;
	const char *decoded_password = separator + 1;

	/*
	 * Check username buffer
	 */

	if (strlen(decoded_username) >= username_size) {
		ESP_LOGE("PARSE_BASIC_AUTH", "Username too long");
		free(decoded);
		return ESP_ERR_INVALID_SIZE;
	}

	/*
	 * Check password buffer
	 */

	if (strlen(decoded_password) >= password_size) {
		ESP_LOGE("PARSE_BASIC_AUTH", "Password too long");
		free(decoded);
		return ESP_ERR_INVALID_SIZE;
	}

	/*
	 * Copy username/password
	 */

	strcpy(username, decoded_username);
	strcpy(password, decoded_password);

	/*
	 * IMPORTANT:
	 *
	 * Do NOT log decoded here.
	 * It contains the password.
	 */

	free(decoded);

	return ESP_OK;
}

 esp_err_t basic_auth_get_handler(httpd_req_t *req){
	

    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
	
	REQUEST_HEADER(req);

	 char *auth_credentials = NULL;
     char *auth_header = NULL;
     size_t auth_header_len = 0;
    

    basic_auth_info_t *basic_auth_info = req->user_ctx;

    auth_header_len = httpd_req_get_hdr_value_len(req, "Authorization") + 1;
    if (auth_header_len > 1) {
        auth_header = calloc(1, auth_header_len);
        if (!auth_header) {
            ESP_LOGE(HTTP_SERVER_TAG, "No enough memory for basic authorization");
            return ESP_ERR_NO_MEM;
        }

     if (httpd_req_get_hdr_value_str(req, "Authorization", auth_header, auth_header_len) == ESP_OK) {
         //printf("Authorization Header: %s\n", auth_header);

        // Parse and validate the header value (Basic, Bearer, etc.)
        if (strncmp(auth_header, "Basic ", 6) == 0) {
			auth_credentials = http_auth_basic(basic_auth_info->username, basic_auth_info->password);
             //printf("auth_credentials: %s \n",auth_credentials);
      
        if (!auth_credentials) {
            ESP_LOGE(HTTP_SERVER_TAG, "No enough memory for basic authorization credentials");
            free(auth_header);
            return ESP_ERR_NO_MEM;
        }
            //printf("Received Basic Auth: %s\n", auth_header + 6);  // Decode Base64 or process credentials
       
           
         
        } else if (strncmp(auth_header, "Bearer ", 7) == 0) {
            // Process the Bearer token
              //printf("Received Bearer Token: %s\n", auth_header + 7);
             
        } else {
				
             //printf("Unsupported Authorization Type\n");
               
               }
               
       } else {
		   
              //printf("Authorization Header Not Found\n");
             
              }
   
        
        if (strncmp(auth_credentials, auth_header, auth_header_len)){
            ESP_LOGE(HTTP_SERVER_TAG, "Not authenticated");
            httpd_resp_set_status(req, HTTPD_401);
            
            httpd_resp_set_type(req, "application/json");
            httpd_resp_set_hdr(req, "Connection", "keep-alive");
            httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"Hello\"");
            httpd_resp_send(req, NULL, 0);
        } else {
            ESP_LOGI(HTTP_SERVER_TAG, "Authenticated!");
            char *basic_auth_resp = NULL;
            httpd_resp_set_status(req, HTTPD_200);
            httpd_resp_set_type(req, "application/json");
            httpd_resp_set_hdr(req, "Connection", "keep-alive");
            
            int rc = asprintf(&basic_auth_resp, "{\"authenticated\": true,\"user\": \"%s\"}", basic_auth_info->username);
            if (rc < 0) {
                ESP_LOGE(HTTP_SERVER_TAG, "asprintf() returned: %d", rc);
                free(auth_credentials);
                free(auth_header);
                return ESP_FAIL;
            }
            if (!basic_auth_resp) {
                ESP_LOGE(HTTP_SERVER_TAG, "No enough memory for basic authorization response");
                free(auth_credentials);
                free(auth_header);
                return ESP_ERR_NO_MEM;
            }
            httpd_resp_send(req, basic_auth_resp, strlen(basic_auth_resp));
            free(basic_auth_resp);
        }
        
        free(auth_credentials);
        free(auth_header);
    } else {
        ESP_LOGE(HTTP_SERVER_TAG, "No auth header received");
        httpd_resp_set_status(req, HTTPD_401);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_set_hdr(req, "Connection", "keep-alive");
        httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"Hello\"");
        httpd_resp_send(req, NULL, 0);
    }

    return ESP_OK;
}


 httpd_uri_t basic_auth = {
     .uri       = "/LOGIN",
     .method    = HTTP_GET,
    .handler   = basic_auth_get_handler,
};


  httpd_uri_t basic_auth_CORS = {
    .uri       = "/LOGIN",
    .method    = HTTP_OPTIONS,
    .handler   = cors_handle,
    .user_ctx  = NULL
               
};



 void httpd_register_basic_auth(httpd_handle_t server){
	
	
  basic_auth_info_t *basic_auth_info = calloc(1, sizeof(basic_auth_info_t));
    
    if(basic_auth_info){
		
        basic_auth_info->username = BASIC_AUTH_USERNAME;
        basic_auth_info->password = BASIC_AUTH_PASSWORD;
        httpd_register_uri_handler(server, &basic_auth_CORS);
        basic_auth.user_ctx = basic_auth_info;
        httpd_register_uri_handler(server, &basic_auth);
      //  httpd_register_uri_handler(server, &GET_basic_auth);
   
       
    }
}

////#endif

///////////////////////////////////////////////////////////////////



esp_err_t http_event_handler(esp_http_client_event_t *event){
	
	
#define INITIAL_BUFFER_SIZE 2048  

    switch (event->event_id){
        
        case HTTP_EVENT_ERROR:
            ESP_LOGE(HTTP_CLIENT_TAG, "HTTP_EVENT_ERROR");
            break;

        case HTTP_EVENT_ON_CONNECTED:

            ESP_LOGW(HTTP_CLIENT_TAG, "HTTP_EVENT_ON_CONNECTED");
           
            if (HTTP_CLIENT_RESPOND_DATA_FLAG && !http_res ){
			    http_res = (HTTP_RESPONSE_STRUCT *) malloc(sizeof(HTTP_RESPONSE_STRUCT));
                if(!http_res){
                    ESP_LOGE(HTTP_CLIENT_TAG, "Failed to allocate memory for http_res");
                    return ESP_FAIL;
                } 
                
                http_res->response_len = 0;
                http_res->buffer_size = INITIAL_BUFFER_SIZE;
                http_res->response = (char *) malloc(http_res->buffer_size);
               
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
            ESP_LOGI(HTTP_CLIENT_TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", event->header_key, event->header_value);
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
                
                char *new_buf = (char *)realloc(http_res->response, http_res->buffer_size);
                if(!new_buf){
                    ESP_LOGE(HTTP_CLIENT_TAG, "Failed to expand response buffer [%d] :%s ",event->data_len,(char*)event->data);
			      if(http_res){
					if(http_res->response){
                    free(http_res->response);}
                    free(http_res);
                    http_res = NULL;
                    }
                    return ESP_FAIL;
                }

                // ESP_LOGW(HTTP_CLIENT_TAG, "CLIENT RESPONSE BUFFER MEMORY REALLOCATED  [%d]:%s",event->data_len ,(char*)event->data);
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
                ESP_LOGI(HTTP_CLIENT_TAG, "HTTP CLIENT-SERVER Response: %s", http_res->response);
              }
            
            break;

        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGE(HTTP_CLIENT_TAG, "HTTP_client_EVENT_DISCONNECTED");
            
                 /* if(http_res){
					  if(http_res->response){
                    free(http_res->response);}
                    free(http_res);
                    http_res = NULL;
                    }*/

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
	  
	/* #define BUFFER_SIZE 4096
   char *local_response_buffer = (char *) malloc(BUFFER_SIZE * sizeof(char));
   
 if (local_response_buffer == NULL) {
        ESP_LOGE(HTTP_CLIENT_TAG, "Failed to allocate memory for response buffer");
        return 0;
    }*/


    esp_http_client_config_t config = {
		
       .url = url,
     //.path
     //.query
      //.port
       .method =        http_method,
       .event_handler = http_event_handler,
    // .transport_type
    // .user_data =     local_response_buffer,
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
      // ESP_LOGI(HTTP_CLIENT_TAG, "No headers provided, proceeding without custom headers.");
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
	
        //printf("HTTP CLIENT RESPONSE BODY: %s\n",local_response_buffer);
       
        }
        
        
     /* if(local_response_buffer){
         free(local_response_buffer);
         local_response_buffer = NULL;
    }*/
    
    
   if (HTTP_client != NULL){ 
	   esp_http_client_cleanup(HTTP_client) ;
   }
   
    return status_code;
}




/*int PERFORM_HTTP_REQUEST(uint8_t HTTP_REQUEST_MAX_RETRIES,const char *url,  esp_http_client_method_t http_method , const char *post_data, const char * content_type, const char **headers, int num_headers) {
	
	
	int status_code = 0;
	int retry_count = 0;
	char *header_value = NULL;
	  
	 #define BUFFER_SIZE 4096
   char *local_response_buffer = (char *) malloc(BUFFER_SIZE * sizeof(char));
   
 if (local_response_buffer == NULL) {
        ESP_LOGE(HTTP_CLIENT_TAG, "Failed to allocate memory for response buffer");
        return 0;
    }

 esp_http_client_config_t config = {
        .url = url, 
      //.host
      //.path
      //.query
      //.port
      .cert_pem = NULL,
       //.transport_type
       //.auth_type
        //.cert_pem =        (char *)servercert_start, // GitHub's SSL root CA
       // .cert_len =        servercert_start - servercert_start,
        
        .client_cert_pem = (char *)servercert_start,
        .client_cert_len = servercert_end - servercert_start, 
        .client_key_pem =  (char *)prvtkey_pem_start,
        .client_key_len =  prvtkey_pem_end - prvtkey_pem_start,
       
        .max_redirection_count =5,
        .max_authorization_retries =5,
        .method =   http_method,
        .event_handler = http_event_handler,
        .timeout_ms = 10000,
        .disable_auto_redirect = false,
        //.is_async
        
       // .common_name
       // .use_global_ca_store = false,
          .skip_cert_common_name_check = true,
          .keep_alive_enable = true,
        
        
    };
    
    esp_http_client_config_t config = {
       .url = url,
     //.path
     //.query
      //.port
       .method =        http_method,
       .event_handler = http_event_handler,
    // .transport_type
    // .user_data =     local_response_buffer,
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
  
  if(headers != NULL && num_headers > 0) {
    for (int i = 0; i < num_headers; i += 2) {
        if (headers[i] && headers[i + 1]) {
            esp_http_client_set_header(HTTP_client, headers[i], headers[i + 1]);
        } else {
            ESP_LOGE(HTTP_CLIENT_TAG, "Invalid header key-value pair at index %d", i);
        }
    }
    
   }else{
      // ESP_LOGI(HTTP_CLIENT_TAG, "No headers provided, proceeding without custom headers.");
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
      if (err == ESP_OK) {
		  
            vTaskDelay(100 / portTICK_PERIOD_MS);
            status_code = esp_http_client_get_status_code(HTTP_client);
           ESP_LOGI(HTTP_CLIENT_TAG, "HTTP Status = %d, content_length = %"PRIu64,status_code,esp_http_client_get_content_length(HTTP_client));           
            
          if (status_code == 200 || status_code == 201){
			 err = esp_http_client_get_header(HTTP_client, "Content-Type", &header_value);
                 if(err == ESP_OK && header_value != NULL) {
					   ESP_LOGI(HTTP_CLIENT_TAG, "Content-Type: %s", header_value);
              }else{
               ESP_LOGE(HTTP_CLIENT_TAG, "Content-Type Header not found IN HTTP CLIENT RESPOND");
                  }
           
             esp_http_client_cleanup(HTTP_client);
             return status_code;
             
       }else if (status_code == 301 || status_code == 302){
              char *location=NULL;
              esp_http_client_get_header(HTTP_client, "Location", &location);

           if (strlen(location) > 0){
              ESP_LOGI(HTTP_CLIENT_TAG, "Redirecting to: %s", location);
              esp_http_client_cleanup(HTTP_client);
              HTTP_CLIENT_RESPOND_DATA_FLAG = true;
              return PERFORM_HTTP_REQUEST(HTTP_REQUEST_MAX_RETRIES, location, http_method, NULL, NULL,NULL, 0);
              }
              
        }else{
                ESP_LOGE(HTTP_CLIENT_TAG, "Unexpected response, retrying = [%d/%d] : Status: %d",retry_count +1,HTTP_REQUEST_MAX_RETRIES,  status_code);
             }
       
       
        }else{
            ESP_LOGE(HTTP_CLIENT_TAG, "HTTP CLIENT REQUEST FAILED:  retrying = [%d/%d] ERROR REASON :%s",retry_count +1 ,HTTP_REQUEST_MAX_RETRIES, esp_err_to_name(err));
          }
                   
         
       retry_count++;
       vTaskDelay(2000 / portTICK_PERIOD_MS); // Delay between retries (2 second)
    }

    if (retry_count == HTTP_REQUEST_MAX_RETRIES){
        ESP_LOGE(HTTP_CLIENT_TAG,"HTTP CLIENT REQUEST FAILED MAX RETRIES REACH FAILED GIVE UP");
 
   } else{
	
        //printf("HTTP CLIENT RESPONSE BODY: %s\n",local_response_buffer);
       
        }
        
        
      if(local_response_buffer){
         free(local_response_buffer);
         local_response_buffer = NULL;
    }
    esp_http_client_cleanup(HTTP_client);
    return status_code;
}*/



void REQUEST_HEADER( httpd_req_t *req){
   
   if(HTTP_SERVER_DEBUG){
	 
    ESP_LOGI( "HTTP_SERVER_HEADER", "ESP REQUEST_HEADER .......");
  
    int sock = httpd_req_to_sockfd(req);
  
    struct sockaddr_in6 client_addr;
   socklen_t addr_len = sizeof(client_addr);
   char ip_str[INET6_ADDRSTRLEN]; 
   getpeername(sock, (struct sockaddr *)&client_addr, &addr_len);
   inet_ntop(AF_INET6, &client_addr.sin6_addr, ip_str, sizeof(ip_str));
 
   ESP_LOGI("HTTP_SERVER_HEADER", "REQUEST Client SOCKET ID: %d || Client IP: %s", sock , ip_str);
   ESP_LOGI("HTTP_SERVER_HEADER", "REQUEST content_len: %d",  req->content_len);
   ESP_LOGI("HTTP_SERVER_HEADER", "REQUEST method: %d", req->method);
  //ESP_LOGI("HTTP_SERVER_HEADER", "REQUEST user_ctx: %s", req->user_ctx);
   ESP_LOGI("HTTP_SERVER_HEADER", "REQUEST URI: %s", req->uri);


	char header_val[150];
	
    size_t header_val_size = sizeof(header_val);
    
    if (httpd_req_get_hdr_value_str(req, "Content-Type", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Content-Type: %s\n", header_val);
    }
    memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Content-Length", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Content-Length: %s\n", header_val);
    }
    memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "User-Agent", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "User-Agent: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Host", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Host IP : %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Accept", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Accept: %s\n", header_val);
    }memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Accept-Encoding", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Accept-Encoding: %s\n", header_val);
    }memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Accept-Language", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Accept-Language: %s\n", header_val);
    }memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Cache-Control", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Cache-Control: %s\n", header_val);
    }memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Connection", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Connection: %s\n", header_val);
    }memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Upgrade", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Upgrade: %s\n", header_val);
    }memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Origin", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Origin: %s\n", header_val);
    }memset(header_val,0,header_val_size);

    /* Authorization headers are never logged. */

    if (httpd_req_get_hdr_value_str(req, "Access-Control-Allow-Origin", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Access-Control-Allow-Origin: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Access-Control-Allow-Methods", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Access-Control-Allow-Methods: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Access-Control-Allow-Headers", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Access-Control-Allow-Headers: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Sec-WebSocket-Key", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Sec-WebSocket-Key: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Sec-WebSocket-Version", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Sec-WebSocket-Version: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Sec-WebSocket-Extensions", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Sec-WebSocket-Extensions: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Referer", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Referer: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "If-Modified-Since", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "If-Modified-Since: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "If-None-Match", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "If-None-Match: %s\n", header_val);
    }
     memset(header_val,0,header_val_size);
    if (httpd_req_get_hdr_value_str(req, "Cookie", header_val, header_val_size) == ESP_OK) {
        ESP_LOGI( "HTTP_SERVER_HEADER", "Cookie: %s\n", header_val);
    }

}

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
          //  ESP_LOGI(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_ON_CONNECTED \n");
            break;
        case HTTP_SERVER_EVENT_ON_HEADER:
        //    ESP_LOGI(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_ON_HEADER\n");
            break;
        case HTTP_SERVER_EVENT_HEADERS_SENT:
          //  ESP_LOGI(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_HEADERS_SENT\n");
            break;
        case HTTP_SERVER_EVENT_ON_DATA:
     //      ESP_LOGI(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_ON_DATA   \n");
         break;
       case HTTP_SERVER_EVENT_SENT_DATA:
          // ESP_LOGI(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_SENT_DATA  \n");
           break;
        case HTTP_SERVER_EVENT_DISCONNECTED:
            ESP_LOGW(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_DISCONNECTED\n");
            break;
        case HTTP_SERVER_EVENT_STOP:
            ESP_LOGE(EVENT_SERVER_TAG, "HTTP_SERVER_EVENT_STOP \n");
            break;
        default:
           // ESP_LOGI(EVENT_SERVER_TAG, "Unknown event ID: %lu\n", event_id);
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
         //   ESP_LOGI(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_ON_DATA\n");
            break;
           case HTTPS_SERVER_EVENT_SENT_DATA:
          // ESP_LOGI(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_SENT_DATA\n");
           break;
           case HTTPS_SERVER_EVENT_DISCONNECTED:
            ESP_LOGW(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_DISCONNECTED\n");
            break;
           case HTTPS_SERVER_EVENT_STOP:
            ESP_LOGW(HTTPS_SERVER_TAG, "HTTPS_SERVER_EVENT_STOP\n");
            break;
           default:
        //    ESP_LOGI(HTTPS_SERVER_TAG, "Unknown event ID: %lu\n", event_id);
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
          //  ESP_LOGI(EVENT_SERVER_TAG, "Unknown event ID: %lu\n", event_id);
            break;   
        }
   
   
    }else{ 
		//ESP_LOGE("HTTP_OTA_EVENT_HANDLER", "Unknown EVENT BASE : %s, event_id=%lu",event_base, event_id);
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
       char *buf = calloc(buf_size, sizeof(char));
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
    
    char *buf = calloc(buf_size, sizeof(char));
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
    
    
  // HEAP_STACK_MEMORY_PRINT("https_server_user_callback");      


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
              //CRASH      // ESP_LOGI("HTTPS User callback ", "alpn_protocol: %s",   mbedtls_ssl_get_alpn_protocol(ssl_ctx));
                ESP_LOGI("HTTPS User callback ", "max_in_record_payload: %d", mbedtls_ssl_get_max_in_record_payload(ssl_ctx));
                ESP_LOGI("HTTPS User callback ", "mbedtls_ssl_get_bytes_avail: %d", mbedtls_ssl_get_bytes_avail(ssl_ctx));
                ESP_LOGI("HTTPS User callback ", "mbedtls_ssl_get_user_data_n: %d", mbedtls_ssl_get_user_data_n(ssl_ctx));
                
               // ESP_LOGI("HTTPS User callback ", "mbedtls_ssl_get_user_data_n: %d", mbedtls_ssl_get_user_data_p(ssl_ctx));
               
            
                
         //CRASH     //  ESP_LOGI("HTTPS User callback ", "mbedtls_ssl_get_hostname: %s",mbedtls_ssl_get_hostname(ssl_ctx));
                     print_peer_cert_info(ssl_ctx);
            
 
                
                // size_t name_len=0 ;
                //  mbedtls_ssl_get_hs_sni(ssl_ctx, &name_len);
               //  uint8_t verify_result = mbedtls_ssl_get_verify_result(ssl_ctx);
               
         
         
        /* mbedtls_ssl_session *session = NULL;
          session = malloc(sizeof(mbedtls_ssl_session));
          if(session != NULL){
          mbedtls_ssl_session_init(session);
          mbedtls_ssl_get_session(ssl_ctx, session);
        
       ESP_LOGI("HTTPS User callback ", "Cipher suite: %d", session->private_ciphersuite);
       ESP_LOGI("HTTPS User callback ", "Ticket creation_time : %llu sec", session->private_ticket_creation_time);
       ESP_LOGI("HTTPS User callback ", "Ticket lifetime: %lu sec", session->private_ticket_lifetime);
       ESP_LOGI("HTTPS User callback ", "Session ticket length: %d", session->private_ticket_len); 
       ESP_LOGI("HTTPS User callback ","Session Master Key %s", session->private_master);
 
       ESP_LOGI("HTTPS User callback ","private_verify_result  %lu", session->private_verify_result);
       ESP_LOGI("HTTPS User callback ","private_endpoint  %d", session->private_endpoint);
        
      //ESP_LOGI("HTTPS User callback ","Session Master Key %s", session->private_peer_cert);
     // ESP_LOGI("HTTPS User callback ","Session Master Key %s", session->private_tls_version);
             
         mbedtls_ssl_session_free(session);
         if(session != NULL){
			ESP_LOGI("HTTPS User callback ", "FREEING mbedtls_ssl_session");
			free(session);
            session =NULL;
            }
      
      }else{
        ESP_LOGE("HTTPS User callback ", "Failed to allocate memory for mbedtls_ssl_session");
           } */
          
   
    
   }//SSL
    
    break;
    
    case HTTPD_SSL_USER_CB_SESS_CLOSE:
    
         ESP_LOGW("HTTPD_SSL_USER_CB_SESS_CLOSE", "HTTPD_SSL_USER_CB_SESS_CLOSE At session close");
         
             err = esp_tls_get_conn_sockfd(user_cb->tls, &sockfd);
             if(err == ESP_OK){  
               ESP_LOGI("HTTPS User callback ", "TLS CLOSE Socket FD: %d", sockfd);
             }  
           
             if(ssl_ctx){  mbedtls_ssl_close_notify(ssl_ctx);  }
             
             // HEAP_STACK_MEMORY_PRINT(" HTTPD_SSL_USER_CB_SESS_CLOSE"); 
              
            break;
         
        default:
            ESP_LOGE("HTTPS User callback ", "Illegal state!");
            return;
    }
    
   
}



// typedef struct{
	
//     bool auth_done;
//     char username[32];
//     uint32_t request_count;
//     TickType_t last_activity;
//     uint32_t total_bytes_sent;
//     uint32_t total_bytes_received;
//     char client_ip[16];
//     uint32_t failed_auth_count;
//     bool is_api_client;
//     char jwt_token[128];
//     char temp_buffer[256];
//     uint8_t compression_enabled;
//     uint16_t keepalive_counter;
//     bool     download_in_progress;
// } session_data_t;


/* void http_socket_ctx_func(void *ctx){
	
    free(ctx); // Could be more complex if we malloc inside struct
}*/





/* void key_export_callback(void *p_expkey, const unsigned char *ms, const unsigned char *kb, size_t kb_len, const unsigned char client_random[32], const unsigned char server_random[32], mbedtls_tls_prf_types tls_prf){
    
    printf("=================Master secret:========= ");
    for (int i = 0; i < 48; i++) printf("%02x", ms[i]);
    printf("\n");
}
*/



esp_err_t FETCH_HTTP_POST_CONTENT(httpd_req_t *req, char **content_out){

	#define TAG_FETCH "FETCH_HTTP_POST_CONTENT"
	 
    if (!req || !content_out) {
        ESP_LOGE(TAG_FETCH, "Invalid argument");
        return ESP_FAIL;
    }

    size_t content_len = req->content_len;

    if (content_len == 0) {
        ESP_LOGW(TAG_FETCH, "No content received");
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No content");
        return ESP_FAIL;
    }
   
      if (content_len > MAX_HTTP_POST_CONTENT_SIZE){
        ESP_LOGE(TAG_FETCH,"POST content too large: %u bytes (Max: %u)",(unsigned int)content_len,(unsigned int)MAX_HTTP_POST_CONTENT_SIZE);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,"Request content too large");
        return ESP_ERR_INVALID_SIZE;
    }
    
 
      // 3. Calculate required memory
    size_t allocation_size = content_len + 1;

    // 4. Check available heap
    size_t free_heap = heap_caps_get_free_size(MALLOC_CAP_8BIT);

    // 5. Check largest contiguous memory block
    size_t largest_block = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);

    ESP_LOGI(TAG_FETCH,"POST size: %u | Free heap: %u | Largest block: %u",(unsigned int)content_len,(unsigned int)free_heap,(unsigned int)largest_block);

    // 6. Validate contiguous memory availability
    if (largest_block < allocation_size) {
        ESP_LOGE(TAG_FETCH,"Insufficient contiguous heap. Required: %u Available: %u",(unsigned int)allocation_size,(unsigned int)largest_block);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,"Insufficient memory");
        return ESP_ERR_NO_MEM;
    }

        // 7. Preserve memory for other system operations
    if (free_heap < (allocation_size + HTTP_POST_HEAP_RESERVE )) {

        ESP_LOGE(TAG_FETCH,"Insufficient free heap. Required: %u Free: %u Reserve: %u",
                 (unsigned int)allocation_size,
                 (unsigned int)free_heap,
                 (unsigned int)HTTP_POST_HEAP_RESERVE);

        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,"Insufficient system memory");
        return ESP_ERR_NO_MEM;
    }

    // Free any previously allocated buffer
    if (*content_out){
        free(*content_out);
        *content_out = NULL;
    }

    // Allocate new buffer (+1 for '\0')
    *content_out = (char *)calloc(content_len + 1, 1);
    if (!*content_out) {
        ESP_LOGE(TAG_FETCH, "Failed to allocate %d bytes", content_len);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Memory allocation failed");
        return ESP_FAIL;
    }

    size_t received = 0;
    while (received < content_len) {
        int ret = httpd_req_recv(req, *content_out + received, content_len - received);
        if (ret < 0) {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
                ESP_LOGW(TAG_FETCH, "Socket timeout, retrying...");
                continue;
            }
            ESP_LOGE(TAG_FETCH, "Receive failed: %d", ret);
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to receive data");
            free(*content_out);
            *content_out = NULL;
            return ESP_FAIL;
            
        } else if (ret == 0) {
            ESP_LOGE(TAG_FETCH, "Connection closed by peer");
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Connection closed");
            free(*content_out);
            *content_out = NULL;
            return ESP_FAIL;
        }
        received += ret;
    }

    (*content_out)[content_len] = '\0';
    ESP_LOGI(TAG_FETCH, "Received %d bytes POST content", content_len);

    return ESP_OK;
}


  
  
 
/*  typedef enum {
    HTTPD_WS_TYPE_CONTINUE   = 0x0,
    HTTPD_WS_TYPE_TEXT       = 0x1,
    HTTPD_WS_TYPE_BINARY     = 0x2,
    HTTPD_WS_TYPE_CLOSE      = 0x8,
    HTTPD_WS_TYPE_PING       = 0x9,
    HTTPD_WS_TYPE_PONG       = 0xA
} httpd_ws_type_t;

*
 * @brief Enum for client info description
 
typedef enum {
    HTTPD_WS_CLIENT_INVALID        = 0x0,
    HTTPD_WS_CLIENT_HTTP           = 0x1,
    HTTPD_WS_CLIENT_WEBSOCKET      = 0x2,
} httpd_ws_client_info_t;

  */
  
  
static void add_ws_client(int sockfd){
	
    if(ws_client_count < MAX_WSS_CLIENTS){
        ws_clients_fd[ws_client_count++] = sockfd;
    }
}

static void remove_ws_client(int sockfd){
	
    for (int i = 0; i < ws_client_count; i++){
        if (ws_clients_fd[i] == sockfd){
            ws_clients_fd[i] = ws_clients_fd[--ws_client_count];
            break;
        }
    }
}



esp_err_t WEBSOCKET_DATA_SEND( const char *DATA){
    httpd_ws_frame_t ws_pkt={0};
	
   
    if(ws_client_count <= 0 || server == NULL ){
		   return ESP_FAIL;
	 }
	 
     for(uint8_t i = 0; i < ws_client_count; i++){

     //struct async_resp_arg *resp_arg = arg;
     //int fd = resp_arg->fd;
     //  httpd_handle_t hd = resp_arg->hd;
       //  free(resp_arg);
  
     int fd = ws_clients_fd[i];
     
     if(httpd_ws_get_fd_info(server, fd) != HTTPD_WS_CLIENT_WEBSOCKET){
		   continue;
	}
	 
     // httpd_ws_frame_t ws_pkt;
       memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    
     
    if(DATA && strlen(DATA) > 0){
	   
    ws_pkt.payload = (uint8_t*)DATA;
    ws_pkt.len = strlen(DATA);
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;

   }else{
	   
    const char *fallback = "ERROR_LIVE_DATA";
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.payload = (uint8_t*)fallback;
    ws_pkt.len = strlen(fallback);
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;
        
    }
    
   // httpd_ws_send_frame_async(server, fd, &ws_pkt);
    
    if(httpd_ws_send_frame_async(server, fd, &ws_pkt) != ESP_OK){
		 ESP_LOGE("WEBSOCKET_DATA_SEND", "httpd_ws_send_frame_async failed ");
    remove_ws_client(fd);
  }
  
  
  }
  return ESP_OK;
}


 
 esp_err_t  WEBSOCKET_TASK(httpd_req_t *req){
	 
     uint8_t *buf = NULL;
	  int sockfd = httpd_req_to_sockfd(req);
	
	
		  
        if(req->method == HTTP_GET && httpd_ws_get_fd_info(req->handle, sockfd) == HTTPD_WS_CLIENT_WEBSOCKET){
			 
			  ESP_LOGI("WEBSOCKET_TASK", "WEBSOCKET Handshake done  Active client (fd=%d) -> WEBSOCKET CONNECTION", sockfd);
             // wss_keep_alive_t KEEP_ALIVE = httpd_get_global_user_ctx(req->handle);
             // wss_keep_alive_add_client(KEEP_ALIVE, sockfd);
              add_ws_client(sockfd);
         
          ESP_LOGI("WEBSOCKET_TASK", " httpd_handle_t= %p, sockfd=%d, client_info:%d", req->handle, httpd_req_to_sockfd(req), httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)));
  
  

         // return ESP_OK;
   
    }else{
  
            memset(&ws_pkt,0, sizeof(httpd_ws_frame_t));
    // First receive the full ws message
  //   Set max_len = 0 to get the frame len 
    
    esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, 0);
    if (ret != ESP_OK) {
        ESP_LOGE("WEBSOCKET_TASK", "httpd_ws_recv_frame failed to get frame len with %d", ret);
        return ret;
    }
    


  if (ws_pkt.type == HTTPD_WS_TYPE_PONG || ws_pkt.type == HTTPD_WS_TYPE_PING || ws_pkt.type == HTTPD_WS_TYPE_CLOSE){
		
	  if (ws_pkt.type == HTTPD_WS_TYPE_PONG){
	
        ESP_LOGW("WEBSOCKET_TASK", "Received PONG message  // If it was a PONG, update the keep-alive ");
     //   wss_keep_alive_client_is_active(httpd_get_global_user_ctx(req->handle), sockfd);
  
       }else if(ws_pkt.type == HTTPD_WS_TYPE_PING){
           
            ESP_LOGW("WEBSOCKET_TASK", "Got a WS HTTPD_WS_TYPE_PING frame, Response PONG packet to peer");  
            ws_pkt.type = HTTPD_WS_TYPE_PONG;
            
       }else if (ws_pkt.type == HTTPD_WS_TYPE_CLOSE){
            // Response CLOSE packet with no payload to peer
            ESP_LOGW("WEBSOCKET_TASK", "Got a HTTPD_WS_TYPE_CLOSE frame,  to peer");  
            ws_pkt.len = 0;
            ws_pkt.payload = NULL;
           
        
        }else{ 
			
			 ESP_LOGE("WEBSOCKET_TASK", "Got a unknown HTTPD_WS_TYPE to peer");  
             ws_pkt.len = 0;
             ws_pkt.payload = NULL;
             }
        
        
        ret =   httpd_ws_send_frame_async(req->handle, sockfd, &ws_pkt);
       if (ret != ESP_OK){
            ESP_LOGE("WEBSOCKET_TASK", "HTTP WEBSOCKET TYPE FRAME FAILD TO SEND %d", ret);
        }
        
        return ESP_OK;
        
        
    }else if (ws_pkt.type == HTTPD_WS_TYPE_TEXT ){
		
       
   
       
        ESP_LOGI("WEBSOCKET_TASK", "frame len is %d", ws_pkt.len);
    
    if (ws_pkt.len){
        buf = calloc(1, ws_pkt.len + 10);
        if(buf == NULL){
            ESP_LOGE("WEBSOCKET_TASK", "Failed to calloc memory for buf");
            return ESP_ERR_NO_MEM;
        }
        
        ws_pkt.payload = buf;
        
        ret = httpd_ws_recv_frame(req, &ws_pkt, ws_pkt.len);
        if (ret != ESP_OK) {
            ESP_LOGE("WEBSOCKET_TASK", "httpd_ws_recv_frame failed with %d", ret);
            if(buf){
             free(buf);
             buf = NULL;
           }
            return ret;
        }
    }
  
   
      ESP_LOGW("WEBSOCKET_TASK", "Received packet with message: %s", ws_pkt.payload);
      
      if(buf){
       free(buf);
       buf = NULL; }
      
     return ESP_OK;
     
     
    } else{  
		
		ESP_LOGE("WEBSOCKET_TASK", "Got a unknown HTTPD_WS_TYPE");  
		  return ESP_OK;
	} 
    
    
    }
    
    
		
     ESP_LOGW("WEBSOCKET_TASK", "SENDING FIRST_LIVE_DATA ON CONNECT");
    
    
    if(req->method == HTTP_GET ){
		
     memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    
    err = LIVE_DATA_CONVERT_JSON();
     char *copy=err==ESP_OK?LIVE_DATA_Copy():NULL;
     if(copy){
     memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
     ws_pkt.payload = (uint8_t*)copy;
     ws_pkt.len = strlen(copy);
     ws_pkt.type = HTTPD_WS_TYPE_TEXT;

   }else{
	   
    const char *fallback = "ERROR_HANDLER";
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.payload = (uint8_t*)fallback;
    ws_pkt.len = strlen(fallback);
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;

 
   
    }  
    
    

      err =   httpd_ws_send_frame_async(req->handle, sockfd, &ws_pkt);
       free(copy);
       if (err != ESP_OK){
            ESP_LOGE("WEBSOCKET_TASK", "HTTP WEBSOCKET TYPE FRAME FAILD TO SEND ");
        }
       //httpd_ws_send_frame(req, &ws_pkt);
      
   }
    
   
  
  
    if(buf){
       free(buf);
       buf = NULL; }
     
	   return ESP_OK;
 }



void safe_destroy_connection(int sockfd){
	

   int clients[10]; // max 10 clients
   size_t client_count = 10;
   //HEAP_STACK_MEMORY_PRINT("safe_destroy_connection"); 
   if(server != NULL){
    esp_err_t ret = httpd_get_client_list( server , &client_count, clients);
    if(ret == ESP_OK){
     ESP_LOGI("safe_destroy_connection","Connected clients: %d\n", client_count);
     for (int i = 0; i < client_count; i++){
     ESP_LOGI("safe_destroy_connection","ACTIVE CLIENT CLOSSING SESSION FD: %d\n", clients[i]);
     httpd_sess_trigger_close(server, clients[i]);
    }
   
  }else{
    ESP_LOGE("safe_destroy_connection", "Failed to get client list\n");
       }
   }
   
     
}

esp_err_t http_socket_open_fd(httpd_handle_t hd, int sockfd){
	
  
        
  if(HTTP_SERVER_DEBUG){

   struct sockaddr_in6 client_addr;
   socklen_t addr_len = sizeof(client_addr);
   char ip_str[INET6_ADDRSTRLEN]; 
   getpeername(sockfd, (struct sockaddr *)&client_addr, &addr_len);
   inet_ntop(AF_INET6, &client_addr.sin6_addr, ip_str, sizeof(ip_str));
  
    
    ESP_LOGW("wss_close_fd", "======== OPEN Client SOCKET ID:  %d ||  Client  IP: %s ========", sockfd , ip_str);
  
   //HEAP_STACK_MEMORY_PRINT(" http_socket_open_fd"); 
  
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
 //  wss_keep_alive_t KEEP_ALIVE = httpd_get_global_user_ctx(hd);
 //  wss_keep_alive_add_client(KEEP_ALIVE, sockfd);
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
   
     
//    if(httpd_ws_get_fd_info(hd, sockfd) == HTTPD_WS_CLIENT_WEBSOCKET){
     
//     	if(HTTP_SERVER_DEBUG){  ESP_LOGI("wss_close_fd", "CLOSING client (fd=%d) -> WEBSOCKET CONNECTION", sockfd); }
//         //wss_keep_alive_t KEEP_ALIVE = httpd_get_global_user_ctx(hd);
//         // wss_keep_alive_remove_client(KEEP_ALIVE, sockfd);
  
//   }else if(httpd_ws_get_fd_info(hd, sockfd) == HTTPD_WS_CLIENT_HTTP){
// 		if(HTTP_SERVER_DEBUG){  ESP_LOGI("wss_close_fd", "WEBSOCKET CLOSE client (fd=%d) -> HTTP CONNECTION", sockfd); }
//    }

   
     if(HTTP_SERVER_DEBUG){ HEAP_STACK_MEMORY_PRINT("======HEAP BEFORE close(sockfd)=================");  }
   
    remove_ws_client(sockfd);     
   close(sockfd);     
    
    if(HTTP_SERVER_DEBUG){  HEAP_STACK_MEMORY_PRINT("======HEAP AFTER close(sockfd)================="); }
      
      
         
}	

/*bool client_not_alive_cb(wss_keep_alive_t h, int sockfd) {
	
    ESP_LOGE("client_not_alive_cb", "Client not alive, closing fd %d",sockfd);
    remove_ws_client(sockfd);
    httpd_sess_trigger_close(wss_keep_alive_get_user_ctx(h), sockfd);
    return true;
}


bool check_client_alive_cb(wss_keep_alive_t h, int fd){
	
    ESP_LOGW("check_client_alive_cb", "Checking if client (fd=%d) is alive", fd);
    struct async_resp_arg *resp_arg = malloc(sizeof(struct async_resp_arg));
    assert(resp_arg != NULL);
    resp_arg->hd = wss_keep_alive_get_user_ctx(h);
    resp_arg->fd = fd;
    
     ESP_LOGW("check_client_alive_cb=", "send_ping");
    struct async_resp_arg *resp_arg = arg;
    
    httpd_handle_t hd = wss_keep_alive_get_user_ctx(h);
    httpd_ws_frame_t ws_pkt;
    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.payload = NULL;
    ws_pkt.len = 0;
    ws_pkt.type = HTTPD_WS_TYPE_PING;

    httpd_ws_send_frame_async(hd , fd, &ws_pkt);

    if (httpd_queue_work(resp_arg->hd, send_ping, resp_arg) == ESP_OK) {
        return true;
    }
    return false;
}*/



esp_err_t redirect_get_handler(httpd_req_t *req){
	
    ESP_LOGW("redirect_get_handler", "========================================redirect_get_handler URI=====================");
    char host[64];
    char location[300];
   // REQUEST_HEADER(req);
    
	   httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
	   httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
	   httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");


    ESP_LOGI("redirect_get_handler", "URL URI: %s", req->uri);
    ESP_LOGI("redirect_get_handler", "URLREQUEST CONNTENT LEN: %d", req->content_len);
    ESP_LOGI("redirect_get_handler", "URL METHOD: %d", req->method);
    //ESP_LOGI("redirect_get_handler", "URL sess_ctx %", req->sess_ctx);
   
   //   int sockfd = httpd_req_to_sockfd(req);
    // Get "Host" header from HTTP request
    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) == ESP_OK){
		
        ESP_LOGI("redirect_get_handler", "REQUEST HOST: %s", host);
         snprintf(location,sizeof(location) ,"https://%s%s",host,req->uri);
   
    }else{

	//	snprintf(location,sizeof(location),"https://%s",NVS_STORAGE.DCN_IP_ADDRESS);
        // Fallback if Host header not found
        snprintf(location,sizeof(location),"https://%s%s",NVS_STORAGE.DCN_IP_ADDRESS,req->uri);
        
       
    }
    
    ESP_LOGE("redirect_get_handler", "Redirecting REQUEST DERIVE LOCATION : %s", location);
     
    //httpd_set_status(301);
    httpd_resp_set_status(req, "301 Moved Permanently");
    httpd_resp_set_hdr(req, "Location", location);
    httpd_resp_send(req, NULL, 0);  // No body
  
  // CLOSE SESSION
   // httpd_sess_trigger_close(req->handle,sockfd); BECAUSE IT WILL CLOSE THE SOCKET BEFORE SENDING THE RESPONSE, SO WE CANNOT CLOSE THE SOCKET HERE.
   // Closing the HTTP connection after redirecting is not necessarily incorrect, but it can cause additional connection creation when the browser follows the redirect.
    return ESP_OK;
    
}

esp_err_t start_http_redirect_server(void){
	
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
   // config.uri_match_fn =   httpd_uri_match_wildcard; // Enable wildcard matching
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
  //  config.open_fn =  http_socket_open_fd;
  //  config.close_fn = http_socket_close_fd;

    if (httpd_start(&HTTP_server, &config) == ESP_OK){
	
		  esp_event_handler_register(ESP_HTTP_SERVER_EVENT,ESP_EVENT_ANY_ID  ,http_server_event_handler, NULL);
      
        httpd_uri_t redirect_uri_CORS = {
            
            .uri      = "/*",  // Wildcard for all URIs
            .method    = HTTP_OPTIONS,
            .handler   =cors_handle,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(HTTP_server, &redirect_uri_CORS);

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



// esp_log_level_set("mbedtls", ESP_LOG_DEBUG);
// esp_log_level_set("esp-tls-mbedtls", ESP_LOG_DEBUG);
// esp_log_level_set("esp_https_server", ESP_LOG_DEBUG);

void http_server_task(void *arg){
	

 if(HTTP_SERVER_DEBUG){
   printf("-----------------DCN EPS32 SERVER SSL CERTIFICATE----------------\n");
   print_server_cert_info(servercert_start,  servercert_end - servercert_start);

   printf("-----------------SBC SSL CA CERTIFICATE----------------\n");
   print_server_cert_info(sbc_cert_start,  sbc_cert_end - sbc_cert_start);
   }


   /* wss_keep_alive_config_t keep_alive_config = KEEP_ALIVE_CONFIG_DEFAULT();
      keep_alive_config.max_clients= MAX_WSS_CLIENTS;
      keep_alive_config.client_not_alive_cb =   client_not_alive_cb;
      keep_alive_config.check_client_alive_cb = check_client_alive_cb;
      keep_alive_config.keep_alive_period_ms = 15000;
      keep_alive_config.not_alive_after_ms  =  25000;
 */
  //  wss_keep_alive_t keep_alive = wss_keep_alive_start(&keep_alive_config);

    httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();
   
     //  conf.httpd.global_user_ctx = keep_alive;
   
    conf.servercert =     servercert_start;
    conf.servercert_len = servercert_end - servercert_start;

    conf.prvtkey_pem =     prvtkey_pem_start;
    conf.prvtkey_len =     prvtkey_pem_end - prvtkey_pem_start;
   
   // conf.cert_select_cb = my_cert_select_cb; 

   // conf.cacert_pem = NULL,                           
   // conf.cacert_len = 0,       
   
    conf.httpd.keep_alive_enable = true;        // Enable keep-alive

    conf.httpd.keep_alive_idle =    30;         // Idle time before sending keep-alive packets
    conf.httpd.keep_alive_interval = 10;         // Send keep-alive every 5 seconds
    conf.httpd.keep_alive_count =    3;         // Retry 3 times before closing connection
    conf.httpd.recv_wait_timeout =   30;         //  Lower if ESP32 gets slow
    conf.httpd.send_wait_timeout =   10;         //  Prevent long waits
             
    conf.httpd.lru_purge_enable = true;  // Enable LRU purging of idle connections

   
  //conf.ssl_userdata = NULL,  
  //conf.httpd.global_user_ctx = keep_alive;

    conf.httpd.max_uri_handlers = 120;
    conf.httpd.max_resp_headers = 30;
    conf.httpd.task_priority  = tskIDLE_PRIORITY + 3;
  
    conf.httpd.core_id  = 0;
    conf.httpd.open_fn =  http_socket_open_fd;
    conf.httpd.close_fn = http_socket_close_fd;
    conf.session_tickets = true;
    conf.port_insecure = 80;
    conf.port_secure =   443;
    conf.transport_mode  = HTTPD_SSL_TRANSPORT_SECURE;

   //conf.transport_mode  = HTTPD_SSL_TRANSPORT_INSECURE;

  // conf.use_ecdsa_peripheral = false,                
  // conf.ecdsa_key_efuse_blk = 0,                     
  // conf.use_secure_element = false,    

 //  const char *alpn_protos[] =  { "h2", NULL };
  // conf.alpn_protos = alpn_protos;  
   //const char *alpn_protos[] = { "h2", "http/1.1", NULL };    
//   The NULL at the end tells the TLS stack where the list ends.
 // "h2" is the standard ALPN identifier for HTTP/2 protocol.mbeded does not support ALPN (Application-Layer Protocol Negotiation) allows 
 //  "http/1.1" = The older HTTP/1.1 protocol 
   

  if(conf.transport_mode  == HTTPD_SSL_TRANSPORT_SECURE){ 

	 conf.httpd.max_open_sockets =    MAX_HTTPS_OPEN_SOCKETS;
     conf.httpd.backlog_conn      =   5;
       conf.httpd.stack_size =   HTTPS_STACK_SIZE * 1024; 
    // conf.user_cb = https_server_user_callback;
     
    //err = start_http_redirect_server();
	//vTaskDelay(100 / portTICK_PERIOD_MS); 
	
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
    //   wss_keep_alive_set_user_ctx(keep_alive, server);

    HEAP_STACK_MEMORY_PRINT("after starting httpd_ssl_start");
	 
        //   #if CONFIG_EXAMPLE_BASIC_AUTH
        //        httpd_register_basic_auth(server);
        //   #endif
           
         
        
///////////  REGISTER ALL OVER HERE API 

static const httpd_uri_t SERIAL_NUMBETR_CONFIGURATION_PAGE_cors = {

    	              	  .uri       = "/",
    	              	  .method    = HTTP_OPTIONS,
                          .handler   = cors_handle,
    	              	  .user_ctx  = NULL

 };httpd_register_uri_handler(server, & SERIAL_NUMBETR_CONFIGURATION_PAGE_cors);


static const httpd_uri_t SERIAL_NUMBETR_CONFIGURATION_PAGE = {

    	              	  .uri       = "/",
    	              	  .method    = HTTP_GET,
    	              	  .handler   =  SERVE_SERIAL_NUMBER_WIFI_CRENDENTIALS_CONFIGURATION_PAGE_HANDLER,
    	              	  .user_ctx  = NULL

    };httpd_register_uri_handler(server, & SERIAL_NUMBETR_CONFIGURATION_PAGE);

   

   if(COMPRESS_GZIP_FILE){   
	
   ESP_LOGW("http_server_task", "COMPRESS_GZIP_FILE");
	
	 static const  httpd_uri_t styles_css = {
             .uri = "/styles.gz",
             .method = HTTP_GET,
             .handler = serve_css,
             .user_ctx = NULL
   };httpd_register_uri_handler(server, &styles_css);


   static const   httpd_uri_t scripts_js = {
             .uri = "/scripts.gz",
             .method = HTTP_GET,
             .handler = serve_js,
             .user_ctx = NULL
   };httpd_register_uri_handler(server, &scripts_js);
	
	
  }else{
	
    static const  httpd_uri_t styles_css = {
             .uri = "/styles.css",
             .method = HTTP_GET,
             .handler = serve_css,
             .user_ctx = NULL
   };httpd_register_uri_handler(server, &styles_css);

  static const   httpd_uri_t scripts_js = {
             .uri = "/scripts.js",
             .method = HTTP_GET,
             .handler = serve_js,
             .user_ctx = NULL
   }; httpd_register_uri_handler(server, &scripts_js);
     
  }
  
   static const httpd_uri_t logo_uri_handle = {
    	               .uri = "/LOGO.jpg",
    	               .method = HTTP_GET,
    	               .handler = JPG_LOGO_handle,
    	               .user_ctx = NULL
    };httpd_register_uri_handler(server, &logo_uri_handle );

    static const httpd_uri_t SVG_LOGO_URI = {
	 
    	               .uri = "/LOGO.svg",
    	               .method = HTTP_GET,
    	               .handler = SVG_LOGO_handle,
    	               .user_ctx = NULL
    };httpd_register_uri_handler(server, &SVG_LOGO_URI );

    static const httpd_uri_t PNG_LOGO_URI = {
	 
    	               .uri = "/LOGO.png",
    	               .method = HTTP_GET,
    	               .handler = PNG_LOGO_handle,
    	               .user_ctx = NULL
    };httpd_register_uri_handler(server, &PNG_LOGO_URI );


 static const   httpd_uri_t fileicon_png = {
             .uri = "/fileIcon.png",
             .method = HTTP_GET,
             .handler = file_icon_logo_handle,
             .user_ctx = NULL
 }; httpd_register_uri_handler(server, &fileicon_png);//
 
 
  static const   httpd_uri_t folder_icon_png = {
             .uri = "/folder.png",
             .method = HTTP_GET,
             .handler = folder_icon_logo_handle,
             .user_ctx = NULL
 }; httpd_register_uri_handler(server, &folder_icon_png);///
 
  static const   httpd_uri_t tick_png = {
             .uri = "/tick.png",
             .method = HTTP_GET,
             .handler = TICK_logo_handle,
             .user_ctx = NULL
 }; httpd_register_uri_handler(server, &tick_png);
                      
   static const   httpd_uri_t error_png = {
            .uri = "/error.png",
             .method = HTTP_GET,
             .handler = ERROR_logo_handle,
             .user_ctx = NULL
   }; httpd_register_uri_handler(server, &error_png);
         
         
     static const httpd_uri_t favicon_uri = {
        .uri      = "/favicon.ico",
        .method   = HTTP_GET,
        .handler  = favicon_get_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &favicon_uri);



      API_http_server_task();


    ////////////// //////////////UI end point /////////////////////////////////////////////////////////
    


       }else{
         ESP_LOGE("HTTP SERVER", "Failed to start server");
         server = NULL;
        
             }

    vTaskDelete(NULL);  // Delete the task once server starts
  //  return server;
  
  
 }


esp_err_t stop_webserver(httpd_handle_t server){
	
      if( HTTP_server != NULL){
		 err =  httpd_stop(HTTP_server);
		if (err == ESP_OK) {
			 HTTP_server = NULL;  
          }
		}
		
	//esp_event_handler_unregister(ESP_HTTPS_SERVER_EVENT, ESP_EVENT_ANY_ID, &http_server_event_handler);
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
          if(xTaskCreatePinnedToCore(http_server_task, "http_server_task", 3*1024, NULL, tskIDLE_PRIORITY + 4, NULL, 0)!= pdPASS) {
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
   
          if(xTaskCreatePinnedToCore(http_server_task, "http_server_task", 3192, NULL, tskIDLE_PRIORITY + 4, NULL, 0)!= pdPASS){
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