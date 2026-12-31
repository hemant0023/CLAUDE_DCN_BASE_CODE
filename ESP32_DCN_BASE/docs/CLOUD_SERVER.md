# Cloud server: messages between the DCN and the server

The server does not exist yet. This document is what it has to understand. One server has many clients (customers), each client has many nodes (DCN devices). End users of a client see only the nodes of this client, and handle them from the server.

The MQTT broker and the HTTP server on the pages MQTT and HTTP are the DCN's own connections and have nothing to do with this one. Their messages: `MQTT_TOPICS.md`.

## Settings on the DCN (page Cloud server)

| Setting | Meaning for the server |
|---|---|
| `CLIENT_ID` | The customer. The same for all nodes of one customer |
| `CLOUD_DEVICE_ID` | The node. Different for each DCN, default `DCN_` and the MAC address |
| `PROTOCOL` | MQTTS (recommended, requests arrive at once) or HTTPS |
| `SERVER_URL`, `PORT` | Name of the server. HTTPS: with the path |
| `USER_NAME`, `SECRET` | Login of the node at the server. HTTPS: Basic, or without USER_NAME `Authorization: Bearer SECRET` |
| `BASE_TOPIC` | First part of the topics, default `dcn`. MQTTS only |
| `REMOTE_USER` | User ID of the DCN. Requests of the server get the rights of this user. Empty: nothing can be asked or changed from the server |
| `SYNC_INTERVAL_S` | Time between two `live` messages. HTTPS: the server can give a request only as an answer to a message, so this is also the longest wait |
| `KEEP_ALIVE_S`, `TIMEOUT_MS`, `MAX_RETRY`, `VERIFY_SERVER` | Connection |

Both ways use TLS always. The CA certificate is only needed when the server has an authority of its own.

## Form of every message

`{"type":"...","client":"CLIENT_ID","node":"CLOUD_DEVICE_ID", ...}`

- MQTTS: topic `BASE_TOPIC/CLIENT_ID/CLOUD_DEVICE_ID/type`, QoS 1. The MQTT client ID is `CLOUD_DEVICE_ID` (the test button adds `-test`). MQTT 3.1.1.
- HTTPS: POST to SERVER_URL, headers `X-Client-Id` and `X-Device-Id` with the same two values. The answer must be 200 to 299, or the DCN sends the message again.

**Check `client` and `node` against the login of the node.** A node must not write for another node. With MQTTS, let the broker allow each login only `BASE_TOPIC/CLIENT_ID/CLOUD_DEVICE_ID/#`.

## Messages of the node

| Type | When | Content | Retained |
|---|---|---|---|
| `status` | At connect, at a planned end, and by the broker when the node is gone (last will) | `"state":"ONLINE"` or `"OFFLINE"` | Yes |
| `node` | After connecting and after each saved setting | `about`: DATA of GET `/about`. `devices`: DATA of GET `/devices`, the list of slaves with type, port, address and template | Yes |
| `device` | After `node`, one for each slave. Topic `.../device/NUMBER` | DATA of GET `/devices/live?DEVICE=NUMBER`: names, labels, units, decimals, limits and present values of its points | Yes |
| `live` | Every SYNC_INTERVAL_S | State of the DCN | No |
| `data` | As the log groups say (page Report config) | Measured values of one slave, see below | No |
| `answer` | After a request | `id`, `status`, `body` | No |
| `poll` | HTTPS only, after answers | Nothing. Asks for more requests | |

HTTPS has no `status`: a node is offline when nothing came for about 3 times SYNC_INTERVAL_S.

The server learns everything about a node from `node` and `device`, so nothing about it has to be typed in at the server. When a slave is not in the list `devices.ITEMS` any more, it was deleted, also if an old retained `device/NUMBER` is still there.

Example of `data`:

`{"type":"data","client":"acme","node":"DCN_A0B1C2D3E4F5","group":"ALL","dcn_mac":"a0:b1:c2:d3:e4:f5","time":1798650000,"device":1,"name":"Main meter","state":"GOOD","values":{"KWH":1204.5,"V1":231.2}}`

