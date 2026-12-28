# Changes in vscpl1drv-virtualcan

## Unreleased

- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
## 26.12.2 - 2026-12-13

- First version: a CANAL driver for the Qt virtual CAN bus (channels can0 -
  can9, CAN FD, a bus server of its own when none is running, reconnect).
  Made from vscpl1drv-template.
