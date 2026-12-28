# vscpl1drv-virtualcan

![License](https://img.shields.io/badge/license-MIT-blue.svg)
[![Linux](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-linux.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-linux.yml?query=branch%3Amaster+is%3Asuccess)
[![Raspberry Pi arm64](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-raspberry-pi-arm64.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-raspberry-pi-arm64.yml?query=branch%3Amaster+is%3Asuccess)
[![Raspberry Pi armhf](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-raspberry-pi-armhf.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-raspberry-pi-armhf.yml?query=branch%3Amaster+is%3Asuccess)
[![macOS](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-macos.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-macos.yml?query=branch%3Amaster+is%3Asuccess)
[![Windows](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-windows.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-virtualcan/actions/workflows/build-windows.yml?query=branch%3Amaster+is%3Asuccess)
[![Project Status: Active](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)

**Documentation:** <https://grodansparadis.github.io/vscpl1drv-virtualcan/>

A VSCP Level I ([CANAL](https://grodansparadis.github.io/vscp-doc-canal))
driver for the **Qt virtual CAN bus**: the bus that Qt's `virtualcan` CAN bus
plugin uses. With it, CANAL hosts (the VSCP daemon, VSCP Works, vscp-cli, the
VSCP simulator...) and Qt programs (VSCP Works' raw CAN window, Qt's CAN bus
example...) share one CAN bus with no hardware: for development, tests and
demos.

* Linux (also Raspberry Pi), macOS and Windows. No libraries needed.
* Ten channels, `can0` - `can9`. Standard and extended ids, remote frames and
  CAN FD (64 bytes, bit rate switch, error state indicator).
* The bus is a TCP server on `localhost:35468`, the same as Qt's. If no
  program runs it, the driver starts it. Programs started later, Qt or CANAL,
  join that bus.
* A bus on another computer can be used (`can0;192.168.1.20`).
* The whole CANAL API (1.0.6) plus the CAN FD functions (1.1), with blocking
  calls, filter/mask, statistics and status. Made from
  [vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).
* Tested against Qt's own `virtualcan` plugin.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
sudo cmake --install build      # Linux: /var/lib/vscp/drivers/level1
```

Windows: `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` and
`cmake --build build --config Release`. See [Build](docs/build.md). With Qt 6
SerialBus installed (`-DCMAKE_PREFIX_PATH=~/Qt/6.8.1/gcc_64`) a test against
Qt's own virtual CAN bus is built too.

## Configuration

```
channel;host;port;queue-size
```

All parts are optional: the channel `can0` - `can9` (default `can0`), the
host of the bus server (default this computer), its TCP port (default 35468)
and the size of the receive queue (default 1000). Flags: bit 0 also receives
the frames this interface sends, bit 1 opens the interface for CAN FD, bit 2
never starts a bus server. See [Configuration and flags](docs/configure.md).

```bash
# Watch can0
vscp-dump -i canal --driver build/vscpl1drv-virtualcan.so --driver-config "can0"
```

## Download

Click a badge above to see the successful runs and download a build from a
run page: `vscpl1drv-virtualcan-linux-x86_64`, `-linux-arm64`, `-linux-armhf`,
`-macos-arm64`, `-macos-x86_64`, `-windows-x64` and `-windows-x86`. Each has a
`SHA256SUMS-<artifact>` file.

## Documentation

Read it at <https://grodansparadis.github.io/vscpl1drv-virtualcan/>. The [docs](docs/README.md) folder (a docsify site): overview, configuration,
the bus protocol, how the driver works, the CANAL API, building and testing.
`man vscpl1drv-virtualcan` after installing.

## License

MIT, see [LICENSE](LICENSE). Changes are listed in
[README_CHANGES.md](README_CHANGES.md).

Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB.

## Manual as PDF

The whole manual is available as a PDF:
[vscpl1drv-virtualcan.pdf](https://github.com/grodansparadis/vscpl1drv-virtualcan/releases/download/docs-latest/vscpl1drv-virtualcan.pdf) (latest, made from the docs on master).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
