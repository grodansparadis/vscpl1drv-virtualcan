// virtualcan-net.cpp
//
// The Qt virtual CAN bus protocol: TCP sockets, frame lines and the bus
// server. See virtualcan-net.h and docs/protocol.md.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "virtualcan-net.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace vcnet {

namespace {

#ifdef _WIN32
inline bool
inProgress(void)
{
  return WSAGetLastError() == WSAEWOULDBLOCK;
}
#else
inline bool
inProgress(void)
{
  return errno == EINPROGRESS;
}
#endif

void
setNonBlocking(vc_socket_t sock, bool on)
{
#ifdef _WIN32
  u_long mode = on ? 1 : 0;
  ioctlsocket(sock, FIONBIO, &mode);
#else
  int fl = fcntl(sock, F_GETFL, 0);
  fcntl(sock, F_SETFL, on ? (fl | O_NONBLOCK) : (fl & ~O_NONBLOCK));
#endif
}

void
setNoDelay(vc_socket_t sock)
{
  int one = 1;
  setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *) &one, sizeof(one));
}

#ifndef _WIN32
// Writing to a closed connection must not end the host program with SIGPIPE
#ifdef MSG_NOSIGNAL
const int SEND_FLAGS = MSG_NOSIGNAL;
#else
const int SEND_FLAGS = 0;
#endif
#else
const int SEND_FLAGS = 0;
#endif

int
hexValue(char c)
{
  if ((c >= '0') && (c <= '9')) {
    return c - '0';
  }
  if ((c >= 'a') && (c <= 'f')) {
    return c - 'a' + 10;
  }
  if ((c >= 'A') && (c <= 'F')) {
    return c - 'A' + 10;
  }
  return -1;
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// Sockets
//

bool
init(void)
{
#ifdef _WIN32
  static std::once_flag once;
  static bool ok = false;
  std::call_once(once, []() {
    WSADATA wsa;
    ok = (0 == WSAStartup(MAKEWORD(2, 2), &wsa));
  });
  return ok;
#else
  return true;
#endif
}

void
closeSocket(vc_socket_t sock)
{
  if (VC_INVALID_SOCKET == sock) {
    return;
  }
#ifdef _WIN32
  closesocket(sock);
#else
  ::close(sock);
#endif
}

vc_socket_t
connectTo(const std::string &host, uint16_t port, uint32_t timeout)
{
  if (!init()) {
    return VC_INVALID_SOCKET;
  }

  struct addrinfo hints;
  std::memset(&hints, 0, sizeof(hints));
  hints.ai_family   = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  struct addrinfo *res = nullptr;
  const std::string name = (host.empty() || ("localhost" == host)) ? "127.0.0.1" : host;
  const std::string svc  = std::to_string(port);
  if ((0 != getaddrinfo(name.c_str(), svc.c_str(), &hints, &res)) || (nullptr == res)) {
    return VC_INVALID_SOCKET;
  }

  vc_socket_t result = VC_INVALID_SOCKET;
  for (struct addrinfo *ai = res; (nullptr != ai) && (VC_INVALID_SOCKET == result); ai = ai->ai_next) {
    vc_socket_t sock = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (VC_INVALID_SOCKET == sock) {
      continue;
    }
    setNonBlocking(sock, true);
    int rv = connect(sock, ai->ai_addr, (int) ai->ai_addrlen);
    if ((0 != rv) && inProgress()) {
      fd_set wfds;
      FD_ZERO(&wfds);
      FD_SET(sock, &wfds);
      struct timeval tv;
      tv.tv_sec  = timeout / 1000;
      tv.tv_usec = (timeout % 1000) * 1000;
      rv         = (select((int) sock + 1, nullptr, &wfds, nullptr, &tv) > 0) ? 0 : -1;
      if (0 == rv) {
        int err       = 0;
        socklen_t len = sizeof(err);
        getsockopt(sock, SOL_SOCKET, SO_ERROR, (char *) &err, &len);
        rv = err ? -1 : 0;
      }
    }
    if (0 == rv) {
      setNonBlocking(sock, false);
      setNoDelay(sock);
      result = sock;
    }
    else {
      closeSocket(sock);
    }
  }
  freeaddrinfo(res);
  return result;
}

int
receive(vc_socket_t sock, char *buf, int len)
{
  return (int) recv(sock, buf, len, 0);
}

bool
sendAll(vc_socket_t sock, const std::string &data)
{
  size_t sent = 0;
  while (sent < data.size()) {
    int n = send(sock, data.data() + sent, (int) (data.size() - sent), SEND_FLAGS);
    if (n <= 0) {
      return false;
    }
    sent += (size_t) n;
  }
  return true;
}

int
waitReadable(vc_socket_t sock, uint32_t timeout)
{
  fd_set rfds;
  FD_ZERO(&rfds);
  FD_SET(sock, &rfds);
  struct timeval tv;
  tv.tv_sec  = timeout / 1000;
  tv.tv_usec = (timeout % 1000) * 1000;
  int rv     = select((int) sock + 1, &rfds, nullptr, nullptr, &tv);
  if (rv < 0) {
    return -1;
  }
  return (rv > 0) ? 1 : 0;
}

bool
isLocalHost(const std::string &host)
{
  return host.empty() || ("localhost" == host) || (0 == host.compare(0, 4, "127.")) || ("::1" == host);
}

///////////////////////////////////////////////////////////////////////////////
// Frame lines
//

std::string
encodeFrame(unsigned channel, const canalMsgFD &msg)
{
  static const char hex[] = "0123456789abcdef";

  std::string flags;
  if (msg.flags & CANAL_IDFLAG_RTR) {
    flags += 'R';
  }
  if (msg.flags & CANAL_IDFLAG_EXTENDED) {
    flags += 'X';
  }
  if (msg.flags & CANAL_IDFLAG_FD) {
    flags += 'F';
    if (msg.flags & CANAL_IDFLAG_BRS) {
      flags += 'B';
    }
    if (msg.flags & CANAL_IDFLAG_ESI) {
      flags += 'E';
    }
  }

  // A remote request carries the requested length as that many zero bytes
  const bool rtr  = (msg.flags & CANAL_IDFLAG_RTR);
  const uint8_t n = (msg.sizeData > CANAL_FD_MAX_DATA) ? CANAL_FD_MAX_DATA : msg.sizeData;
  std::string data;
  data.reserve(2 * n);
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t b = rtr ? 0 : msg.data[i];
    data += hex[b >> 4];
    data += hex[b & 0x0f];
  }

  return "can" + std::to_string(channel) + ":" + std::to_string(msg.id) + "#" + flags + "#" + data + "\n";
}

