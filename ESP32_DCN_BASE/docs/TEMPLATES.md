# Ready templates

Own templates are made on the page Templates (registers) or Logic builder (inputs, outputs, timers, PWM, ADC, DAC, see PLC.md). They are saved in the flash part `templates`.

These templates come with the firmware. They cannot be changed or deleted. To change one, save a copy with another ID.
The registers come from the documents below. **None was tested with a real device.** Compare the values with the display of the device first,
and only then write values or use them for a bill.

| ID | Model | Source | Not sure |
|---|---|---|---|
| SDM630 | Eastron SDM630 | [Protocol](https://communityarchive.victronenergy.com/storage/attachments/sdm630-modbus-protocol.pdf), [total kWh](https://res.cloudinary.com/fastron-electronics/image/upload/v1625457388/Eastron%20Europe/SDM630MCT-ML_Protocol_V1.2.pdf) | |
| SDM120 | Eastron SDM120 | [Protocol](https://res.cloudinary.com/fastron-electronics/image/upload/v1625456706/Eastron%20Europe/SDM120-MODBUS_Protocol.pdf) | |
| MFM383A | Selec MFM383A | [List, not Selec's own](https://www.aggsoft.com/serial-data-logger/tutorials/modbus-data-logging/selec-mfm383a.htm) | Word order: CDAB is taken from the other Selec meters. V3, V23 and V31 are not in this list, they are taken from MFM384 |
| MFM384 | Selec MFM384 | [List, not Selec's own](https://www.aggsoft.com/serial-data-logger/tutorials/modbus-data-logging/selec-mfm384.htm) | Word order, the same |
| EM6400NG | Schneider EM6400NG, PM2100, PM2200 | [List of the iEM3000, not Schneider's own](https://aggsoft.com/serial-data-logger/tutorials/modbus-data-logging/schneider-electric-iem3000.htm) | That the addresses are the same: another list has others for the EM6436H |
| IEM3000 | Schneider iEM3000 with Modbus | The same list | Which type has which value |
| PZEM-016 | Peacefair PZEM-014, PZEM-016 | [Manual](https://rcscomponents.kiev.ua/datasheets/pzem-014_16.pdf) | |
| EM368 | Selec EM368-C | ENERGY_METER.c of the old project | |
| EM2M | Selec EM2M | The same file | |
| TRINITY | Trinity Power Pro | The same file | The demand is in kWh there, so the highest power comes from the readings |
| XY-MD02 | Temperature and humidity, SHT20 | [Manual](https://shop.cpu.com.tw/upload/2022/09/VC0096_MD02_NewVer.pdf) | |
| UT-1403 | UNITECH UT-1403 | ENERGY_METER.c of the old project | Sign of values below 0 |
| WS-AI8-420, WS-AI8-V | Waveshare Modbus RTU Analog Input 8CH | [Waveshare](https://www.waveshare.com/wiki/Modbus_RTU_Analog_Input_8CH) | |
| S-PH-01 | Seeed S-pH-01, pH and temperature | [User guide](https://cdn.shopify.com/s/files/1/0447/5633/6807/files/RS485_0-2V_pH_Sensor_S-pH-01_-_User_Guide_v2.0.pdf) | |
| S-EC-01 | Seeed S-EC-01, conductivity, TDS, salinity | [Manual](https://www.farnell.com/datasheets/3766098.pdf) | |
| WTVB01 | WitMotion WTVB01-485, vibration | [Manual](https://www.sensor-test.de/assets/Fairs/2025/ProductNews/PDFs/USER-MANUAL-WTVB01-485.pdf) | The manual gives speed, displacement and frequency as whole numbers. Compare them with the program of the maker |
| WT-GYRO | WitMotion sensors with their standard Modbus protocol, gyroscope and tilt | [Protocol](https://cdn.robotshop.com/rbm/f83835f4-5e29-4ee0-9cc2-e49300031503/5/53734f08-7d97-497f-87d3-5f2e8c31c91c/080c7b4a_modbus-communication-protocol.pdf) | The high precision types have another protocol |
| DTB | Delta DTB | [Manual, page 11](https://www.manualslib.com/manual/626787/Delta-Dtb4824.html?page=11), page 12 | |
| WATER | Water controller of this device, PORT "BOARD" | WATER.md | |
| PID500 | Selec PID500 | [Address book](https://www.enika.cz/data/files/produkty/komponenty/mereni-a-regulace/PID500-U-Modbus_address_book%20(4).pdf) | Function codes and word order: the text of the file was hard to read |
| EM4M | Selec EM4M | [Register list in ESPHome](https://api-docs.esphome.io/selec__meter__registers_8h_source), it agrees with the EM2M too | |
| NF29 | Trinity NF29 | [List, not Trinity's own](https://www.aggsoft.com/modbus-data-logging/trinity.htm) | |
| LM1340 | Rishabh Rish LM 1340 | [Manual](https://rishabh.co.in/uploads/product/rish-lm-1340-99/ID-LM1340.pdf) | |
| MT4W | Autonics MT4W, a panel meter for V or A, not an energy meter | [Manual](https://core.instrumart.com/assets/Autonics-MT4N-commmanual.pdf) | |
| AUTONICS-TK | Autonics TK4S, TK4M, TK4H, TK4L | [Manual](https://core.instrumart.com/assets/Autonics-TK-communication-manual.pdf) | |
| NIPPON-NC | Nippon NC2438 to NC2838 | [Manual, page 95](https://www.manualslib.com/manual/3960773/Nippon-Nc2438.html?page=95) | |
| TAIE-FY | TAIE FY400 to FY900 | [Protocol](https://www.academia.edu/38178546/Comm_Protocol_modbus) | |
| OMRON-E5CC | Omron E5CC, E5EC, E5AC | [Manual, page 98](https://www.manualslib.com/manual/1475922/Omron-E5cc.html?page=98) | |
| PTA8D08 | Eletechsup PTA8D08, PT100 | [Manual](https://manuals.plus/ae/1005004974414347) | |
| QDW90A | Pressure QDW90A | [Protocol](https://taphome.com/compatibility/devices/general-qdw90a-pressure-transmitter/manufacturer/modbus-protocol.pdf) | |
| PM200 | Level in the liquid, PM200 | [Manual](https://aws.robu.in/wp-content/uploads/2024/06/21-PM200-Series-Inputting-Type-Liquid-Level-Transmitter-User-Manual485-type.pdf) | |
| ULTRASONIC-A01 | Ultrasonic level A01, 750 cm | [Manual](https://core-electronics.com.au/attachments/localcontent/RS485-750cm-Ultrasonic-Level-Sensor_9583269e7ee.pdf) | |
| L-MAG | Electromagnetic flow meter L-MAG | [Protocol](https://ar.silverinstruments.com/uploads/file/electromagnetic-flow-meter-modbus-communication.pdf) | Word order |
| TUF-2000 | Ultrasonic flow meter TUF-2000 | [Manual, page 21](https://www.manualslib.com/manual/1185299/Oem-Tuf-2000f.html?page=21) | Word order of the numbers with a point |
| SEN0680 | DFRobot SEN0680, dissolved oxygen | [Wiki](https://wiki.dfrobot.com/sen0680/docs/21672) | |
| S-PH-ORP-01A | Seeed S-pH&ORP-01A | [Manual](https://files.seeedstudio.com/products/100050803/res/RS485%20pH,%20ORP%20and%20Temperature%20Sensor%20User%20Manual.pdf) | |
| RS-ORP-N01 | Renke RS-ORP-N01 | [Manual](https://aws.robu.in/wp-content/uploads/2024/06/19-RS-ORP-N01-2-Industrial-ORP-Transmitter-Type-485-Manual.pdf) | |
| S-DTS210-01 | Seeed S-DTS210-01, turbidity | [Manual](https://files.seeedstudio.com/products/SenseCAP/101990793/Industrial%20Turbidity%20Sensor%20User%20Manual.pdf) | |
| SEN0712 | DFRobot SEN0712, residual chlorine | [Wiki](https://wiki.dfrobot.com/sen0712/docs/23346) | |
| SEN0659 | DFRobot SEN0659, CO2 | [Wiki](https://wiki.dfrobot.com/sen0659/docs/20329) | |
| SEEED-O2 | Seeed RS485 O2 | [Data sheet](https://files.seeedstudio.com/products/100046309/res/Data%20sheet%20for%20RS485%20Oxygen%20Concentration%20O2%20Sensor.pdf) | |
| H2SWS | Renke H2SWS, H2S | [Manual](https://aws.robu.in/wp-content/uploads/2024/06/33-Hydrogen-Sulphide-Temperature-and-Humidity-Transmitter-485-User-Manual.pdf) | |
| RS-FSXCS | Renke RS-FSXCS, weather station | [Manual](https://www.switchdoc.com/wp-content/uploads/2023/02/RS-FSXCS-N01-3-Manual-for-Ultrasonic-Integrated-Weather-Station.pdf) | |
| SEN0483 | DFRobot SEN0483, wind speed | [Wiki](https://wiki.dfrobot.com/sen0483/docs/20112) | |
| SEN0482 | DFRobot SEN0482, wind direction | [Wiki](https://wiki.dfrobot.com/sen0482/docs/19708) | |
| RS-ZS-N01 | Renke RS-ZS-N01, noise | [Manual](https://aws.robu.in/wp-content/uploads/2024/06/4-Noise-transmitter-485.pdf) | |
| SEN0644 | DFRobot SEN0644, light | [Wiki](https://wiki.dfrobot.com/sen0644/docs/19609) | |
| S-SOIL-MT-02 | Seeed S-Soil MT-02 | [Manual](https://files.seeedstudio.com/products/101990668/res/Soil%20Moisture%20%26%20Temperature%20Sensor%20User%20Manual-S-Soil%20MT-02%20v2.0.pdf) | The manual has two scales for the moisture |
| QL-MT01 | Weighing transmitter QL-MT01 | [Manual](https://cdn.shopify.com/s/files/1/0714/2496/6869/files/QL-MT01___V1.0.pdf) | |
| DHR | Hinson DHR, laser distance | [Manual](https://a.storyblok.com/f/298593/x/f1e34f615f/dhr-distance-measuring-sensor-manual-20251119.pdf) | |
| BOARD-IO | Pins C1 to C16 of this device, PORT "BOARD" | IO_PINS.c | |

**No register list was found** for Multispan, Selec EM306, Selec PID330 and the TC series, the Autonics energy meter, Autonics THD and Winsen ZCE04B.
Their entry in the setup is "own registers": enter the registers from the manual of the device. "Selec EM38" is read as EM368-C.

If the values are implausible, set WORD_ORDER of the device to the other order, CDAB or ABCD.

## A sensor with 4-20 mA or 0-10 V

The board has no analogue input that was found in its drawing, so such a sensor needs an analogue input module on RS485. The template
WS-AI8-420 gives the current in mA. To show the real value, change the point in the device: LABEL, UNIT, SCALE and OFFSET. The register is in 0.001 mA:

    SCALE  = (value at 20 mA - value at 4 mA) / 16000
    OFFSET = value at 4 mA - 4000 * SCALE

Example, pressure 0 to 10 bar: `{"NAME":"AI1","LABEL":"Pressure","UNIT":"bar","SCALE":0.000625,"OFFSET":-2.5,"DECIMALS":2}`.
Under 3.6 mA the wire is broken or the sensor is defective: the value has the state ERROR.
