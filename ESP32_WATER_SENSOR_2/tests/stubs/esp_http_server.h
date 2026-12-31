#pragma once
#include <stddef.h>
#include "esp_err.h"
typedef void* httpd_handle_t;
typedef enum {HTTP_GET,HTTP_POST,HTTP_OPTIONS,HTTP_PUT,HTTP_DELETE} httpd_method_t;
typedef struct {size_t content_len; const char *uri; httpd_method_t method;} httpd_req_t;
typedef struct { const char *uri; httpd_method_t method; esp_err_t (*handler)(httpd_req_t*); } httpd_uri_t;
enum {HTTPD_500_INTERNAL_SERVER_ERROR, HTTPD_400_BAD_REQUEST, HTTPD_404_NOT_FOUND};
esp_err_t httpd_resp_send_err(httpd_req_t*,int,const char*);
esp_err_t httpd_resp_set_type(httpd_req_t*,const char*);
esp_err_t httpd_resp_set_hdr(httpd_req_t*,const char*,const char*);
esp_err_t httpd_resp_sendstr(httpd_req_t*,const char*);
esp_err_t httpd_resp_send(httpd_req_t*,const char*,size_t);
int httpd_req_recv(httpd_req_t*,char*,size_t);
esp_err_t httpd_register_uri_handler(httpd_handle_t,const httpd_uri_t*);
esp_err_t httpd_unregister_uri_handler(httpd_handle_t,const char*,httpd_method_t);
size_t httpd_req_get_url_query_len(httpd_req_t*);
esp_err_t httpd_req_get_url_query_str(httpd_req_t*,char*,size_t);
esp_err_t httpd_query_key_value(const char*,const char*,char*,size_t);
