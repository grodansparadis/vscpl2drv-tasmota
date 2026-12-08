# Configure the driver

The driver is configured with a JSON file. Its path is given to the driver
when it is opened: **path-config** in the VSCP daemon's driver
configuration. A complete example is in
[resources/example-config.json](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/resources/example-config.json).

```json
{
    "password": "",
    "scan": [ "192.168.1.0/24" ],
    "scan-interval": 600,
    "poll-interval": 5,
    "heartbeat-interval": 60,
    "measurement-interval": 60,
    "zone": 0,
    "deadband": {
        "power": 1.0,
        "current": 0.05,
        "voltage": 2.0,
        "energy": 1.0,
        "power-factor": 0.05
    },
    "logging": {
        "console-enable": true,
        "console-level": "info",
        "file-enable": false,
        "file-path": "/var/log/vscp/vscpl2drv-tasmota.log",
        "file-level": "info",
        "file-max-size": 5242880,
        "file-max-files": 7
    },
    "devices": [
        { "host": "192.168.1.53", "name": "Garage lights", "zone": 1, "subzone": 2 },
        { "mac": "A8:03:2A:B1:23:45", "index": 10, "password": "secret" }
    ]
}
```

All settings are optional. With neither **devices** nor **scan** the driver
finds nothing.

## Devices and networks

| Setting | Default | Description |
| ------- | ------- | ----------- |
| `devices` | none | Devices to use, see below. |
| `scan` | none | Networks to scan for Tasmota devices, as a string or a list: `"192.168.1.0/24"`, or a single address. Up to 4096 addresses per network. See [Finding devices](./enumeration.md). |
| `scan-interval` | 600 | Seconds between scans. 0 = scan only at start. |
| `scan-port` | 80 | HTTP port scanned. Tasmota uses 80; other ports are for the simulator. |
| `scan-timeout` | 1500 | Milliseconds each address gets to answer a scan. |
| `scan-parallel` | 32 | Scan requests sent at the same time. Higher is faster, but many requests at once to addresses that do not answer can slow down a Wi-Fi network. |
| `parallel-requests` | 64 | Status reads and commands sent at the same time. |

### devices

Each entry is matched to a device by **mac** (also when the device was found
by a scan) or by **host**. An entry with only a **host** is looked for until
it answers.

| Setting | Description |
| ------- | ----------- |
| `host` | Address, or `address:port`, of the device. |
| `mac` | MAC address of the device (`A8:03:2A:B1:23:45` or `A8032AB12345`). Use it with **scan** when the device address is not fixed. |
| `name` | Name in the log. Default: the name set on the device, see [Finding devices](./enumeration.md). |
| `password` | Web password of the device (Tasmota `WebPassword`). Default: the global **password**. |
| `index` | Node nickname, 0-255. Default: the next free nickname in the order the devices are found. |
| `zone` | Zone, 0-255. Default: the global **zone**. |
| `subzone` | Subzone, 0-255. Default: the nickname. |
| `guid` | GUID on the form `FF:FF:...:00` (16 bytes). Default: built from the MAC address, see [VSCP events](./vscp-events.md#guid). |

Give devices a fixed **index** and **subzone** when other nodes depend on
them: without them the numbers follow the order the devices answer, which can
change when devices are added or removed.

## Web password

| Setting | Default | Description |
| ------- | ------- | ----------- |
| `password` | empty | Web password of devices that have one (Tasmota `WebPassword`). The user name is always `admin`. |

Tasmota takes the password in the request URL
(`/cm?cmnd=...&user=admin&password=...`). It is sent readable over the
network with every request to a device that has a password, so anyone who
can watch the network traffic can read it. The driver sends it only to
devices that have answered as Tasmota devices and asked for a password.
Give passwords per device in **devices** rather than globally, and use a
separate network for the devices if that matters.

## Timing

| Setting | Default | Description |
| ------- | ------- | ----------- |
| `poll-interval` | 5 | Seconds between status reads of each device. On/off changes are reported within this time. |
| `request-timeout` | 3000 | Milliseconds a device gets to answer a status read or a command. |
| `offline-after` | 3 | Failed status reads in a row before a device is offline. |
| `retry-interval` | 30 | Seconds between tries to reach an offline device, or a configured device that was not found. |
| `heartbeat-interval` | 60 | Seconds between node heartbeats. 0 = no heartbeats. |
| `measurement-interval` | 60 | Seconds between full reports of all meter readings. 0 = only changes. |

## Measurements

| Setting | Default | Description |
| ------- | ------- | ----------- |
| `deadband.power` | 1.0 | W a power reading must change before it is sent again. |
| `deadband.current` | 0.05 | A |
| `deadband.voltage` | 2.0 | V |
| `deadband.energy` | 1.0 | Wh |
| `deadband.power-factor` | 0.05 | |

A reading is sent when it differs from the last sent value by at least the
deadband, and all readings are sent every **measurement-interval**. A
deadband of 0 sends every change.

## VSCP

| Setting | Default | Description |
| ------- | ------- | ----------- |
| `zone` | 0 | Zone of devices that have none set in **devices**. |
| `mdf-url` | empty | MDF URL the nodes report (registers 0xE0-0xFF and *Who is there?*), at most 32 characters and without `http://`, for example where you serve [mdf/vscpl2drv-tasmota.xml](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/mdf/vscpl2drv-tasmota.xml). |

## Logging

| Setting | Default | Description |
| ------- | ------- | ----------- |
| `logging.console-enable` | true | Log to standard output. |
| `logging.console-level` | `info` | `trace`, `debug`, `info`, `warn`, `err`, `critical` or `off`. |
| `logging.file-enable` | false | Log to a file. |
| `logging.file-path` | `/var/log/vscp/vscpl2drv-tasmota.log` | Log file. |
| `logging.file-level` | `info` | As **console-level**. |
| `logging.file-max-size` | 5242880 | Bytes before the file is rotated. |
| `logging.file-max-files` | 7 | Rotated files kept. |

## Add the driver to the VSCP daemon

Add an entry to the `level2` list in the VSCP daemon configuration
(`/etc/vscp/vscpd.json`), with the `mqtt` section the other entries there
have:

```json
{
    "enable": true,
    "name": "tasmota",
    "path-driver": "/var/lib/vscp/drivers/level2/libvscpl2drv-tasmota.so",
    "path-config": "/etc/vscp/vscpl2drv-tasmota.json",
    "guid": "FF:FF:FF:FF:FF:FF:FF:F5:00:00:00:00:00:00:00:00"
}
```

See [configuring the VSCP daemon](https://grodansparadis.github.io/vscp/#/configuring_the_vscp_daemon).
The interface GUID given here is not used for the device events: each device
has its own GUID.

[filename](./bottom-copyright.md ':include')
