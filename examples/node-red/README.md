# Node-RED example

`kiosk-publish.json` is a small flow that feeds the kiosk from Home Assistant:
every two seconds a function node reads entity states and publishes the ones
that changed to `kiosk/state/<key>` (retained), and all of them once a minute.

1. In Node-RED choose **Import** and select `kiosk-publish.json`. It arrives as a
   new tab and does not touch existing flows.
2. Open the function node and put your own entity ids into the `MAP` table.
   Use a factor of `-1` where the sign is the other way round (see
   [docs/topics.md](../../docs/topics.md)).
3. Point the **MQTT broker** config node at your broker, or replace it with the
   one you already have, and deploy.

It needs [node-red-contrib-home-assistant-websocket](https://github.com/zachowj/node-red-contrib-home-assistant-websocket)
with **Enable global context store** ticked in the Home Assistant server node.
