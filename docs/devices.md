# Supported devices

The driver works with what Tasmota reports, not with a list of models. Any
device running Tasmota with its web server turned on (`WebServer 1` or
`WebServer 2`, the default) works: relays, plugs, switches, lights and energy
monitors, on ESP8266 and ESP32.

## What is read and switched

The driver uses three status commands and one control command of the
[Tasmota HTTP command API](https://tasmota.github.io/docs/Commands/#with-web-requests):

| Request | Used for |
| ------- | -------- |
| `GET /cm?cmnd=Status 0` | Finding the device: MAC address (`StatusNET.Mac`), firmware (`StatusFWR.Version`), hardware, module and names |
| `GET /cm?cmnd=Status 11` | The outputs: `POWER` (one output) or `POWER1`, `POWER2`, ... with `"ON"`/`"OFF"` |
| `GET /cm?cmnd=Status 10` | The energy monitor, if the device has one: `ENERGY` |
| `GET /cm?cmnd=Power<n> On` | Switching output *n* (`On`, `Off`, `Toggle`) |

### Outputs

Every `POWER<n>` is an output. They are numbered from 0 in VSCP: `POWER` or
`POWER1` is output 0, `POWER2` is output 1, and so on. Relays and lights are
both `POWER` outputs in Tasmota, so both are switched the same way.

### Energy monitor

| `ENERGY` field | Reported as |
| -------------- | ----------- |
| `Power` | Power, W |
| `Current` | Current, A |
| `Voltage` | Voltage, V |
| `Factor` | Power factor |
| `Total` | Energy, Wh (Tasmota reports kWh; it is converted) |

A field that is a single number is meter 0. A field that is a list (devices
with more than one channel, such as a Shelly 2.5 or a Sonoff Dual R3) gives
one meter per channel: the first value is meter 0, the second meter 1, and
so on. A device that reports one voltage for all channels has a voltage only
on meter 0.

Other sensors (temperature, humidity, ...), shutters and the `Today` and
`Yesterday` energy counters are not handled.

## Tested with

| Device | Hardware | Tasmota |
| ------ | -------- | ------- |
| Sonoff Basic (module 1) | ESP8266EX | 15.1.0 |

Energy monitors with one and two channels and a device with four relays are
tested against the simulator in
[tools/tasmota-sim.py](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/tools/tasmota-sim.py),
which follows the Tasmota documentation. Reports from other devices are
welcome as
[issues](https://github.com/grodansparadis/vscpl2drv-tasmota/issues).

[filename](./bottom-copyright.md ':include')