bool
decodeFrame(const std::string &line, canalMsgFD &msg)
{
  std::memset(&msg, 0, sizeof(msg));

  const size_t p1 = line.find('#');
  if (std::string::npos == p1) {
    return false;
  }
  const size_t p2 = line.find('#', p1 + 1);
  if (std::string::npos == p2) {
    return false;
  }

  const std::string idStr = line.substr(0, p1);
  const std::string flags = line.substr(p1 + 1, p2 - p1 - 1);
  const std::string data  = line.substr(p2 + 1);

  if (idStr.empty() || (std::string::npos != idStr.find_first_not_of("0123456789"))) {
    return false;
  }
  const unsigned long long id = std::strtoull(idStr.c_str(), nullptr, 10);
  if (id > CAN_MAX_EXTENDED_ID) {
    return false;
  }
  if ((data.size() % 2) || ((data.size() / 2) > CANAL_FD_MAX_DATA)) {
    return false;
  }

  for (size_t i = 0; i < data.size(); i += 2) {
    const int hi = hexValue(data[i]);
    const int lo = hexValue(data[i + 1]);
    if ((hi < 0) || (lo < 0)) {
      return false;
    }
    msg.data[i / 2] = (uint8_t) ((hi << 4) | lo);
  }
  msg.sizeData = (uint8_t) (data.size() / 2);
  msg.id       = (uint32_t) id;

  for (char c : flags) {
    switch (c) {
      case 'R':
        msg.flags |= CANAL_IDFLAG_RTR;
        break;
      case 'X':
        msg.flags |= CANAL_IDFLAG_EXTENDED;
        break;
      case 'F':
        msg.flags |= CANAL_IDFLAG_FD;
        break;
      case 'B':
        msg.flags |= CANAL_IDFLAG_BRS;
        break;
      case 'E':
        msg.flags |= CANAL_IDFLAG_ESI;
        break;
      default:
        break; // 'L' (local echo) and unknown flags
    }
  }

  if (msg.flags & CANAL_IDFLAG_RTR) {
    std::memset(msg.data, 0, sizeof(msg.data)); // Only the length counts
  }
  if (!(msg.flags & CANAL_IDFLAG_EXTENDED) && (msg.id > CAN_MAX_STANDARD_ID)) {
    return false;
  }
  if (!(msg.flags & CANAL_IDFLAG_FD) && (msg.sizeData > CANAL_MAX_DATA)) {
    return false;
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// Server
//
// The same bus server as in Qt: clients register for channels with
// "connect:canN", and every frame line "canN:<frame>" from a client is sent
// as "<frame>" to the other clients registered for canN.
//

namespace {

class Server {
public:
  explicit Server(vc_socket_t listener)
    : m_listener(listener)
    , m_run(true)
    , m_users(0)
  {
    m_thread = std::thread(&Server::loop, this);
  }

  ~Server()
  {
    m_run = false;
    if (m_thread.joinable()) {
      m_thread.join();
    }
    for (auto &c : m_clients) {
      closeSocket(c.sock);
    }
    closeSocket(m_listener);
  }

  int addUsers(int n) { return m_users += n; }

private:
  struct Client {
    vc_socket_t sock;
    std::string buf;
    std::set<std::string> channels;
  };

  void handleLine(size_t from, const std::string &line)
  {
    if (0 == line.compare(0, 8, "connect:")) {
      m_clients[from].channels.insert(line.substr(8));
    }
    else if (0 == line.compare(0, 11, "disconnect:")) {
      m_clients[from].channels.erase(line.substr(11));
    }
    else {
      const size_t colon = line.find(':');
      if (std::string::npos == colon) {
        return;
      }
      const std::string channel = line.substr(0, colon);
      const std::string frame   = line.substr(colon + 1) + "\n";
      for (size_t i = 0; i < m_clients.size(); i++) {
        if ((i != from) && m_clients[i].channels.count(channel)) {
          sendAll(m_clients[i].sock, frame);
        }
      }
    }
  }

  void loop(void)
  {
    while (m_run) {
      fd_set rfds;
      FD_ZERO(&rfds);
      FD_SET(m_listener, &rfds);
      vc_socket_t maxfd = m_listener;
      for (auto &c : m_clients) {
        FD_SET(c.sock, &rfds);
        maxfd = std::max(maxfd, c.sock);
      }
      struct timeval tv;
      tv.tv_sec  = 0;
      tv.tv_usec = 100000;
      if (select((int) maxfd + 1, &rfds, nullptr, nullptr, &tv) <= 0) {
        continue;
      }

      if (FD_ISSET(m_listener, &rfds) && (m_clients.size() < FD_SETSIZE - 1)) {
        vc_socket_t s = accept(m_listener, nullptr, nullptr);
        if (VC_INVALID_SOCKET != s) {
          setNoDelay(s);
          m_clients.push_back(Client{ s, std::string(), {} });
        }
      }

      for (size_t i = 0; i < m_clients.size();) {
        Client &c = m_clients[i];
        if (!FD_ISSET(c.sock, &rfds)) {
          i++;
          continue;
        }
        char buf[4096];
        int n = recv(c.sock, buf, sizeof(buf), 0);
        if (n <= 0) {
          closeSocket(c.sock);
          m_clients.erase(m_clients.begin() + i);
          continue;
        }
        c.buf.append(buf, (size_t) n);
        size_t nl;
        while (std::string::npos != (nl = m_clients[i].buf.find('\n'))) {
          std::string line = m_clients[i].buf.substr(0, nl);
          m_clients[i].buf.erase(0, nl + 1);
          while (!line.empty() && (('\r' == line.back()) || (' ' == line.back()))) {
            line.pop_back();
          }
          if (!line.empty()) {
            handleLine(i, line);
          }
        }
        i++;
      }
    }
  }

  vc_socket_t m_listener;
  std::atomic<bool> m_run;
  int m_users;
  std::thread m_thread;
  std::vector<Client> m_clients;
};

std::mutex g_serverMutex;
std::map<uint16_t, std::unique_ptr<Server>> g_servers;

vc_socket_t
listenOn(uint16_t port)
{
  vc_socket_t sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (VC_INVALID_SOCKET == sock) {
    return VC_INVALID_SOCKET;
  }
#ifdef _WIN32
  // Do not share the port with a server that is already there
  int excl = 1;
  setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *) &excl, sizeof(excl));
#else
  int reuse = 1; // Allow a restart while old connections are in TIME_WAIT
  setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
  struct sockaddr_in addr;
  std::memset(&addr, 0, sizeof(addr));
  addr.sin_family      = AF_INET;
  addr.sin_port        = htons(port);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if ((0 != bind(sock, (struct sockaddr *) &addr, sizeof(addr))) || (0 != listen(sock, 16))) {
    closeSocket(sock);
    return VC_INVALID_SOCKET;
  }
  return sock;
}

} // namespace

bool
acquireServer(uint16_t port)
{
  if (!init()) {
    return false;
  }
  std::lock_guard<std::mutex> lock(g_serverMutex);
  auto it = g_servers.find(port);
  if (it == g_servers.end()) {
    vc_socket_t listener = listenOn(port);
    if (VC_INVALID_SOCKET == listener) {
      return false; // Another program has the port
    }
    it = g_servers.emplace(port, std::unique_ptr<Server>(new Server(listener))).first;
  }
  it->second->addUsers(1);
  return true;
}

void
releaseServer(uint16_t port)
{
  std::unique_ptr<Server> stop;
  {
    std::lock_guard<std::mutex> lock(g_serverMutex);
    auto it = g_servers.find(port);
    if ((it != g_servers.end()) && (0 == it->second->addUsers(-1))) {
      stop = std::move(it->second);
      g_servers.erase(it);
    }
  }
  // stop is destroyed here, outside the lock: the thread is joined
}

} // namespace vcnet
