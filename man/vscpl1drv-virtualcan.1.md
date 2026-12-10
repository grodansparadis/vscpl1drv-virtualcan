% VSCPL1DRV-VIRTUALCAN(1) VSCP Level I driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl1drv-virtualcan - VSCP Level I (CANAL) driver for the Qt virtual CAN bus

# SYNOPSIS

**vscpl1drv-virtualcan.so** (Linux), **vscpl1drv-virtualcan.dylib** (macOS),
**vscpl1drv-virtualcan.dll** (Windows)

A CANAL driver. It is loaded by the VSCP daemon (**vscpd**(8)), VSCP Works,
**vscp-cli**, the VSCP simulator or any other program that uses the CANAL
API. The host passes a configuration string and flags to **CanalOpen**.

# DESCRIPTION

**vscpl1drv-virtualcan** connects to the virtual CAN bus of Qt's
*virtualcan* CAN bus plugin: a TCP server, normally on port 35468 of this
computer, with ten channels *can0* to *can9*. A frame sent on a channel is
received by every other program connected to the same channel, CANAL hosts
and Qt programs alike. No hardware or library is needed.

When no program runs the bus server on this computer, the driver starts it
in its own process. It runs as long as an interface of that process is open.
Programs that are started later join that bus. A lost connection to the
server is made again once a second (and the server is started again if no
other program has done so).

Standard and extended ids, remote frames and CAN FD frames are carried.
Several interfaces can be open at the same time.

# CONFIGURATION STRING

The configuration string is a semicolon separated list. All parts are
optional; numbers are decimal or hex (0x...).

    channel;host;port;queue-size

*channel*
:   The bus channel, *can0* to *can9* (or 0 to 9). Default *can0*.

*host*
:   Host of the bus server. Default this computer (127.0.0.1). A bus server
    is only started on this computer.

*port*
:   TCP port of the bus server, default 35468 (as Qt).

*queue-size*
:   Size of the receive queue in frames, 1 to 1000000, default 1000. Frames
    that arrive when the queue is full are counted as overruns.

An invalid configuration string, or no bus server that can be reached,
makes **CanalOpen** fail.

# FLAGS

Bit 0 (1)
:   Also receive the frames this interface sends. The bus does not send a
    frame back to its sender.

Bit 1 (2)
:   Open the interface for CAN FD. Without it **CanalSendFD** of an FD frame
    returns CANAL_ERROR_FD_SUPPORT.

Bit 2 (4)
:   Never start a bus server; only use one that is running.

# FILTER AND MASK

**CanalSetFilter** and **CanalSetMask** select the received frames by id. A
frame is received when ((id XOR filter) AND mask) is zero, that is, mask bits
that are one must match the filter. The default mask 0 receives everything.

# CAN FD

Hosts that use the standard functions (**CanalReceive**,
**CanalBlockingReceive**) never get CAN FD frames; they are skipped. The FD
functions (**CanalSendFD**, **CanalBlockingSendFD**, **CanalReceiveFD**,
**CanalBlockingReceiveFD**) handle both classic and FD frames. FD frames can
have 0-8, 12, 16, 20, 24, 32, 48 or 64 data bytes.

# EXAMPLES

Configuration of the driver in the VSCP daemon (*/etc/vscp/vscpd.json*):

    "drivers": {
      "level1": [
        {
          "enable": true,
          "name": "virtualcan",
          "config": "can0",
          "flags": 0,
          "translation": 0,
          "path": "/var/lib/vscp/drivers/level1/vscpl1drv-virtualcan.so",
          "guid": "FF:FF:FF:FF:FF:FF:FF:F5:00:00:00:00:00:00:00:00"
        }
      ]
    }

Watch channel can0 with **vscp-dump**(1), and send a frame from another
terminal with **vscp-send**(1) or from VSCP Works (a raw CAN connection
with the Qt plugin *virtualcan*, interface *can0*):

    vscp-dump -i canal --driver /var/lib/vscp/drivers/level1/vscpl1drv-virtualcan.so \
              --driver-config "can0"

# FILES

*/var/lib/vscp/drivers/level1/vscpl1drv-virtualcan.so*
:   The driver (Linux).

# SEE ALSO

**vscpd**(8), **vscp-dump**(1), **vscp-send**(1), **vscpsim**(1)

The CANAL API: <https://grodansparadis.github.io/vscp-doc-canal>

Qt virtual CAN bus: <https://doc.qt.io/qt-6/qtserialbus-virtualcan-overview.html>

The source code and the documentation:
<https://github.com/grodansparadis/vscpl1drv-virtualcan>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. MIT license.
