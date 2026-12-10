# Configuration and flags

A host opens a CANAL driver with two values: a **configuration string** and
**flags**. Both are passed to `CanalOpen(const char *pDevice, unsigned long
flags)`. In the VSCP daemon they are `config` and `flags` in the driver's
entry, in vscp-cli `--driver-config` and `--flags`.

## Configuration string

A semicolon separated list. All parts are optional; numbers are decimal or
hex with `0x`.

```
channel;host;port;queue-size
```

| Part | Range | Default | Description |
| :--- | :---- | :------ | :---------- |
| `channel` | `can0`-`can9` or 0-9 | `can0` | The bus channel. Frames go only to the programs on the same channel. |
| `host` | name or address | this computer | Host of the bus server. A bus server is only started on this computer. |
| `port` | 1-65535 | 35468 | TCP port of the bus server. 35468 is the port Qt uses. |
| `queue-size` | 1-1000000 | 1000 | Frames the receive queue holds. Frames that arrive when it is full are counted as overruns. |

Examples:

| String | Means |
| :----- | :---- |
| *(empty)* | Channel can0 on this computer |
| `can1` | Channel can1 on this computer |
| `can0;192.168.1.20` | Channel can0 of a bus server on another computer |
| `can0;;35500` | Channel can0 of a separate bus on port 35500 |
| `can2;;;10000` | Channel can2 with a receive queue of 10000 frames |

An invalid string (not a number, out of range) makes `CanalOpen` fail and
return 0. So does a bus server that can not be reached (another computer, or
flag bit 2).

A Qt program reaches a bus on another computer, or on another port, with a
URL as the interface name: `tcp://192.168.1.20:35468/can0`. Note that the Qt
server listens on `localhost` only; a bus that other computers can use must
be forwarded (for example with `ssh -L`) or run by another server.

## Flags

| Bit | Value | Description |
| :-: | :---: | :---------- |
| 0 | 1 | Also receive the frames this interface sends. The bus does not send a frame back to its sender. |
| 1 | 2 | Open the interface for CAN FD frames. Without it `CanalSendFD` of an FD frame returns `CANAL_ERROR_FD_SUPPORT`. |
| 2 | 4 | Never start a bus server; only use one that is running. |

## The bus server

The bus is a TCP server. The first program on a computer that needs it
starts it, in its own process — a Qt program using `virtualcan` or this
driver — and the programs that come later connect to it. The server of the
driver runs as long as an interface of that process is open; when it stops
the other programs lose the bus. The driver then connects again, once a
second, and starts the server again if no other program has done so. See
[The bus protocol](protocol.md).

## Filter and mask

`CanalSetFilter` and `CanalSetMask` select the received frames by id. A frame
is received when

```
((id XOR filter) AND mask) == 0
```

that is, the bits that are one in the mask must be equal in the id and the
filter. The default mask 0 receives everything. Example: filter 0x100 and
mask 0x7ff receive only id 0x100.

## Driver information

`CanalGetDriverInfo` returns an XML description of the configuration string
and the flags (`src/driverinfo.h`). VSCP Works uses it to show a dialog for
them. The format is described in the
[CANAL specification](https://grodansparadis.github.io/vscp-doc-canal/#/canalgetdriverinfo).
