// driverinfo.h
//
// What CanalGetDriverInfo returns: an XML description of the configuration
// string and the flags, so that a host such as VSCP Works can show a dialog
// for them. Format: https://grodansparadis.github.io/vscp-doc-canal/#/canalgetdriverinfo
//
// Update it when the configuration string or the flags change.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef DRIVERINFO_H
#define DRIVERINFO_H

// clang-format off
#define DRIVER_INFO_XML \
"<?xml version = \"1.0\" encoding = \"UTF-8\" ?>\n" \
"<config>\n" \
"  <description format=\"text\">VSCP Level I (CANAL) driver for the Qt virtual CAN bus: one CAN bus over TCP for CANAL hosts and Qt programs (the Qt virtualcan CAN bus plugin), without hardware.</description>\n" \
"  <level>1</level>\n" \
"  <blocking>yes</blocking>\n" \
"  <infourl>https://github.com/grodansparadis/vscpl1drv-virtualcan</infourl>\n" \
"  <items>\n" \
"    <item optional=\"true\" type=\"string\" description=\"Channel, can0 to can9 (default can0).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"string\" description=\"Host of the bus server (default this computer).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"uint32\" min=\"1\" max=\"65535\" description=\"TCP port of the bus server (default 35468, as Qt).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"uint32\" min=\"1\" max=\"1000000\" description=\"Size of the receive queue in frames (default 1000).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"  </items>\n" \
"  <flags>\n" \
"    <bit pos=\"0\" width=\"1\" type=\"bool\" description=\"Also receive the frames this interface sends.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"    <bit pos=\"1\" width=\"1\" type=\"bool\" description=\"Open the interface for CAN FD frames.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"    <bit pos=\"2\" width=\"1\" type=\"bool\" description=\"Never start a bus server; only use one that is running.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-virtualcan/blob/master/docs/configure.md\" />\n" \
"  </flags>\n" \
"</config>\n"
// clang-format on

#endif
