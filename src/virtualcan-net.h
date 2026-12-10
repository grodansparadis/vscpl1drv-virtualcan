// virtualcan-net.h
//
// The Qt virtual CAN bus protocol: TCP sockets, frame lines and the bus
// server. See docs/protocol.md.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef VIRTUALCAN_NET_H
#define VIRTUALCAN_NET_H

#include <cstdint>
#include <string>

#include <canal.h>

#ifdef _WIN32
#include <winsock2.h>
typedef SOCKET vc_socket_t;
#define VC_INVALID_SOCKET INVALID_SOCKET
#else
typedef int vc_socket_t;
#define VC_INVALID_SOCKET (-1)
#endif

/// The TCP port Qt's virtual CAN bus uses
#define VIRTUALCAN_DEFAULT_PORT 35468

/// Number of channels (can0 - can9)
#define VIRTUALCAN_CHANNELS 10

namespace vcnet {

/// Start the socket library (Windows). Safe to call more than once.
bool
init(void);

/*!
  Connect to host:port.
  @param timeout Milliseconds to wait for the connection
  @return The socket or VC_INVALID_SOCKET
*/
vc_socket_t
connectTo(const std::string &host, uint16_t port, uint32_t timeout);

void
closeSocket(vc_socket_t sock);

/// Read what is there, at most len bytes. Returns <= 0 if the connection is gone.
int
receive(vc_socket_t sock, char *buf, int len);

/// Send all of data. Returns false if the connection is gone.
bool
sendAll(vc_socket_t sock, const std::string &data);

/*!
  Wait at most timeout ms for data to read.
  @return 1 when there is data (or the peer closed), 0 on time-out, -1 on error
*/
int
waitReadable(vc_socket_t sock, uint32_t timeout);

/// True if host is this computer ("", "localhost", "127.x.x.x", "::1")
bool
isLocalHost(const std::string &host);

/*!
  A frame as the line a client sends for channel can<channel>:
  "can<channel>:<id>#<flags>#<hex data>\n". The flags are R (remote),
  X (extended), F (CAN FD), B (bit rate switch) and E (error state).
*/
std::string
encodeFrame(unsigned channel, const canalMsgFD &msg);

/*!
  A line from the server, "<id>#<flags>#<hex data>" (without the line feed),
  as a frame. Returns false if the line is not a frame.
*/
bool
decodeFrame(const std::string &line, canalMsgFD &msg);

/*!
  Make sure a bus server listens on 127.0.0.1:port in this process, if no
  other program does already. Every successful call needs a release().
  @return true if this process now runs a server on the port (started now or
          before); false if the port is taken by another program (whose
          server can be used) or the server could not start.
*/
bool
acquireServer(uint16_t port);

/// Stop the server of this process when the last user is gone
void
releaseServer(uint16_t port);

} // namespace vcnet

#endif
