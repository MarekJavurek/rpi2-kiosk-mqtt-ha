# rpi2-kiosk-mqtt-ha

A native touch dashboard for home energy data, built for a Raspberry Pi 2 with
an HDMI touch display. It is written in C++ with [LVGL](https://lvgl.io), draws
straight to the screen through Linux DRM/KMS and gets its values over MQTT, for
example from Home Assistant.

No browser, no X11, no Wayland: the whole thing is one small binary that starts
in a couple of seconds and is comfortable on a 900 MHz board with 1 GB of RAM.

| Energy flow | Solar & battery | Heat pump |
| --- | --- | --- |
| ![Energy flow](docs/screenshots/energy-flow.png) | ![Solar and battery](docs/screenshots/solar-battery.png) | ![Heat pump](docs/screenshots/heat-pump.png) |

## Features

- Three swipeable pages: live energy flow, solar and battery with a rolling
  chart, and heat pump efficiency (COP, electricity in, heat out, temperatures).
- Layout designed for 1024x600 and scaled to the connected panel (800x480,
  1280x800 and others).
- MQTT client with automatic reconnect, last will, remote page switching and
  Home Assistant discovery of the kiosk itself.
- Configuration only through environment variables. No addresses or
  credentials in the repository or in the binary.
- Waits for the display and picks up the touchscreen on its own, including one
  plugged in later.
- Demo mode with animated sample data, plus `--snapshot` and `--benchmark`,
  which need neither a display nor a broker.

## Hardware

- Raspberry Pi 2 Model B. Newer boards work too; the build targets the Pi 2's
  ARMv7 CPU automatically and falls back to generic flags elsewhere.
- Any HDMI display. A USB (HID) touch panel is optional.
- Wired network. The Pi 2 has no Wi-Fi; add a USB adapter if you need it.
- Raspberry Pi OS Lite (32-bit). No desktop required.

## Quick start

On the Raspberry Pi:

```sh
sudo apt-get install -y git
git clone https://github.com/MarekJavurek/rpi2-kiosk-mqtt-ha.git
cd rpi2-kiosk-mqtt-ha
sudo scripts/install.sh
```

The script installs the build tools, compiles the kiosk (LVGL is fetched during
the first build, which takes a while on a Pi 2), installs `/usr/local/bin/kiosk`
and a `kiosk.service`, and creates `/etc/kiosk/kiosk.env`.

Then set the broker address and login. The script asks for them, stores them in
`/etc/kiosk/kiosk.env`, switches demo mode off and restarts the service; the
password is typed at a hidden prompt:

```sh
sudo scripts/set-mqtt-login.sh
journalctl -u kiosk -f
```

Everything else (topic prefix, gauge scaling, start page) can be edited in
`/etc/kiosk/kiosk.env` directly, followed by `sudo systemctl restart kiosk`.

To see the dashboard before any data exists, set `KIOSK_DEMO=1`.

## Feeding it data

The kiosk subscribes to `<prefix>/state/#` and shows plain numeric payloads:

```sh
mosquitto_pub -r -t kiosk/state/pv_power -m 4250
mosquitto_pub -r -t kiosk/state/battery_soc -m 78
```

All keys, units and sign conventions are listed in [docs/topics.md](docs/topics.md).
Two ready-made ways to publish Home Assistant entities to those topics:

- [examples/home-assistant](examples/home-assistant): an automation,
- [examples/node-red](examples/node-red): an importable Node-RED flow.

Any other MQTT client works just as well.

Create a dedicated broker user for the kiosk rather than sharing one with
another client.

## Configuration

Set in `/etc/kiosk/kiosk.env`; see [config/kiosk.example.env](config/kiosk.example.env).

| Variable | Default | Purpose |
| --- | --- | --- |
| `KIOSK_MQTT_HOST` | *(empty)* | Broker host name or address |
| `KIOSK_MQTT_PORT` | `1883` | Broker port |
| `KIOSK_MQTT_USER`, `KIOSK_MQTT_PASSWORD` | *(empty)* | Broker credentials |
| `KIOSK_MQTT_PREFIX` | `kiosk` | Topic prefix |
| `KIOSK_MQTT_CLIENT_ID` | `rpi2-kiosk` | Client id, also the Home Assistant device id |
| `KIOSK_MQTT_OBSERVER` | `0` | Only read values and publish nothing; for a second instance such as the simulator |
| `KIOSK_HA_DISCOVERY` | `1` | Announce the kiosk through MQTT discovery |
| `KIOSK_HA_DISCOVERY_PREFIX` | `homeassistant` | Discovery prefix |
| `KIOSK_DEVICE_NAME` | `Kiosk` | Device name shown in Home Assistant |
| `KIOSK_DRM_DEVICE` | `auto` | DRM device, e.g. `/dev/dri/card0` |
| `KIOSK_TOUCH_DEVICE` | `auto` | Touch device, e.g. `/dev/input/event0` |
| `KIOSK_DEMO` | `0` | Show sample data instead of MQTT |
| `KIOSK_START_PAGE` | `1` | Page shown after start |
| `KIOSK_PV_PEAK_W` | `10000` | Full scale of the solar gauge |
| `KIOSK_HP_MAX_HEAT_W` | `12000` | Full scale of the heat pump bars |
| `KIOSK_COP_MAX` | `6` | Full scale of the COP gauge |
| `KIOSK_CHART_MINUTES` | `60` | Time span of the rolling chart |

## Without the hardware

The off-screen renderer works on any Linux machine, which is handy for working
on the UI and is how the screenshots above were made:

```sh
cmake -S . -B build -DKIOSK_BACKEND=none -DKIOSK_WITH_MQTT=OFF
cmake --build build -j
build/kiosk --snapshot shots --size 800x480   # writes shots/page-N.bmp
build/kiosk --benchmark                       # software render timings
```

`-DKIOSK_BACKEND=sdl` builds a desktop simulator window instead (needs SDL2:
`libsdl2-dev` on Debian, `sdl2` and `mosquitto` from Homebrew on macOS); the
mouse acts as the touchscreen:

```sh
cmake -S . -B build-sim -DKIOSK_BACKEND=sdl
cmake --build build-sim -j
build-sim/kiosk --demo                      # sample data

cp config/kiosk.example.env kiosk-sim.env   # *.env files are git-ignored
# in kiosk-sim.env: KIOSK_MQTT_OBSERVER=1 and a client id of its own
KIOSK_ENV_FILE=kiosk-sim.env sh scripts/set-mqtt-login.sh
build-sim/kiosk --env-file kiosk-sim.env    # live data from your broker
```

## Performance

Measured on a Raspberry Pi 2 Model B (Rev 1.1) with `build/kiosk --benchmark`:
software rendering, NEON, one render thread, 32-bit colour.

| Panel | Full page redraw | Frame during a swipe | Frame of the flow animation |
| --- | --- | --- | --- |
| 800x480 | 10-16 ms | 15 ms | 3.5 ms |
| 1024x600 | 16-23 ms | 22 ms | 3.8 ms |
| 1280x800 | 21-33 ms | 30 ms | 4.2 ms |

These are render times only; presenting the frame to the display comes on top.
The refresh period is 33 ms (30 fps). The first build takes about 8 minutes on
a Pi 2, plus the LVGL download.

## Build options

| CMake option | Default | Purpose |
| --- | --- | --- |
| `KIOSK_BACKEND` | `drm` | `drm`, `sdl` or `none` |
| `KIOSK_WITH_MQTT` | `ON` | Build the MQTT client (libmosquitto) |
| `KIOSK_DRAW_UNITS` | `1` | Software render threads |
| `KIOSK_NEON` | `ON` on ARMv7 | LVGL's NEON blending routines |
| `KIOSK_CPU_FLAGS` | Pi 2 flags on ARMv7 | CPU tuning flags |
| `KIOSK_PERF_MONITOR` | `OFF` | FPS / CPU overlay |
| `KIOSK_LVGL_TAG` | `v9.6.0` | LVGL release to fetch |
| `KIOSK_LVGL_DIR` | *(empty)* | Use an existing LVGL checkout |

## Layout of the code

```
src/main.cpp            start-up, command line, main loop
src/config.*            KIOSK_* environment variables
src/data_store.*        thread-safe values shared by MQTT and the UI
src/mqtt_client.*       libmosquitto client, discovery, page control
src/demo_source.*       sample data for demo mode and snapshots
src/platform/           DRM + evdev, SDL and off-screen backends
src/ui/ui.cpp           status bar, swipe container, timers
src/ui/page_*.cpp       one file per page
src/ui/common.*         colours, scaling, gauges, stat cards
lv_conf.h               LVGL configuration
```

A page only turns a snapshot of values into widgets; it never touches MQTT. To
add one, write `src/ui/page_<name>.cpp` with a `page_<name>_create()` function,
declare it in `src/ui/ui.h` and add it to the `factories` list in `src/ui/ui.cpp`.

## Troubleshooting

- **`display: none connected yet, waiting...`** The kiosk starts before the
  screen is detected and continues as soon as it appears. Check the HDMI cable
  and the display's power.
- **`cannot set up /dev/dri/card0`** Another program owns the screen. Stop any
  desktop session or other kiosk first.
- **Touch does not react.** Check that the panel's USB cable is connected and
  that it shows up in `cat /proc/bus/input/devices`. Set `KIOSK_TOUCH_DEVICE`
  if the wrong device is picked.
- **Red `MQTT` warning in the status bar.** The broker is unreachable or
  refused the login; the reason is in `journalctl -u kiosk`.
- **Is the login right, and is anything arriving?** `kiosk --check-mqtt` connects
  as a silent observer, prints the reason if the broker refuses it and lists the
  values it received. It works without a display. Run it with the service's
  settings:
  `sudo systemd-run --quiet --wait --pipe -p EnvironmentFile=/etc/kiosk/kiosk.env /usr/local/bin/kiosk --check-mqtt`
- **Everything shows `--`.** Nothing has been published under
  `<prefix>/state/` yet, or it was not retained.

See [ROADMAP.md](ROADMAP.md) for what is planned.
