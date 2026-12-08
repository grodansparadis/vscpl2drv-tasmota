## Documentation for the vscpl2drv-tasmota driver

**Document version:** ${/var/document-version} - ${/var/creation-time}
[HISTORY](./history.md)

The Tasmota driver is a VSCP level II driver that lets the
[VSCP daemon](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_daemon)
and other VSCP host applications work with relays, plugs, lights and energy
meters running the [Tasmota](https://tasmota.github.io) firmware on the
local network: Sonoff, Shelly, Gosund, Athom and the many other ESP8266 and
ESP32 devices Tasmota runs on. It uses the Tasmota HTTP command API, so any
device with the Tasmota web server turned on works, whatever its model.

What the driver does:

* **Finds devices** from a list of addresses and by scanning networks
  ([Finding devices](./enumeration.md)). Each device becomes a VSCP node
  with its own GUID (built from the device MAC address), nickname, zone and
  subzone, and announces itself with *New node online*. It answers *Who is
  there?*.
* **Heartbeat**: a *Node heartbeat* for every device that answers.
* **On/off status**: *On* and *Off* events when an output (relay, switch or
  light) changes ([VSCP events](./vscp-events.md)).
* **Current and energy**: power (W), current (A), voltage (V), energy (Wh)
  and power factor as measurement events, when a value changes and at an
  interval.
* **On/off control**: *TurnOn*, *TurnOff* and *Toggle state* events switch
  the outputs ([Switching outputs](./control.md)), and so do writes to the
  output registers ([Registers and MDF](./registers.md)).

The driver talks to the devices directly on the local network. It needs no
MQTT broker, and it does not change the device configuration.

The level II driver interface is
[described here](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces).
With the simple interface API the VSCP level II driver uses it is also easy
to use the driver as a component in other software.

* [Repository for the driver](https://github.com/grodansparadis/${/var/driver-name})
* This manual is available [here](https://grodansparadis.github.io/${/var/driver-name})


## VSCP - the Very Simple Control Protocol (framework)

![VSCP logo](./images/logo_100.png)

VSCP is a free and open automation protocol for IoT and m2m devices. Visit
[the VSCP site](https://www.vscp.org) for more information.

**VSCP is free.** Placed in the **public domain**. Free to use. Free to
change. Free to do whatever you want to do with it. VSCP is not owned by
anyone. VSCP will stay free and gratis forever.

The specification for the VSCP protocol is
[here](https://grodansparadis.github.io/vscp-doc-spec/#/)

VSCP documentation for various parts of the protocol/framework can be found
[here](https://docs.vscp.org/).

If you use VSCP please consider contributing resources or time to the
project ([https://github.com/sponsors/grodansparadis](https://github.com/sponsors/grodansparadis)).


## Document license

This document is licensed under
[Creative Commons BY 4.0](https://creativecommons.org/licenses/by/4.0/) and
can be freely copied, redistributed, remixed, transformed, built upon as
long as you give credits to the author.


[filename](./bottom-copyright.md ':include')
