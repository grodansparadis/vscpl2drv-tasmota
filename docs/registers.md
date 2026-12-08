# Registers and MDF

Every device is a VSCP node with a register space. The registers are read
and written with the Level I register events, addressed by the node
nickname in data byte 0:
[Read register (9)](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.protocol?id=type9),
[Write register (11)](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.protocol?id=type11),
[Extended page read (37)](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.protocol?id=type37)
and [Extended page write (38)](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.protocol?id=type38).
The values are the last ones read from the device.

The registers are described in the MDF
[mdf/vscpl2drv-tasmota.xml](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/mdf/vscpl2drv-tasmota.xml).
To let VSCP Works and other tools find it, serve the file somewhere and set
**mdf-url** in the [configuration](./configure.md#vscp).

## Page 0

| Register | Access | Content |
| -------- | ------ | ------- |
| 0x00-0x0F | rw | Output 0-15 (`POWER1`-`POWER16`): 0 = off, 1 = on. Write 0 or 1 to switch the output, any other value toggles it. 0 for outputs the device does not have. |
| 0x10 | r | Tasmota module number, low byte (`Status.Module`, 0 = template, 1 = Sonoff Basic, ...) |
| 0x11 | r | Number of outputs |
| 0x12 | r | Online: 1 when the device answers |
| 0x13 | r | Zone |
| 0x14 | r | Subzone |
| 0x20-0x3F | r | Power of meter 0-7 in W: 32-bit float, MSB first, four registers per meter (meter *m* at 0x20 + 4*m*) |
| 0x40-0x5F | r | Energy of meter 0-7 in Wh, as above |
| 0x60-0x7F | r | Current of meter 0-7 in A, as above |

Other registers on page 0 read 0. The device has no other pages.

A write to an output register is answered with the state it is switched to;
the switch itself happens in the background, as for
[control events](./control.md).

## Standard registers (0x80-0xFF, all pages)

| Register | Content |
| -------- | ------- |
| 0x80 | Alarm status, always 0 |
| 0x81, 0x82 | VSCP specification version, 1.0 |
| 0x83 | Error counter, always 0 |
| 0x84-0x88 | User id (rw, not kept over restarts of the driver) |
| 0x91 | Nickname |
| 0x92, 0x93 | Page select (rw) |
| 0x94-0x96 | Driver version: year (two digits), month, patch |
| 0x97 | Boot loader algorithm: 0xFF (none) |
| 0x98 | Buffer size: 8 |
| 0x99 | Pages used: 1 |
| 0xD0-0xDF | GUID |
| 0xE0-0xFF | MDF URL (**mdf-url**) |

## Example

Read the power of meter 0 of the device with nickname 11, a POW R2
(registers 0x20 to 0x23), with the test app:

```
read 11 32
read 11 33
read 11 34
read 11 35
..:A1:B2:C3:D4:E5:F6:00:00  REGISTER 0x20 = 66 (0x42)
..:A1:B2:C3:D4:E5:F6:00:00  REGISTER 0x21 = 19 (0x13)
..:A1:B2:C3:D4:E5:F6:00:00  REGISTER 0x22 = 51 (0x33)
..:A1:B2:C3:D4:E5:F6:00:00  REGISTER 0x23 = 51 (0x33)
```

0x42133333 is 36.8 W.

There is no decision matrix: the outputs are switched by
[control events](./control.md), which any node can send.

[filename](./bottom-copyright.md ':include')
