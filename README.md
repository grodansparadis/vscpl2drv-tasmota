# vscpl2drv-tasmota

[![Linux build](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/linux-build-status.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/linux-build-status.yml)
[![Windows build](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/windows-build-status.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/windows-build-status.yml)
[![macOS build](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/macos-build-status.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/macos-build-status.yml)
[![Raspberry Pi 32-bit build](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/raspberry-pi-32-build-status.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/raspberry-pi-32-build-status.yml)
[![Raspberry Pi 64-bit build](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/raspberry-pi-64-build-status.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-tasmota/actions/workflows/raspberry-pi-64-build-status.yml)

**Documentation:** <https://grodansparadis.github.io/vscpl2drv-tasmota/>

A VSCP level II driver that lets the [VSCP daemon](https://github.com/grodansparadis/vscp)
and other VSCP host applications work with relays, plugs, lights and energy
meters running the [Tasmota](https://tasmota.github.io) firmware on the
local network.

* **Finding devices**: from a list of addresses and by scanning networks.
  Each device becomes a VSCP node with its own GUID (from its MAC address),
  nickname, zone and subzone, announces itself with *New node online* and
  answers *Who is there?*.
* **Heartbeat** for every device that answers.
* **On/off status** of relays, switches and lights as *On*/*Off* events.
* **Current and energy**: power, current, voltage, energy and power factor
  as measurement events.
* **On/off control**: *TurnOn*, *TurnOff* and *Toggle state* events, or
  register writes, switch the outputs.

The driver uses the Tasmota HTTP command API (`GET /cm?cmnd=...`), with the
web password if the device has one. No MQTT broker is needed, and the device
configuration is left alone.

## Build

All dependencies (the VSCP headers, spdlog and nlohmann-json) are fetched
automatically by CMake. The libcurl development package must be installed
(`apt install libcurl4-openssl-dev` on Debian/Ubuntu).

```sh
cmake -S . -B build
cmake --build build
cd build && ctest --output-on-failure
```

## Try it

```sh
echo '{ "scan": "192.168.1.0/24" }' > scan.json
./build/testapp/testapp scan.json 30
```

prints the Tasmota devices on the network and their events for 30 seconds.
Without hardware, use the simulator in `tools/tasmota-sim.py`.

## Documentation

The documentation is at
[grodansparadis.github.io/vscpl2drv-tasmota](https://grodansparadis.github.io/vscpl2drv-tasmota)
(source in [docs](docs/)): [configuration](docs/configure.md),
[events](docs/vscp-events.md), [supported devices](docs/devices.md),
[registers](docs/registers.md). The MDF is [mdf/vscpl2drv-tasmota.xml](mdf/vscpl2drv-tasmota.xml).

## License

MIT, see [LICENSE](LICENSE).

## Manual as PDF

The whole manual is available as a PDF:
[vscpl2drv-tasmota.pdf](https://github.com/grodansparadis/vscpl2drv-tasmota/releases/download/docs-latest/vscpl2drv-tasmota.pdf) (latest, made from the docs on main).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
