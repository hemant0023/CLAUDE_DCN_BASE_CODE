#pragma once
#define ESP_LOGI(t,...) do { (void)(t); } while(0)
#define ESP_LOGW(t,...) ESP_LOGI(t,__VA_ARGS__)
#define ESP_LOGE(t,...) ESP_LOGI(t,__VA_ARGS__)
#define ESP_LOGD(t,...) ESP_LOGI(t,__VA_ARGS__)
