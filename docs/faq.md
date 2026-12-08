# FAQ

## A device is not found

* Check that it answers from the host the driver runs on:
  `curl "http://<address>/cm?cmnd=Status%200"`. It should return JSON with
  `StatusNET` and `StatusFWR`.
* The Tasmota web server must be on (`WebServer 1` or `2`). With
  `WebServer 0` the device has no HTTP API.
* A **scan** only covers the networks listed. Devices on another subnet or
  VLAN must be in the list, or in **devices** with their address.
* Raise **scan-timeout** on a slow Wi-Fi network.

## "has a web password, but no password is configured for it"

The device has a web password (`WebPassword`). Set its **password** in
**devices** (or the global **password**). The user name is always `admin`.
*wrong password* means the password given does not match the device.

## The nicknames changed after a restart

Without **index** the nicknames follow the order the devices answer. Set
**index** (and **subzone**) for each device, matched on **mac** if the
addresses come from DHCP. See [Finding devices](./enumeration.md#nicknames-zones-and-subzones).

## Too many measurement events

Raise the **deadband** values or **measurement-interval**. With
`"measurement-interval": 0` readings are only sent when they change by the
deadband.

## On/off changes show up late

Changes are seen when the device is read, every **poll-interval** seconds
(5 by default). Changes made by the driver itself are read back at once.

## Can it dim lights or set colours?

Not yet: lights are switched on and off with the brightness and colour they
have.

## Is MQTT needed?

No. The driver only uses the Tasmota HTTP command API and leaves the MQTT
settings of the devices alone. The devices can still use MQTT with other
systems at the same time.

[filename](./bottom-copyright.md ':include')
