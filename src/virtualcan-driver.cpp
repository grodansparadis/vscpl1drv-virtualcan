// virtualcan-driver.cpp
//
// The driver object of the VSCP Level I (CANAL) driver for the Qt virtual
// CAN bus.
// See virtualcan-driver.h.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "virtualcan-driver.h"

#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
// Helpers
//

// Split "a;b;c" into its parts (empty parts kept)
static std::vector<std::string>
splitConfig(const std::string &str)
{
  std::vector<std::string> parts;
  std::string part;
  std::istringstream in(str);
  while (std::getline(in, part, ';')) {
    // Trim white space
    size_t b = part.find_first_not_of(" \t\r\n");
    size_t e = part.find_last_not_of(" \t\r\n");
    parts.push_back((std::string::npos == b) ? std::string() : part.substr(b, e - b + 1));
  }
  return parts;
}

// Parse a decimal or 0x hex number. Empty gives the default.
static bool
parseNumber(const std::string &str, uint32_t def, uint32_t max, uint32_t &value)
{
  if (str.empty()) {
    value = def;
    return true;
  }
  char *end              = nullptr;
  unsigned long long val = std::strtoull(str.c_str(), &end, 0); // 0x.. = hex
  if ((nullptr == end) || ('\0' != *end) || (val > max)) {
    return false;
  }
  value = (uint32_t) val;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// CVirtualcanDriver
//

CVirtualcanDriver::CVirtualcanDriver()
  : m_flags(0)
  , m_channel(0)
  , m_port(VIRTUALCAN_DEFAULT_PORT)
  , m_maxQueue(VIRTUALCAN_DEFAULT_QUEUE_SIZE)
  , m_bOpen(false)
  , m_bRun(false)
  , m_filter(0)
  , m_mask(0)
  , m_sock(VC_INVALID_SOCKET)
  , m_serverHeld(false)
{
  std::memset(&m_stat, 0, sizeof(m_stat));
  std::memset(&m_status, 0, sizeof(m_status));
}

CVirtualcanDriver::~CVirtualcanDriver()
{
  close();
}

bool
CVirtualcanDriver::parseConfig(const char *config)
{
  std::vector<std::string> parts = splitConfig((nullptr == config) ? "" : config);
  parts.resize(4); // Missing parts are empty, i.e. defaults

  // Channel: "can0" - "can9" or 0 - 9
  std::string channel = parts[0];
  if ((channel.size() > 3) && (0 == channel.compare(0, 3, "can"))) {
    channel = channel.substr(3);
  }
  if (!parseNumber(channel, 0, VIRTUALCAN_CHANNELS - 1, m_channel)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid channel, can0 - can9 (part 1 of the configuration)");
    return false;
  }

  m_host = parts[1].empty() ? std::string("127.0.0.1") : parts[1];

  uint32_t port;
  if (!parseNumber(parts[2], VIRTUALCAN_DEFAULT_PORT, 65535, port) || (0 == port)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid TCP port (part 3 of the configuration)");
    return false;
  }
  m_port = (uint16_t) port;

  uint32_t queue;
  if (!parseNumber(parts[3], VIRTUALCAN_DEFAULT_QUEUE_SIZE, 1000000, queue) || (0 == queue)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid receive queue size (part 4 of the configuration)");
    return false;
  }
  m_maxQueue = queue;
  return true;
}

int
CVirtualcanDriver::open(const char *config, unsigned long flags)
{
  if (m_bOpen) {
    return CANAL_ERROR_INIT_READY;
  }

  m_flags = flags;
  if (!parseConfig(config)) {
    return CANAL_ERROR_PARAMETER;
  }

  m_start = std::chrono::steady_clock::now();
  if (!hwOpen()) {
    setError(CANAL_ERROR_COMMUNICATION, "Unable to connect to the virtual CAN bus");
    return CANAL_ERROR_COMMUNICATION;
  }

  m_bRun   = true;
  m_worker = std::thread(&CVirtualcanDriver::workerThread, this);
  m_bOpen  = true;

  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.channel_status = CANAL_STATUS_ACTIVE;
  return CANAL_ERROR_SUCCESS;
}

void
CVirtualcanDriver::close(void)
{
  if (!m_bRun && !m_worker.joinable()) {
    return;
  }

  m_bRun = false;
  m_hwCv.notify_all();
  if (m_worker.joinable()) {
    m_worker.join();
  }
  hwClose();
  m_bOpen = false;

  // Wake blocking receivers so they can return
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_status.channel_status = CANAL_STATUS_STOPPED;
  }
  m_cv.notify_all();
}

int
CVirtualcanDriver::send(const canalMsgFD &msg, uint32_t /*timeout*/)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }

  const bool fdFrame = (msg.flags & CANAL_IDFLAG_FD);
  if (fdFrame && !isFd()) {
    return CANAL_ERROR_FD_SUPPORT;
  }
  if (fdFrame) {
    // CAN FD has these lengths only
    static const uint8_t fdSizes[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
    bool ok = false;
    for (uint8_t n : fdSizes) {
      ok = ok || (n == msg.sizeData);
    }
    if (!ok) {
      return CANAL_ERROR_MTU;
    }
  }
  else if (msg.sizeData > 8) {
    return CANAL_ERROR_MTU;
  }
  const uint32_t maxId = (msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID;
  if (msg.id > maxId) {
    return CANAL_ERROR_CAN_ID;
  }

  int rv = hwWrite(msg);
  if (CANAL_ERROR_SUCCESS == rv) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_stat.cntTransmitFrames++;
    m_stat.cntTransmitData += msg.sizeData;
  }
  return rv;
}

