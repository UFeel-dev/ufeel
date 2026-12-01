# Heart Rate

> [<- Back to README](../README.md)

UFeel reads heart rate from a smartwatch or a dedicated sensor.

## Smartwatch

1. Install the [ufeel-watch](https://github.com/UFeel-dev/ufeel-watch) app on your watch.
2. Connect the watch and your computer to the same Wi-Fi.
3. Open UDP port `9999` on your computer:

```bash
sudo ufw allow 9999/udp                                                           # Ubuntu
sudo firewall-cmd --permanent --add-port=9999/udp && sudo firewall-cmd --reload   # Fedora
```

4. Tap **Start** in the watch app and keep the watch on your wrist. The first reading usually takes 10-20 seconds.

The watch sends the BPM as plain text in a UDP packet to port `9999`: `72`, or `4821:72` with a pairing code.

### Pairing

After `ufeel_set_heart_rate_pairing_code(processor, "4821")`, only `4821:BPM` packets are read, and only from the first watch that sends one, until it is silent for 10 seconds. Enter the same code in the watch app. Without a code, every packet is read. Packets are not encrypted: anyone on the network can read the code.

## Bluetooth strap or watch

Any device with the standard Heart Rate Service (0x180D): chest straps, arm bands, and watches in heart-rate broadcast mode.

1. Pair it once in the system Bluetooth settings. UFeel does not scan, so other Bluetooth devices (headsets) are not disturbed.
2. Wear it. UFeel connects to it within a few seconds and reconnects when it comes back in range.

These devices also send the RR intervals (time between beats). `ufeel_get_heart_rate_variability()` gives their RMSSD over the last minute, which drops under stress. Linux builds need `libdbus-1-dev` (Ubuntu) or `dbus-devel` (Fedora): without it, the Bluetooth source is left out.

## Dedicated sensor

A local HTTP server at `http://localhost:8000` must answer with:

```json
{"bpm": 72}
```

## Choosing a source

| Value | Behavior |
| --- | --- |
| `Auto` (default) | Uses the sensor if available, otherwise the watch app, otherwise a Bluetooth device |
| `Sensor` | Dedicated sensor only |
| `Watch` | Smartwatch app only |
| `Bluetooth` | Bluetooth Heart Rate Service only |

```cpp
HeartRateSensorDetector detector(HeartRateSourceType::Watch);
```

`HeartRateSensorDetector` also takes the watch UDP port and the sensor URL. To choose the sources of a `DataProcessor`, pass them in `DataProcessorDevices::heartRateSources`. An empty list uses `Auto`:

```cpp
DataProcessorDevices devices;
devices.heartRateSources.push_back(std::make_unique<WatchHeartRateSource>(9999));
DataProcessor processor(modelDirectory, speechModelPath, std::move(devices));
```

The C API always uses `Auto`.

## Status

`bpm` is only valid when `status` is `Valid`.

| Status | Value | Meaning |
| --- | --- | --- |
| `Valid` | 3 | Fresh reading |
| `NoData` | 4 | Nothing received, or last reading older than 5 seconds |
| `JsonParseError`, `JsonParseOutOfRange`, `RequestFailed` | 0-2 | Sensor errors (invalid JSON, missing `bpm`, request failed) |

## Troubleshooting

Always `NoData` with the watch:

- Check that UDP port `9999` is open and both devices are on the same network.
- If your router blocks broadcast, set `TARGET` to your computer's IP in the watch app.
- Check that the watch app holds the pairing code shown by the game.
- Test the receiver without the watch: `echo 72 | nc -u -w0 127.0.0.1 9999` (`echo 4821:72` with a pairing code)
