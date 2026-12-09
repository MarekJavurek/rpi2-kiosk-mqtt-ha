# MQTT topics

Everything lives under one prefix, `kiosk` by default (`KIOSK_MQTT_PREFIX`).

## Values shown on the dashboard

Publish plain numbers, **retained**, to `<prefix>/state/<key>`. Retained matters:
the kiosk then has every value the moment it connects, instead of showing
placeholders until the next change.

```
kiosk/state/pv_power        4250
kiosk/state/battery_soc     78
```

A value that is not published simply shows `--`. A payload that is not a number
(for example `unavailable` or `unknown`) clears the value, so the dashboard
never keeps displaying a reading that the source has lost.

| Key | Unit | Meaning |
| --- | --- | --- |
| `pv_power` | W | Solar production |
| `pv_energy_today` | kWh | Solar yield today |
| `battery_soc` | % | Battery state of charge |
| `battery_power` | W | **Positive = charging**, negative = discharging |
| `grid_power` | W | **Positive = import**, negative = export |
| `grid_import_today` | kWh | Energy bought today |
| `grid_export_today` | kWh | Energy sold today |
| `house_power` | W | Total consumption of the house |
| `house_energy_today` | kWh | Consumption today |
| `hp_power_in` | W | Heat pump electrical input |
| `hp_power_out` | W | Heat pump heat output |
| `hp_cop` | - | Coefficient of performance. Optional: computed from `hp_power_out / hp_power_in` when missing |
| `hp_energy_in_today` | kWh | Heat pump electricity used today |
| `hp_energy_out_today` | kWh | Heat delivered today |
| `hp_flow_temp` | °C | Flow (supply) water temperature |
| `hp_return_temp` | °C | Return water temperature |
| `dhw_temp` | °C | Domestic hot water temperature |
| `outdoor_temp` | °C | Outdoor temperature (also shown in the status bar) |

If your inverter reports battery or grid power with the opposite sign, flip it
before publishing.

Derived on the kiosk:

- **Self-powered** = share of `house_power` not covered by grid import.
- **COP today** = `hp_energy_out_today / hp_energy_in_today`.

## Control and status

| Topic | Direction | Payload |
| --- | --- | --- |
| `<prefix>/status` | kiosk → broker | `online` / `offline`, retained, also the MQTT last will |
| `<prefix>/page` | kiosk → broker | Page currently shown, `1` = first page, retained |
| `<prefix>/cmd/page` | broker → kiosk | Page to show, `1` = first page. Do not retain |

## Home Assistant discovery

With `KIOSK_HA_DISCOVERY=1` the kiosk announces one device with:

- a connectivity `binary_sensor` (from `<prefix>/status`),
- a `number` entity that shows and sets the current page.

The values themselves travel the other way, from Home Assistant to the kiosk.
See [examples/home-assistant](../examples/home-assistant) for an automation that
publishes them.