- `time`: seconds since 1970, UTC. `"time_valid":false`: the clock of the DCN was not set.
- `state`: GOOD, TROUBLE or LOST. A value that could not be read is `null`.
- `"stored":true`: it waited on the SD card while the server was away, and comes late. Sort by `time`, not by arrival.
- `live` and `data` can arrive twice. Keep one for each node, device, group and time.

## Requests of the server

The end user can do everything from the server that the web pages of the DCN do, because a request uses the same addresses (`API.md`, all below `/api/v1`), the same checks and the same answers.

`{"id":"a1","method":"PUT","path":"/devices/1","body":{...},"user":"anna@acme.com"}`

| Field | Meaning |
|---|---|
| `id` | 1 to 40 letters, digits or `_ - . :`. New for each request |
| `method` | GET, POST, PUT, DELETE |
| `path` | Address without `/api/v1`, with `?` parts |
| `body` | JSON, as in API.md. Not for GET |
| `user` | Name of the end user, for the activity log of the DCN |

- MQTTS: publish it to `BASE_TOPIC/CLIENT_ID/CLOUD_DEVICE_ID/request`, QoS 1, **not retained**. A retained request is ignored.
- HTTPS: put it into the answer to `status`, `live`, `data`, `node`, `device` or `poll`: `{"requests":[{...},{...}]}`. The DCN sends an `answer` for each one, then `poll`. The answer of the server to an `answer` is not read, so put no requests there.

Answer: `{"type":"answer","client":"...","node":"...","id":"a1","status":200,"body":{...}}`. `status` is the HTTP number and `body` the JSON of the API. Text and CSV come as a string.

| status | Meaning |
|---|---|
| 200, 201 | Done |
| 202 | It takes longer: `body.DATA.JOB` is the number. Ask GET `/jobs/NUMBER` until STATE is DONE or FAILED |
| 400, 404, 409 | Refused, `body.ERROR.REASON` says why |
| 403 | REMOTE_USER is empty, cannot log in or lacks the right, or the address is not possible from the server |
| 409 with CODE `CLOUD` | A change with this `id` was here already. It is not run again |
| 413 | Answer longer than 64 KB. Read it in parts, for example `/files/page` |
| 503, 504 | Busy, or no answer within 15 s. After 504 read the state before trying again |

- An answer can arrive twice. The first one with an `id` counts.
- A request may have up to 32 KB of body.
- Not possible from the server: login, first setup, and sending files (firmware, logo). The DCN fetches updates itself: PUT `/update/settings`, POST `/update/search`, POST `/update/install`.
- Batches ask for the password of REMOTE_USER (`USER_PASSWORD`), like on the pages. Let the end user type it. Do not store it.
- Each change is in the activity log of the DCN: `CLOUD_REQUEST`, REMOTE_USER, address, status and `user`.

Useful first requests: GET `/devices/live` (values now), GET `/templates/ID` (registers), GET `/batches`, GET `/files?PATH=/sdcard/...` and `/files/page` (records on the SD card), GET `/system-status`, POST `/devices/command` (write a value), POST `/devices/comm-reset`.

## What the server needs

1. **Clients**: `CLIENT_ID`, name.
2. **Nodes**: client, `CLOUD_DEVICE_ID`, own login for each node, last `status`, last `node` and `device` messages.
3. **End users**: client, login, role at the server, and the nodes they may see. The DCN knows only REMOTE_USER, so the server decides who may ask for what. Check client and node of the end user before each request.
4. **Values**: node, device, time, values. Made from `data`, with units and labels from `device`.
5. **Requests**: `id`, node, user, time, status, answer. No answer within about 30 s: show "no answer".

Pages for the end user can be built from `device`: the points have name, label, unit, decimals and WRITE.

## Checked

In the emulator with a small test server over HTTPS and with the broker Mosquitto over MQTTS: all types, wrong and repeated requests, a request of 30 KB, server away and back, 400 requests with the same free memory after them. Not with a real cloud server, and not on a real board.

TODO: CONFIRM: one REMOTE_USER for each DCN, and the server decides about its own end users.