void
CVirtualcanDriver::addReceived(const canalMsgFD &msgIn)
{
  canalMsgFD msg = msgIn;

  // The filter is applied to the id. A mask bit set to one means that
  // bit must be equal to the filter bit. Mask 0 lets everything through.
  if ((msg.id ^ m_filter) & m_mask) {
    return;
  }

  // Time stamp in microseconds (wraps after ~71 minutes, as in CANAL)
  msg.timestamp = (uint32_t) std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - m_start)
                    .count();

  {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_queue.size() >= m_maxQueue) {
      m_stat.cntOverruns++;
      m_status.channel_status |= CANAL_STATUS_RECIVE_BUFFER_FULL;
      return;
    }
    m_status.channel_status &= ~CANAL_STATUS_RECIVE_BUFFER_FULL;
    m_queue.push_back(msg);
    m_stat.cntReceiveFrames++;
    m_stat.cntReceiveData += msg.sizeData;
  }
  m_cv.notify_one();
}

int
CVirtualcanDriver::receive(canalMsgFD &msg, bool fd, bool block, uint32_t timeout)
{
  std::unique_lock<std::mutex> lock(m_mutex);

  // Classic callers do not get FD frames: drop them from the head
  auto dropFd = [&]() {
    if (!fd) {
      while (!m_queue.empty() && (m_queue.front().flags & CANAL_IDFLAG_FD)) {
        m_queue.pop_front();
      }
    }
  };

  dropFd();
  if (m_queue.empty()) {
    if (!block) {
      return m_bOpen ? CANAL_ERROR_FIFO_EMPTY : CANAL_ERROR_NOT_OPEN;
    }
    auto ready = [&]() {
      dropFd();
      return !m_queue.empty() || !m_bOpen;
    };
    if (CANAL_BLOCK_FOREVER == timeout) {
      m_cv.wait(lock, ready);
    }
    else if (!m_cv.wait_for(lock, std::chrono::milliseconds(timeout), ready)) {
      return CANAL_ERROR_TIMEOUT;
    }
    if (m_queue.empty()) {
      return CANAL_ERROR_NOT_OPEN; // Closed while waiting
    }
  }

  msg = m_queue.front();
  m_queue.pop_front();
  return CANAL_ERROR_SUCCESS;
}

int
CVirtualcanDriver::dataAvailable(bool fd)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  if (fd) {
    return (int) m_queue.size();
  }
  int count = 0;
  for (const auto &m : m_queue) {
    if (!(m.flags & CANAL_IDFLAG_FD)) {
      count++;
    }
  }
  return count;
}

void
CVirtualcanDriver::setFilter(uint32_t filter)
{
  m_filter = filter;
}

void
CVirtualcanDriver::setMask(uint32_t mask)
{
  m_mask = mask;
}

int
CVirtualcanDriver::setBaudrate(uint32_t baudrate)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }
  return hwSetBaudrate(baudrate);
}

void
CVirtualcanDriver::getStatus(canalStatus &status)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  status = m_status;
}

void
CVirtualcanDriver::getStatistics(canalStatistics &statistics)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  statistics = m_stat;
}

void
CVirtualcanDriver::setError(unsigned long code, const std::string &text)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.lasterrorcode    = code;
  m_status.lasterrorsubcode = 0;
  std::strncpy(m_status.lasterrorstr, text.c_str(), sizeof(m_status.lasterrorstr) - 1);
  m_status.lasterrorstr[sizeof(m_status.lasterrorstr) - 1] = '\0';
}

