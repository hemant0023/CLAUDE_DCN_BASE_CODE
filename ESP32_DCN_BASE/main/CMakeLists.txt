# See the build system documentation in IDF programming guide
# for more information about component CMakeLists.txt files.

idf_component_register(
    SRCS
        # base system
        "main.c" "HTTP_SERVER.c" "keep_alive.c" "HEAP_DEBUG.c"
        "MDNS_CONFIGURATION.c" "WIFI_CONFIGURATION.c" "ETHERNET_CONFIGURATION.c" "I2C_CONFIGURATION.c" "RTC_CONFIGURATION.c"
        "CUSTUM_NVS_CONFIGURATION.c" "GPIO_CONFIGURATION.c" "UART_CONFIGURATION.c" "MODBUS_CONFIGURATION.c" "CUSTUM_EVENT.c" "DEVICE_IDENTITY.c" "CERT_FILES.c" "DCN_CONFIGURATION.c"
        "DATA_CONVERSION_HELPER.c" "JSON_HELPER.c" "SD_CARD.c" "SD_CARD_HTTP.c" "TCA9555_GPIO_EXT.c"
        "JWT_AUTH.c" "USERS_CONFIGURATION.c" "USERS_AUTH_API.c"
      
        # FCC: LCD
        "LCD_DISPLAY.c" "OLED_DISPLAY_SD1306.c"
      
        # FCC: web interface, logs
        "SETTINGS_TABLE.c" "SETTINGS_TOPICS.c" "SETTINGS_API.c" "SETTINGS_BACKUP.c" "DCN_API.c" "ACTIVITY_LOG.c" "REMOTE_DEBUG.c" "FCC_SYSTEM.c" "SYSTEM_STATUS.c" "FCC_DISPLAY.c" "FCC_NETWORK.c" "FCC_OTA.c" "UPDATE_QUEUE.c" "ALARMS.c" "SMTP_CLIENT.c" "LOGO.c"
        # connected devices
        "APP_DEVICE.c" "DEVICE_TEMPLATE.c" "DEVICE_SCAN.c" "DEVICE_STORE.c" "DATA_LOG.c" "BATCH.c" "MODBUS_TCP.c" "CALCULATION.c" "ENERGY_METER.c" "SENSOR.c" "PID_CONTROLLER.c"
        "SETUP_MENU.c" "IO_PINS.c" "SLAVE_ALARM.c"
        # logic programs, like in a PLC
        "LOGIC.c" "LOGIC_PROGRAM.c" "LOGIC_ENGINE.c" "LOGIC_IO.c" "ANALOG_CHIPS.c"
        # water controller
        "PUMP_CONTROL.c" "PUMP_LOGIC.c" "PUMP_BOARD.c" "PUMP_ULTRASONIC.c"
        # cloud: MQTT topics, way of the messages (WiFi, GSM or LoRa), web service
        "CLOUD_ROUTER.c" "COMM_MANAGER.c" "MQTT.c" "COMM_GSM.c" "COMM_LORA.c" "LORA_SX1262.c" "LORA_UART.c" "LORA_PAYLOAD.c" "STORE_DATA.c" "CLOUD_HTTP.c" "CLOUD_SERVER.c" "CLOUD_REMOTE.c"
    INCLUDE_DIRS  "."
    EMBED_TXTFILES "RESCUE.html"
)

# CLOUD_REMOTE.c makes a request without a socket, it needs the private header of the web server
idf_component_get_property(WEB_SERVER_DIR esp_http_server COMPONENT_DIR)
set_source_files_properties("CLOUD_REMOTE.c" PROPERTIES INCLUDE_DIRECTORIES
    "${WEB_SERVER_DIR}/src;${WEB_SERVER_DIR}/src/port/esp32;${WEB_SERVER_DIR}/src/util")

spiffs_create_partition_image(storage ../SERVER FLASH_IN_PROJECT)
