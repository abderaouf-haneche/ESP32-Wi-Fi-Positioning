# Wi-Fi RSSI locator (ESP32-S3, ESP-IDF)

Scans the Wi-Fi access points around the board and shows for each one:

- **SSID**: the network name
- **BSSID**: the MAC address of the access point
- **RSSI**: signal strength in dBm, smoothed between scans
- **Estimated distance** in metres

The board runs in **APSTA mode**: it opens its own Wi-Fi network (`ESP32-Locator`), serves a
**web page** on it, and scans the surroundings at the same time. Join that network from a phone or
a computer to watch the live data and to calibrate the distance. The board does not have to connect
to any other network.

## Using the web page

1. Flash and start the board (see [Build and flash](#build-and-flash)).
2. Join the **ESP32-Locator** Wi-Fi network (password **12345678**).
3. Open **http://192.168.4.1** in a browser.
4. The nearby networks are listed live with SSID, MAC address, dBm (with the min..max range),
   channel and estimated distance.

The network name and password are the same on every board. Change `AP_SSID` and `AP_PASS` in
`main/main.c` if that matters where you use it.

### 10 second calibration

Signal strength moves even when nothing else does, so each calibration point is measured over a
period of time:

1. Press **Select** next to a network in the table.
2. Enter your real distance to that access point in metres.
3. Press **Start measurement (10 s)** and stay in the same spot. The board scans faster during that
   time and shows the minimum, maximum and average of the dBm samples.
4. Move to another distance and repeat, for example 1 m, 2 m and 4 m.
5. After at least 2 different distances, `RSSI@1m` and `n` (the path loss exponent) are fitted by
   linear regression, and all distance estimates use the new values. **Reset points** starts over.

The board keeps up to 16 points. They are lost when it restarts
([#3](https://github.com/ozkanerbatuhan/ESP32-Wi-Fi-Positioning/issues/3)).

## Build and flash

You need [ESP-IDF 6.0](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32s3/get-started/index.html).
Open its terminal (or run its `export` script), then:

```bash
git clone https://github.com/ozkanerbatuhan/ESP32-Wi-Fi-Positioning
cd ESP32-Wi-Fi-Positioning
idf.py set-target esp32s3        # only the first time
idf.py build
idf.py -p PORT flash monitor
```

`PORT` is the serial port of the board:

| System | Looks like | How to find it |
|---|---|---|
| Windows | `COM5` | Device Manager, "Ports (COM & LPT)" |
| Linux | `/dev/ttyUSB0` or `/dev/ttyACM0` | `ls /dev/ttyUSB* /dev/ttyACM*` |
| macOS | `/dev/cu.usbmodem1101` | `ls /dev/cu.*` |

## How the distance is estimated

The code uses the log-distance path loss model:

```
distance = 10 ^ ((RSSI@1m - rssi) / (10 * n))
```

Two values depend on your surroundings. The calibration above sets both; until then the defaults in
`main/main.c` are used:

- `RSSI@1m` (`s_rssi_at_1m`, default -40 dBm): the signal strength exactly 1 m from the access point.
- `n` (`s_path_loss`, default 2.7): 2.0 is open space, 3.0 to 3.5 is indoors with walls.

## Position from several access points (planned)

The firmware stops at one distance per access point. Combining at least three access points with known
positions into an x, y position is not written yet; see
[#1](https://github.com/ozkanerbatuhan/ESP32-Wi-Fi-Positioning/issues/1).

## What accuracy to expect

RSSI moves by 5 dBm or more because of reflections, people walking by and the direction of the antenna.
Expect an error of a few metres indoors. No measured accuracy figures have been published for this
project yet. Ways to improve it:

- Average over more scans: lower `RSSI_EMA_ALPHA` in `main/main.c`.
- Calibrate in the room where you will use it.
- For better accuracy look at **Wi-Fi FTM (RTT)**, which the ESP32-S3 supports
  (`esp_wifi_ftm_initiate_session`). It measures the round trip time instead of the signal strength, but
  the access points have to support it.
- Another way is **fingerprinting**: record the RSSI values at known spots and compare with them later.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The
[open issues](https://github.com/ozkanerbatuhan/ESP32-Wi-Fi-Positioning/issues) say what to change and
which file to open.

## License

MIT, see [LICENSE](LICENSE).
