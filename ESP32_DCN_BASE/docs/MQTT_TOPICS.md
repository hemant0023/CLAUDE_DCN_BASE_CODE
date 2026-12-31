# MQTT topics

BASE is the setting BASE_TOPIC, default `dcn/<mac without colons>`. MAC is the address of the device in small letters with colons.

| Topic | Direction | QoS | Retained | Data | Largest length |
|---|---|---|---|---|---|
| `BASE/MAC/live_info` | out | setting QOS, 1 with STORE_AND_SEND | setting RETAIN | Live data, every PUBLISH_INTERVAL_S | No fixed limit. Over GSM 1500 bytes |
| `BASE/MAC/data` | out | as live_info | setting RETAIN | Measured values of one device, one message for each device and log group | About 200 bytes with 8 values. Over GSM 1500 bytes |
| `BASE/MAC/status` | out | 1 | yes | `{"dcn_mac":"...","state":"ONLINE"}` or OFFLINE, the last will. Switched off with ONLINE_STATE | 80 bytes |
| `BASE/MAC/get-info` | in | 1 | ignored | `{"message_id":"a1"}` | 8 KB |
| `BASE/MAC/command` | in | 1 | ignored | `{"message_id":"a2","command":"..."}` | 8 KB |
| `BASE/ack/<message_id>` | out | 1 | no | Answer to get-info and command | Over GSM 1500 bytes, then without the live data |
| `topic/sbc-alive` | in | 1 | | From the old project: a local server asks for the device information | 8 KB |

## Live data

`dcn_mac`, `time` (seconds since 1970) and the values of the live page.
`"time_valid":false`: the clock was not set. `"stored":true`: the message waited on the SD card and is sent late.

## Measured values

The log groups (GROUPS in main/DATA_LOG.c) say which values are sent and how often:

`{"group":"ALL","dcn_mac":"...","time":1798485029,"device":1,"name":"Pump house","state":"GOOD","values":{"A":4,"SV":66.5}}`

`state` is GOOD, TROUBLE or LOST. A value that could not be read is `null`. A lost device sends one message, then nothing until it
answers again. `"stored":true`: sent late from the SD card. The HTTP server gets the same text.

Over GSM live data are sent every 60 s at most. Over LoRa they are short records, see `main/LORA_PAYLOAD.h`.

## Answers

`message_id` has 1 to 40 letters, digits or `_ - . :`. A message without it is not answered.
In the address of the answer the message_id is in small letters.

`status` is RECEIVED, PROCESSING, SUCCESS, FAILED or TIMEOUT. `message` has the reason.
The last 16 commands are saved, so a command that arrives twice is not run again.
There is no command yet. The answer is FAILED with COMMAND NOT KNOWN. The commands come with the devices.

## Cloud server

It has settings and topics of its own, with client and node in every message, and it can send requests: CLOUD_SERVER.md.
