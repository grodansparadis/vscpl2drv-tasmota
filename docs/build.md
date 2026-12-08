# Build the driver from source

## Dependencies

Fetched automatically by CMake: the VSCP headers (pinned tarball), spdlog
and nlohmann-json. Required from the system:

| Dependency | Debian/Ubuntu/Raspberry Pi OS | macOS (brew) | Windows (vcpkg) |
| ---------- | ----------------------------- | ------------ | --------------- |
| libcurl | `libcurl4-openssl-dev` | `curl` | `curl:x64-windows` |
| pandoc (man page, optional) | `pandoc` | `pandoc` | |
| Python 3 (integration test, optional) | `python3` | `python3` | |

## Build

Out-of-source builds only (enforced by CMake):

```sh
cmake -S . -B build
cmake --build build
```

This builds the driver (`build/libvscpl2drv-tasmota.so`), the test app
(`build/testapp/testapp`) and the tests. Run the tests with

```sh
cd build && ctest --output-on-failure
```

The driver version is maintained in
[src/version.h](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/src/version.h) and
parsed by CMake and the CI workflows. The scheme is **year.month.patch**:
the patch number is incremented automatically on every push by the
`auto-version-patch` workflow (on a new month the version rolls over to
`year.month.1`). `VSCPGetVersion()` and the firmware version registers
report the year as two digits so each component fits its 8-bit field.

## Source

| File | Content |
| ---- | ------- |
| `src/vscpl2drv-tasmota.cpp` | The exported driver API (`VSCPOpen`, `VSCPRead`, ...) |
| `src/tasmota.cpp`, `tasmota.h` | The driver: configuration, discovery, polling, commands, events |
| `src/tasmota-api.cpp`, `tasmota-api.h` | The Tasmota command API: device info, output state, energy readings, command URLs. No I/O. |
| `src/http.cpp`, `http.h` | Parallel HTTP requests (libcurl multi), network ranges |
| `src/registers.cpp` | The simulated VSCP node: registers, register events, *Who is there?* |
| `testapp/main.cpp` | The test app |
| `tests/` | Unit test, integration test and recorded device responses |
| `tools/tasmota-sim.py` | Tasmota simulator |
| `mdf/vscpl2drv-tasmota.xml` | MDF of the nodes |

## Install

```sh
sudo cmake --build build --target install
```

| What | Where (Linux) |
| ---- | ------------- |
| `libvscpl2drv-tasmota.so` | `/var/lib/vscp/drivers/level2/` (override with `-DVSCP_LEVEL2_DRV_DIR=...`) |
| `vscpl2drv-tasmota-test` | `<prefix>/bin/` |
| `example-config.json` | `<prefix>/share/vscpl2drv-tasmota/` |
| Man page | `<prefix>/share/man/man1/vscpl2drv-tasmota.1` |

On Windows everything installs under `Program Files\VSCP\vscpl2drv-tasmota`.

## Packages

From the build directory:

```sh
cpack -G DEB   # Debian package (automatic shared library dependencies)
cpack -G RPM   # RPM package
cpack -G TGZ   # tarball
cpack -G ZIP   # zip
# Windows: cpack -G NSIS produces an installer .exe
```

## Continuous integration

[cmake_cross_platform_build.yml](https://github.com/grodansparadis/vscpl2drv-tasmota/blob/main/.github/workflows/cmake_cross_platform_build.yml)
builds, tests and uploads install artifacts on every push, pull request and
tag:

| Job | Platform | Artifacts |
| --- | -------- | --------- |
| `build (ubuntu-latest)` | Linux x64 | `.so`, DEB, RPM, TGZ, ZIP |
| `build (windows-latest)` | Windows x64 (MSVC + vcpkg) | DLLs, NSIS installer `.exe`, ZIP |
| `build (macos-latest)` | macOS arm64 | `.dylib`, TGZ, ZIP |
| `Build (raspberry-pi-32)` | linux/arm/v7 (QEMU, Debian bookworm) | `.so`, DEB, TGZ |
| `Build (raspberry-pi-64)` | linux/arm64/v8 (QEMU, Debian bookworm) | `.so`, DEB, TGZ |

Tagged pushes publish all artifacts as a GitHub release. The per-platform
status badges in the main README are driven by the `*-build-status.yml`
workflows.

[filename](./bottom-copyright.md ':include')
