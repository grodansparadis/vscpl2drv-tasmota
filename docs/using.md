# Test and use the driver

## The test app

The build produces `testapp` (installed as `vscpl2drv-tasmota-test`). It
opens the driver through the same exported interface the VSCP daemon uses
(`VSCPOpen`, `VSCPRead`, `VSCPWrite`, `VSCPClose`), prints every event the
driver sends, decoded, and sends events to the driver from commands typed on
standard input.

```sh
./build/testapp/testapp config.json          # interactive
./build/testapp/testapp config.json 30       # print events for 30 s and exit
```

| Command | Sends |
| ------- | ----- |
| `on <output\|255> [zone] [subzone]` | CLASS1.CONTROL TurnOn (zone and subzone default to 255) |
| `off <output\|255> [zone] [subzone]` | CLASS1.CONTROL TurnOff |
| `toggle <output\|255> [zone] [subzone]` | CLASS1.CONTROL Toggle state |
| `read <nickname> <register>` | CLASS1.PROTOCOL Read register |
| `write <nickname> <register> <value>` | CLASS1.PROTOCOL Write register |
| `who [nickname]` | CLASS1.PROTOCOL Who is there? |
| `quit` | Close the driver and exit |

A quick check of a network is a configuration with only a scan:

```json
{ "scan": "192.168.1.0/24", "measurement-interval": 10 }
```

```
$ ./build/testapp/testapp scan.json 15
[info] Found 'tasmota_0731D0' at 192.168.1.112: Tasmota 15.1.0(release-tasmota) module 1 ESP8266EX - index=0 zone=0 subzone=0 guid=FF:FF:FF:FF:FF:FF:FF:FE:60:01:94:07:31:D0:00:00
[info] Scan of 254 address(es) done - 1 Tasmota device(s) answered
[info] 'tasmota_0731D0' at 192.168.1.112 is online
..:60:01:94:07:31:D0:00:00  NEW NODE ONLINE nickname 0
..:60:01:94:07:31:D0:00:00  OFF channel 0 zone 0 subzone 0
```

## The simulator

[tools/tasmota-sim.py](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/tools/tasmota-sim.py)
simulates one Tasmota device per process, for testing without hardware. It
needs only Python 3.

```sh
python3 tools/tasmota-sim.py --port 8081 --profile pow
python3 tools/tasmota-sim.py --port 8082 --profile ch4 --password secret
```

| Profile | Simulates |
| ------- | --------- |
| `basic` | Sonoff Basic: one relay (`POWER`), no energy monitor |
| `pow` | Sonoff POW R2: one relay with an energy monitor |
| `dual` | Two relays with a two channel energy monitor (values as lists, one voltage), as a Shelly 2.5 running Tasmota |
| `ch4` | Sonoff 4CH: four relays (`POWER1`-`POWER4`), no energy monitor |

It answers `Status 0`, `Status 10`, `Status 11` and `Power<n> On|Off|Toggle`.
With `--password` every command needs `user=admin&password=<password>` and
gets the *Need user=...&password=...* warning without it, as a real device
with a web password. `--mac` sets the MAC address (12 hex digits). Point the
driver at it with `"host": "127.0.0.1:8081"`, or scan it with
`"scan": "127.0.0.1"` and `"scan-port": 8081`.

## Automated tests

```sh
cd build
ctest --output-on-failure
```

* **api** checks how the Tasmota responses are read, with responses
  recorded from a real Sonoff Basic and examples from the Tasmota
  documentation (`tests/fixtures`), and the URLs sent to switch outputs.
* **integration** (Linux and macOS, needs Python 3) runs the driver against
  five simulated devices (one and four relays, one and two channel energy
  monitors): discovery by address and by scan, web passwords given per
  device and globally, a wrong password, the events, switching by control
  event and by register, register reads, *Who is there?*, and a device going
  offline and coming back.

[filename](./bottom-copyright.md ':include')
