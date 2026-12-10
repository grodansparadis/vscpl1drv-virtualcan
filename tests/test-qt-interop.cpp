// test-qt-interop.cpp
//
// The driver against Qt's own virtual CAN bus (the "virtualcan" Qt CAN bus
// plugin): frames both ways, with Qt's server and with the driver's server.
// Built only when Qt 6 SerialBus is found.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include <QCanBus>
#include <QCanBusDevice>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QLibrary>
#include <QThread>
#include <QVariant>

#include <canal.h>

#include <cstdio>
#include <cstring>
#include <memory>

#ifdef _WIN32
#define CALLCONV __stdcall
#else
#define CALLCONV
#endif

typedef long(CALLCONV *fnOpen)(const char *, unsigned long);
typedef int(CALLCONV *fnClose)(long);
typedef int(CALLCONV *fnSendFD)(long, PCANALMSGFD);
typedef int(CALLCONV *fnReceiveFD)(long, PCANALMSGFD);

static int g_failed = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    g_checks++;                                                                                                        \
    if (!(cond)) {                                                                                                     \
      g_failed++;                                                                                                      \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                      \
    }                                                                                                                  \
  } while (0)

static fnOpen canalOpen;
static fnClose canalClose;
static fnSendFD canalSendFD;
static fnReceiveFD canalReceiveFD;

/// Run the event loop (Qt's server and device live in this thread)
static void
spin(int ms)
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    QThread::msleep(2);
  }
}

/// Wait for a frame from the driver while the event loop runs
static bool
driverReceive(long h, canalMsgFD &msg, int ms)
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    if (CANAL_ERROR_SUCCESS == canalReceiveFD(h, &msg)) {
      return true;
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    QThread::msleep(2);
  }
  return false;
}

/// Wait for a frame on the Qt device
static bool
qtReceive(QCanBusDevice *dev, QCanBusFrame &frame, int ms)
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    if (dev->framesAvailable()) {
      frame = dev->readFrame();
      return true;
    }
    QThread::msleep(2);
  }
  return false;
}

static std::unique_ptr<QCanBusDevice>
qtDevice(const QString &url)
{
  QString err;
  std::unique_ptr<QCanBusDevice> dev(QCanBus::instance()->createDevice("virtualcan", url, &err));
  if (!dev) {
    std::printf("FAIL: Qt virtualcan device %s: %s\n", qPrintable(url), qPrintable(err));
    return dev;
  }
  dev->setConfigurationParameter(QCanBusDevice::CanFdKey, true);
  dev->connectDevice();
  QElapsedTimer t;
  t.start();
  while ((QCanBusDevice::ConnectedState != dev->state()) && (t.elapsed() < 3000)) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
  }
  return dev;
}

