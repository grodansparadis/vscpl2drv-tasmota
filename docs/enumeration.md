# Finding devices

## How devices are found

The driver asks `GET /cm?cmnd=Status 0` on

* every **host** in **devices** that has not been found yet (again every
  **retry-interval** until it answers), and
* every address of the **scan** networks, at start, once more after
  **retry-interval**, and then every **scan-interval**. Addresses of devices
  that are already online are left out.

An answer with a MAC address (`StatusNET`) and firmware information
(`StatusFWR`) is a Tasmota device; everything else is ignored.

The first request carries no password, so a password is never sent to a
device that is not a Tasmota device. A device with a web password answers it
with `{"WARNING":"Need user=<username>&password=<password>"}`; the driver
then asks again with the password configured for it. If it has none, or the
password is wrong, the device is left out and the log says so once:

```
[warning] Tasmota device at 192.168.1.40 has a web password, but no password is configured for it - it is not used
[warning] Tasmota device at 192.168.1.41: wrong password - it is not used
```

Configured hosts are asked first. The scan runs **scan-parallel** requests
at a time, each given **scan-timeout**: a /24 network takes about 10 s with
the defaults. It runs beside the status reads and commands, so devices
already found are not held up by a scan. A Wi-Fi device can now and then
take longer than **scan-timeout** to answer; such a device is found by the
second scan, **retry-interval** seconds later. Put devices you need at start
in **devices**.

A device is known by its MAC address. When it is found at a new address
(after a DHCP change) the driver moves to that address, and the device keeps
its nickname, GUID, zone and subzone.

```
[info] Found 'tasmota_0731D0' at 192.168.1.112: Tasmota 15.1.0(release-tasmota) module 1 ESP8266EX - index=10 zone=1 subzone=5 guid=FF:FF:FF:FF:FF:FF:FF:FE:60:01:94:07:31:D0:00:00
[info] Scan of 254 address(es) done - 1 Tasmota device(s) answered
[info] 'tasmota_0731D0' at 192.168.1.112 is online
```

The name in the log is the **name** from **devices**, else the first of
these that is set on the device: *Device Name* (unless it is the default
"Tasmota"), *Friendly Name* (unless it starts with "Tasmota"), the MQTT
topic, the host name.

## Online and offline

A found device is read every **poll-interval**. When it answers, it is
online: the driver sends

1. [CLASS1.PROTOCOL, New node online](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.protocol?id=type2)
   with the nickname in byte 0,
2. *On* or *Off* for every output, and
3. every meter reading,

so a VSCP application gets the full state of the device. After
**offline-after** failed reads in a row it is offline: it sends no more
heartbeats and no longer answers *Who is there?*, and it is tried again
every **retry-interval**. When it answers again it sends *New node online*
and its full state again.

## Who is there?

A [CLASS1.PROTOCOL, Who is there?](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.protocol?id=type31)
with byte 0 = 255 (or no data) is answered by every online device, and with
byte 0 = a nickname by that device. The answer is a
[CLASS2.PROTOCOL, Level II who is there response](https://grodansparadis.github.io/vscp-doc-spec/#/./class2.protocol?id=type32):
the device GUID in bytes 0-15 and the **mdf-url** in bytes 16-47.

## Nicknames, zones and subzones

| | Default | Set with |
| - | ------- | -------- |
| Nickname | the next free number, 0-255, in the order devices are found (numbers given to other devices with **index** are skipped) | **index** |
| Zone | the global **zone** | **zone** |
| Subzone | the nickname | **subzone** |
| GUID | `FF:FF:FF:FF:FF:FF:FF:FE:<MAC>:00:00` | **guid** |

Without **index** and **subzone** the numbers depend on which device
answers first, and can change between starts when devices are added or
missing. Set them for every device that other nodes or decision matrices
use.

[filename](./bottom-copyright.md ':include')
