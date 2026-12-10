# Test and use

## The tests

```bash
ctest --test-dir build --output-on-failure
```

| Test | What it checks |
| :--- | :------------- |
| `driver` | `tests/test-driver.cpp` loads the built library with `dlopen` (`LoadLibrary` on Windows), finds every CANAL function by name and checks them on a bus of its own (port 35477): versions, driver information, invalid handles and configurations, frames between two interfaces, standard, extended and remote frames, 500 frames in order, filter/mask, statistics, status, separate channels, CAN FD, own frames, the bus server staying up while an interface is open, closing while another thread waits. |
| `qt_interop` | `tests/test-qt-interop.cpp` (built when Qt 6 SerialBus is found) runs the driver against Qt's own `virtualcan` plugin: with Qt's bus server and with the driver's, frames both ways. |
| `update_version` | The version updater used by the *Update version* workflow. |

## Try it with vscp-cli

[vscp-cli](https://github.com/grodansparadis/vscp-cli) can use any CANAL
driver with `-i canal`. In one terminal:

```bash
vscp-dump -i canal --driver build/vscpl1drv-virtualcan.so --driver-config "can0"
```

and in another one send an event (CLASS1.MEASUREMENT, temperature):

```bash
vscp-send -i canal --driver build/vscpl1drv-virtualcan.so --driver-config "can0" \
          --class 10 --type 6 --data 0x80,0x01,0x23
```

## Use it in VSCP Works

* As a VSCP connection: add a *CANAL* connection with this driver and the
  configuration string `can0`.
* As a raw CAN bus: add a *Raw CAN* connection with the Qt CAN bus plugin
  `virtualcan` and the interface `can0`, or with this driver as a CANAL
  driver. Every program on `can0` sees the frames.

## Use it in the VSCP daemon

In `/etc/vscp/vscpd.json`:

```json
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
```

## Use it in the VSCP simulator

```bash
vscpsim -i canal -c "/var/lib/vscp/drivers/level1/vscpl1drv-virtualcan.so;can0"
```