/// Frames both ways between a Qt device and the driver
static void
exchange(QCanBusDevice *dev, long h)
{
  // Qt to driver: extended data frame
  QCanBusFrame f(0x1234567, QByteArray::fromHex("0102030405"));
  f.setExtendedFrameFormat(true);
  CHECK(dev->writeFrame(f));
  canalMsgFD msg;
  CHECK(driverReceive(h, msg, 2000));
  CHECK((msg.id == 0x1234567) && (msg.flags & CANAL_IDFLAG_EXTENDED) && (msg.sizeData == 5) && (msg.data[4] == 5));

  // Qt to driver: CAN FD with bit rate switch
  QCanBusFrame fd(0x123, QByteArray(48, '\x5a'));
  fd.setFlexibleDataRateFormat(true);
  fd.setBitrateSwitch(true);
  CHECK(dev->writeFrame(fd));
  CHECK(driverReceive(h, msg, 2000));
  CHECK((msg.id == 0x123) && (msg.flags & CANAL_IDFLAG_FD) && (msg.flags & CANAL_IDFLAG_BRS) && (msg.sizeData == 48));

  // Driver to Qt: standard data frame
  std::memset(&msg, 0, sizeof(msg));
  msg.id       = 0x7ff;
  msg.sizeData = 2;
  msg.data[0]  = 0xab;
  msg.data[1]  = 0xcd;
  CHECK(canalSendFD(h, &msg) == CANAL_ERROR_SUCCESS);
  QCanBusFrame rx;
  CHECK(qtReceive(dev, rx, 2000));
  CHECK((rx.frameId() == 0x7ff) && !rx.hasExtendedFrameFormat() && (rx.payload() == QByteArray::fromHex("abcd")));

  // Driver to Qt: remote request and CAN FD with error state indicator
  std::memset(&msg, 0, sizeof(msg));
  msg.flags    = CANAL_IDFLAG_RTR | CANAL_IDFLAG_EXTENDED;
  msg.id       = 0x18ff00aa;
  msg.sizeData = 3;
  CHECK(canalSendFD(h, &msg) == CANAL_ERROR_SUCCESS);
  CHECK(qtReceive(dev, rx, 2000));
  CHECK((rx.frameType() == QCanBusFrame::RemoteRequestFrame) && rx.hasExtendedFrameFormat() && (rx.frameId() == 0x18ff00aa));

  std::memset(&msg, 0, sizeof(msg));
  msg.flags    = CANAL_IDFLAG_FD | CANAL_IDFLAG_ESI;
  msg.id       = 0x42;
  msg.sizeData = 64;
  msg.data[63] = 0x3f;
  CHECK(canalSendFD(h, &msg) == CANAL_ERROR_SUCCESS);
  CHECK(qtReceive(dev, rx, 2000));
  CHECK(rx.hasFlexibleDataRateFormat() && rx.hasErrorStateIndicator() && (rx.payload().size() == 64) &&
        (rx.payload().at(63) == 0x3f));
}

int
main(int argc, char **argv)
{
  QCoreApplication app(argc, argv);
  if (argc < 2) {
    std::printf("Usage: %s path-to-driver\n", argv[0]);
    return 2;
  }
  if (!QCanBus::instance()->plugins().contains("virtualcan")) {
    std::printf("SKIP: Qt has no virtualcan plugin\n");
    return 77;
  }

  QLibrary lib(QString::fromLocal8Bit(argv[1]));
  if (!lib.load()) {
    std::printf("FAIL: unable to load %s: %s\n", argv[1], qPrintable(lib.errorString()));
    return 1;
  }
  canalOpen      = (fnOpen) lib.resolve("CanalOpen");
  canalClose     = (fnClose) lib.resolve("CanalClose");
  canalSendFD    = (fnSendFD) lib.resolve("CanalSendFD");
  canalReceiveFD = (fnReceiveFD) lib.resolve("CanalReceiveFD");
  if (!canalOpen || !canalClose || !canalSendFD || !canalReceiveFD) {
    std::printf("FAIL: missing CANAL functions\n");
    return 1;
  }

  // --- Qt's server: the Qt device starts it, the driver connects --------------
  {
    auto dev = qtDevice("tcp://127.0.0.1:35479/can3");
    CHECK(dev && (QCanBusDevice::ConnectedState == dev->state()));
    long h = canalOpen("can3;127.0.0.1;35479", 2); // CAN FD
    CHECK(h > 0);
    spin(200);
    if (dev && (h > 0)) {
      exchange(dev.get(), h);
    }
    canalClose(h);
    dev->disconnectDevice();
  }

  // --- The driver's server: the driver starts it, the Qt device connects ------
  {
    long h = canalOpen("can4;;35480", 2);
    CHECK(h > 0);
    auto dev = qtDevice("tcp://127.0.0.1:35480/can4");
    CHECK(dev && (QCanBusDevice::ConnectedState == dev->state()));
    spin(200);
    if (dev && (h > 0)) {
      exchange(dev.get(), h);
    }
    dev->disconnectDevice();
    canalClose(h);
  }

  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
