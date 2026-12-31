# See the build system documentation in IDF programming guide
# for more information about component CMakeLists.txt files.

idf_component_register(
    SRCS
        # base system
        "main.c" "HTTP_SERVER.c" "keep_alive.c" "HEAP_DEBUG.c" "aes.c"
        "MDNS_CONFIGURATION.c" "WIFI_CONFIGURATION.c" "I2C_CONFIGURATION.c" "RTC_CONFIGURATION.c"
        "CUSTUM_NVS_CONFIGURATION.c" "GPIO_CONFIGURATION.c" "UART_CONFIGURATION.c" "DCN_CONFIGURATION.c"
        "DATA_CONVERSION_HELPER.c" "JSON_HELPER.c" "SD_CARD.c" "SD_CARD_HTTP.c" "TCA9555_GPIO_EXT.c" "CZAR_MODBUS.c"
        "JWT_AUTH.c" "USERS_CONFIGURATION.c" "USERS_AUTH_API.c"
      
        # FCC: LCD
        "LCD_DISPLAY.c" "OLED_DISPLAY_SD1306.c"
      
        # FCC: web interface, logs
        "FCC_API.c" "ACTIVITY_LOG.c" "REMOTE_DEBUG.c" "FCC_SYSTEM.c" "FCC_DISPLAY.c" "FCC_NETWORK.c" "FCC_OTA.c" "UPDATE_QUEUE.c"
        # dispenser: configuration, web pages, control, reports
        "DISPENSER_CONFIG.c" "DISPENSER_HTTP.c" "DISPENSER_CONTROL.c" "DISPENSER_REPORT.c" "DISPENSER_REPORT_FILE.c"
        # dispenser protocols, one per company
        "DISPENSER_DRIVER.c" "PROTOCOL_CZAR.c" "PROTOCOL_CZAR_REPORTS.c" "PROTOCOL_TOKHEIM.c" "PROTOCOL_GILBARCO.c"
        # tank and probe
        "RFBytes_ATG.c" "FCC_TANK_MANAGER.c" "FCC_TANK_CHECK.c" "FCC_TANK_STOCK.c"
        # payments (rules in components/FCC_PAYMENT)
        "FCC_PAYMENT_LINK.c"
        # cloud: MQTT topics, way of the messages (WiFi, GSM or LoRa), web service
        "CLOUD_ROUTER.c" "COMM_MANAGER.c" "MQTT.c" "COMM_GSM.c" "COMM_LORA.c" "LORA_PAYLOAD.c" "CLOUD_HTTP.c"
    INCLUDE_DIRS  "."
    EMBED_TXTFILES "certs/servercert.pem"
                   "certs/prvtkey.pem"
                   "server_certs/ca_cert.pem"
                   "server_certs/ca_ota.pem"
                   "server_certs/sbc_cert.pem"
)

spiffs_create_partition_image(storage ../SERVER FLASH_IN_PROJECT)
