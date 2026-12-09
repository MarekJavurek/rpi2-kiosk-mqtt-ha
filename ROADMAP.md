# Roadmap

## Done

- [x] Project skeleton: CMake, LVGL 9.6, DRM + evdev, off-screen renderer
- [x] MQTT client, last will, Home Assistant discovery, remote page switching
- [x] Pages: energy flow, solar & battery, heat pump
- [x] Demo mode, `--snapshot`, `--benchmark`
- [x] systemd unit running as an unprivileged dynamic user, install script
- [x] Login helper (`scripts/set-mqtt-login.sh`) and a Node-RED example flow

## Next

- [ ] First run on the real panel: confirm DRM start-up as an unprivileged
      user, touch calibration and swipe smoothness
- [ ] Tune rendering on the real panel (render threads, 16-bit colour, a
      shorter refresh period); off-screen numbers are in the README
- [ ] Mark values as stale when they stop arriving
- [ ] Screen blanking and wake on touch (DPMS), brightness where the panel
      supports it, both controllable over MQTT
- [ ] Recover when the display is unplugged and plugged back in

## Later

- [ ] Languages other than English, with fonts that cover the needed glyphs
- [ ] Pages described in a config file instead of C++
- [ ] Tap actions that publish commands (`<prefix>/cmd/...`) back to the home
- [ ] History for the chart from the broker, so it survives a restart
- [ ] GPU rendering through LVGL's DRM/EGL backend, which would also open the
      door to real 3D scenes
- [ ] Continuous integration: build and publish page snapshots
