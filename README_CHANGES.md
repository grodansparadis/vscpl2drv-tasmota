# Changes in vscpl2drv-tasmota

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## Unreleased

- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
- Docs: install with apt from the VSCP apt repository, https://apt.vscp.org

## 2026.12.5 - 2026-12-09

- Windows packages (installer and zip) now include the libcurl and zlib DLLs the driver needs
- Releases hold only the packages and their checksums, not the bare driver libraries, which were in the packages and overwrote each other

## 2026.12.3 - 2026-12-08

- First version: devices running the Tasmota firmware as VSCP nodes, through the Tasmota HTTP command API
- Finds devices from a host list and by scanning networks; New node online, Who is there? response, heartbeats
- On/Off events for the outputs (POWER, POWER1-n); power, current, voltage, energy and power factor measurements from the energy monitor, one meter per channel
- CLASS1.CONTROL TurnOn, TurnOff and Toggle state, and output register writes, switch the outputs
- Web password support (sent only to devices that answered as Tasmota devices)
- Registers and MDF (mdf/vscpl2drv-tasmota.xml), test app, Tasmota simulator, unit and integration tests
- Docsify documentation
