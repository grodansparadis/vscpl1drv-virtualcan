# Changes in vscpl1drv-virtualcan

## v26.12.9 - 2026-12-29

- Packages: a Debian package for amd64, arm64 and armhf (Raspberry Pi), built in Debian bookworm, also in the VSCP apt repository, https://apt.vscp.org
- CI: a version tag makes the release, with the changes, all packages and their checksums, and the PDF manual (`.github/workflows/release.yml`; run by hand it is a dry run)
- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read

## 26.12.2 - 2026-12-13

- First version: a CANAL driver for the Qt virtual CAN bus (channels can0 -
  can9, CAN FD, a bus server of its own when none is running, reconnect).
  Made from vscpl1drv-template.
