# Switching outputs

## With CLASS1.CONTROL events

| Event | Action |
| ----- | ------ |
| [CLASS1.CONTROL (30), Type=5, TurnOn](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type5) | Turn the output(s) on |
| [CLASS1.CONTROL (30), Type=6, TurnOff](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type6) | Turn the output(s) off |
| [CLASS1.CONTROL (30), Type=29, Toggle state](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type29) | Toggle the output(s) |

| Byte | Content |
| ---- | ------- |
| 0 | Output, 0-15, or 255 for all outputs of the device |
| 1 | Zone, 255 = all zones |
| 2 | Subzone, 255 = all subzones |

Every device whose zone and subzone match is switched. For example, with
the plug in zone 1, subzone 5:

| Data | Result |
| ---- | ------ |
| `0, 1, 5` | Output 0 of that plug |
| `255, 1, 5` | All outputs of that plug |
| `255, 1, 255` | All outputs of all devices in zone 1 |
| `0, 255, 255` | Output 0 of every device |

To address one device by GUID instead, send the event as a CLASS2 Level I
event: class 512 + 30 = 542, with the device GUID in data bytes 0-15
followed by the three bytes above (zone and subzone are then not checked).

The driver answers right away and switches the output in the background.
The device is read again just after the command, so the *On*/*Off* event
that confirms the change follows within a fraction of a second. A device
that does not answer logs an error and sends no event:

```
[error] Command failed: Garage lights output 0 /cm?cmnd=Power1%20On: Timeout was reached
```

## With the output registers

Writing page 0 register *n* (0-15) switches output *n*: 0 turns it off, 1
turns it on and any other value toggles it. See [Registers](./registers.md).

## What is sent to the device

| Action | Request |
| ------ | ------- |
| TurnOn | `GET /cm?cmnd=Power<n> On` |
| TurnOff | `GET /cm?cmnd=Power<n> Off` |
| Toggle state | `GET /cm?cmnd=Power<n> Toggle` |

*n* is the Tasmota output number, one more than the VSCP output number:
VSCP output 0 is `Power1`. A device with a web password gets
`&user=admin&password=...` added.

Brightness and colour are not changed: a light comes on with the brightness
and colour it had.

[filename](./bottom-copyright.md ':include')
