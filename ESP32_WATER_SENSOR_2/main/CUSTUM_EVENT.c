/*
 * CUSTUM_EVENT.c
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */


 

    esp_event_loop_args_t args = {
        .queue_size = 8,
        .task_name = "SBC_EVENT",
        .task_stack_size = 4 * 1024,
        .task_core_id = tskNO_AFFINITY,
        .task_priority = tskIDLE_PRIORITY + 3
     };                                               
     
     
     
  err =  esp_event_loop_create(&args,&main_event_handle);
  if(err == ESP_OK){
     ESP_LOGI("app_main", "Event loop created successfully.");
  }else{
     ESP_LOGI("app_main", "Failed to create event loop: %s", esp_err_to_name(err));
       }
 
  err = esp_event_handler_instance_register_with(main_event_handle,MAIN_EVENT_BASE,ESP_EVENT_ANY_ID,main_event_handler,NULL,NULL);
  if(err == ESP_OK){
	  esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,WIFI_STARTED,NULL,0,portMAX_DELAY);    
  }else{
	   ESP_LOGI("app_main", "Failed to create event _handler_instance_registe  loop: %s", esp_err_to_name(err));
  }