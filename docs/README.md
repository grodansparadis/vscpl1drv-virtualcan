# vscpl1drv-virtualcan

A VSCP Level I driver, a *CANAL driver*, for the **Qt virtual CAN bus**. A
CANAL driver is a shared library (`.so`, `.dylib` or `.dll`) with a small,
fixed set of C functions — the
[CANAL API](https://grodansparadis.github.io/vscp-doc-canal) — that hosts
such as the VSCP daemon, VSCP Works, vscp-cli and the VSCP simulator load at
run time to talk to a CAN bus.

The Qt virtual CAN bus is the bus of Qt's
[virtualcan](https://doc.qt.io/qt-6/qtserialbus-virtualcan-overview.html) CAN
bus plugin: a TCP server with ten channels, `can0` - `can9`. With this driver
CANAL hosts and Qt programs share one CAN bus without hardware:

* the VSCP daemon or the VSCP simulator talks to VSCP Works' raw CAN window,
* several CANAL hosts talk to each other,
* a test program sends frames to a node simulator,

on Linux (also Raspberry Pi), macOS and Windows.

* Standard and extended ids, remote frames and CAN FD frames.
* The bus server runs on `localhost:35468`, as Qt's. If no program runs it,
  the driver starts it; programs started later join that bus.
* A lost connection to the server is made again automatically.
* All CANAL 1.0.6 functions plus the CAN FD functions of CANAL 1.1, with
  blocking calls, filter/mask, statistics and status.
* Tested against Qt's own `virtualcan` plugin.

The driver was made from
[vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).

## Files

| File | What it is |
| :--- | :--------- |
| `src/canal-api.cpp` | The exported CANAL functions. They look up the driver object for a handle and call it. |
| `src/virtualcan-driver.h/.cpp` | The driver object. The `HARDWARE` section at the end connects to the bus. |
| `src/virtualcan-net.h/.cpp` | Sockets, the frame lines of the [protocol](protocol.md) and the bus server. |
| `src/driverinfo.h` | The XML returned by `CanalGetDriverInfo`. |
| `src/version.h` | The driver version (year.month.patch), also returned by `CanalGetDllVersion`. |
| `src/vscpl1drv-virtualcan.def` | The export list of the Windows DLL. |
| `tests/test-driver.cpp` | Loads the built driver and tests the CANAL API on a bus. |
| `tests/test-qt-interop.cpp` | The driver against Qt's own virtual CAN bus (needs Qt 6 SerialBus). |
| `cmake/dependencies.cmake` | Fetches the VSCP sources (for `canal.h`). |
| `man/vscpl1drv-virtualcan.1.md` | The man page, converted with pandoc. |

## License

MIT. See the [LICENSE](https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/LICENSE) file.
