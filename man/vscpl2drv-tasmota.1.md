% VSCPL2DRV-TASMOTA(1) VSCP Level II driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl2drv-tasmota - connect devices running the Tasmota firmware to VSCP

# SYNOPSIS

**libvscpl2drv-tasmota.so** (Linux), **vscpl2drv-tasmota.dll** (Windows), **libvscpl2drv-tasmota.dylib** (macOS)

**vscpl2drv-tasmota-test** *config.json* [*seconds*]

A VSCP Level II driver. It is loaded by the VSCP daemon (**vscpd**(8)), VSCP Works or any other program that uses the VSCP Level II driver API, and is configured with the JSON configuration file described below. The path of the configuration file is given to the driver when it is opened (**path-config** in the daemon's driver configuration).

# DESCRIPTION

The driver talks to devices running the Tasmota firmware on the local network through the Tasmota HTTP command API (GET /cm?cmnd=...). Devices with a web password are reached with the password from the configuration; the user name is always admin.

Devices are found from a list of hosts and by scanning networks. Each device is a VSCP node with its own GUID (built from its MAC address), nickname, zone and subzone. The driver sends

* CLASS1.PROTOCOL New node online when a device is found or comes back,
* CLASS1.INFORMATION On/Off when an output changes,
* CLASS1.MEASUREMENT power (W), current (A), voltage (V), energy (Wh) and power factor, when they change and at an interval,
* CLASS1.INFORMATION Node heartbeat for every online device.

It switches outputs on CLASS1.CONTROL TurnOn, TurnOff and Toggle state, and answers register reads and writes and Who is there? for its nodes.

# CONFIGURATION

```json
{
    "password": "",
    "scan": [ "192.168.1.0/24" ],
    "scan-interval": 600,
    "poll-interval": 5,
    "heartbeat-interval": 60,
    "measurement-interval": 60,
    "zone": 0,
    "devices": [
        { "host": "192.168.1.53", "name": "Garage lights", "zone": 1, "subzone": 2 }
    ]
}
```

All settings are described in the documentation, https://grodansparadis.github.io/vscpl2drv-tasmota/#/configure

# TEST TOOL

**vscpl2drv-tasmota-test** opens the driver with *config.json*, prints every event the driver sends and reads commands from standard input: **on**|**off**|**toggle** *output* [*zone*] [*subzone*], **read** *nickname* *register*, **write** *nickname* *register* *value*, **who** [*nickname*] and **quit**. With *seconds* it runs that long without reading commands.

# FILES

*/var/lib/vscp/drivers/level2/libvscpl2drv-tasmota.so*
:   The driver.

*/usr/share/vscpl2drv-tasmota/example-config.json*
:   Example configuration.

# SEE ALSO

**vscpd**(8)

Documentation: https://grodansparadis.github.io/vscpl2drv-tasmota

Source: https://github.com/grodansparadis/vscpl2drv-tasmota
