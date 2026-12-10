# The bus protocol

The Qt virtual CAN bus is a TCP server. Everything is ASCII text, one line
per message, each line ended with a line feed. This is the protocol of Qt's
`virtualcan` plugin
([source](https://github.com/qt/qtserialbus/blob/dev/src/plugins/canbus/virtualcan/virtualcanbackend.cpp)).

## Client to server

| Line | Means |
| :--- | :---- |
| `connect:can0` | Receive the frames of channel can0. A client can connect to several channels. |
| `disconnect:can0` | Stop receiving channel can0. |
| `can0:<id>#<flags>#<data>` | Send a frame on channel can0. |

## Server to client

| Line | Means |
| :--- | :---- |
| `<id>#<flags>#<data>` | A frame on a channel the client has connected to. |

The server sends a frame to every other client connected to the channel, not
back to the sender.

## Frames

| Part | Format |
| :--- | :----- |
| `id` | The CAN id, decimal. |
| `flags` | Any of `R` (remote request), `X` (extended, 29-bit id), `F` (CAN FD), `B` (bit rate switch), `E` (error state indicator), `L` (local echo, ignored). |
| `data` | The data bytes as hex, two digits each, 0-64 bytes. A remote request carries the requested length as that many zero bytes. |

Example: an extended frame with id 0x123 and the data 12 34 56 on can0:

```
can0:291#X#123456
```

## Port and server

The server listens on `127.0.0.1`, port 35468 unless another port is given.
In Qt the server is started by the first `virtualcan` device of a program
whose interface is on this computer; the driver does the same (unless flag
bit 2 is set). Only one program can listen on a port: the others connect to
it.