void
CVirtualcanDriver::workerThread(void)
{
  canalMsgFD msg;
  while (m_bRun) {
    std::memset(&msg, 0, sizeof(msg));
    if (hwRead(msg, 100)) {
      addReceived(msg);
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
//                                HARDWARE
//
// The "hardware" is the Qt virtual CAN bus: a TCP connection to the bus
// server. If no server is running on this computer one is started in this
// process (unless VIRTUALCAN_FLAG_NO_SERVER). A lost connection is made
// again, once a second. See docs/protocol.md.
///////////////////////////////////////////////////////////////////////////////

bool
CVirtualcanDriver::hwConnect(void)
{
  // On this computer: make sure there is a bus server. If another program
  // runs it, acquireServer() fails and that server is used. Every open
  // interface of this process keeps a server of this process running.
  if (!m_serverHeld && vcnet::isLocalHost(m_host) && !(m_flags & VIRTUALCAN_FLAG_NO_SERVER)) {
    m_serverHeld = vcnet::acquireServer(m_port);
  }
  vc_socket_t sock = vcnet::connectTo(m_host, m_port, 1000);
  if (VC_INVALID_SOCKET == sock) {
    return false;
  }

  if (!vcnet::sendAll(sock, "connect:can" + std::to_string(m_channel) + "\n")) {
    vcnet::closeSocket(sock);
    return false;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  m_sock = sock;
  m_rxBuf.clear();
  return true;
}

void
CVirtualcanDriver::hwDisconnect(void)
{
  vc_socket_t sock;
  {
    std::lock_guard<std::mutex> lock(m_hwMutex);
    sock   = m_sock;
    m_sock = VC_INVALID_SOCKET;
  }
  if (VC_INVALID_SOCKET != sock) {
    vcnet::sendAll(sock, "disconnect:can" + std::to_string(m_channel) + "\n");
    vcnet::closeSocket(sock);
  }
}

bool
CVirtualcanDriver::hwOpen(void)
{
  if (!vcnet::init()) {
    return false;
  }
  m_nextConnect = std::chrono::steady_clock::now() + std::chrono::seconds(1);
  return hwConnect();
}

void
CVirtualcanDriver::hwClose(void)
{
  hwDisconnect();
  if (m_serverHeld) {
    vcnet::releaseServer(m_port);
    m_serverHeld = false;
  }
  std::lock_guard<std::mutex> lock(m_hwMutex);
  m_hwRx.clear();
  m_rxBuf.clear();
}

int
CVirtualcanDriver::hwWrite(const canalMsgFD &msg)
{
  const std::string line = vcnet::encodeFrame(m_channel, msg);

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (VC_INVALID_SOCKET == m_sock) {
    return CANAL_ERROR_COMMUNICATION; // Not connected now; trying again
  }
  if (!vcnet::sendAll(m_sock, line)) {
    return CANAL_ERROR_COMMUNICATION;
  }

  // The server does not send a frame back to its sender
  if ((m_flags & VIRTUALCAN_FLAG_RECEIVE_OWN) && (m_hwRx.size() < m_maxQueue)) {
    m_hwRx.push_back(msg);
    m_hwCv.notify_one();
  }
  return CANAL_ERROR_SUCCESS;
}

bool
CVirtualcanDriver::hwRead(canalMsgFD &msg, uint32_t timeout)
{
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);

  while (m_bRun) {
    vc_socket_t sock;
    {
      std::lock_guard<std::mutex> lock(m_hwMutex);
      if (!m_hwRx.empty()) {
        msg = m_hwRx.front();
        m_hwRx.pop_front();
        return true;
      }
      sock = m_sock;
    }

    const auto now = std::chrono::steady_clock::now();
    if (now >= end) {
      return false;
    }
    const uint32_t left = (uint32_t) std::chrono::duration_cast<std::chrono::milliseconds>(end - now).count();

    if (VC_INVALID_SOCKET == sock) {
      // Connection lost: try again now and then
      if (now >= m_nextConnect) {
        m_nextConnect = now + std::chrono::seconds(1);
        if (hwConnect()) {
          std::lock_guard<std::mutex> lock(m_mutex);
          m_status.channel_status = CANAL_STATUS_ACTIVE;
          continue;
        }
      }
      std::unique_lock<std::mutex> lock(m_hwMutex);
      m_hwCv.wait_for(lock, std::chrono::milliseconds((left < 50) ? left : 50));
      continue;
    }

    // Short waits so own frames (VIRTUALCAN_FLAG_RECEIVE_OWN) come quickly
    const int rv = vcnet::waitReadable(sock, (left < 10) ? left : 10);
    if (0 == rv) {
      continue;
    }

    char buf[4096];
    const int n = (rv > 0) ? vcnet::receive(sock, buf, (int) sizeof(buf)) : -1;
    if (n <= 0) {
      // The server is gone
      {
        std::lock_guard<std::mutex> lock(m_hwMutex);
        if (m_sock == sock) {
          m_sock = VC_INVALID_SOCKET;
        }
      }
      vcnet::closeSocket(sock);
      setError(CANAL_ERROR_COMMUNICATION, "Lost the connection to the virtual CAN bus server");
      {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status.channel_status = CANAL_STATUS_BUS_OFF;
      }
      m_nextConnect = std::chrono::steady_clock::now();
      continue;
    }

    std::lock_guard<std::mutex> lock(m_hwMutex);
    m_rxBuf.append(buf, (size_t) n);
    size_t nl;
    while (std::string::npos != (nl = m_rxBuf.find('\n'))) {
      std::string line = m_rxBuf.substr(0, nl);
      m_rxBuf.erase(0, nl + 1);
      while (!line.empty() && (('\r' == line.back()) || (' ' == line.back()))) {
        line.pop_back();
      }
      canalMsgFD frame;
      if (vcnet::decodeFrame(line, frame) && (m_hwRx.size() < m_maxQueue)) {
        m_hwRx.push_back(frame);
      }
    }
  }
  return false;
}

int
CVirtualcanDriver::hwSetBaudrate(uint32_t /*baudrate*/)
{
  // A virtual bus has no bit rate
  return CANAL_ERROR_SUCCESS;
}
