# Heart rate

> [<- Back to README](../README.md)

UFeel reads heart rate from a Bluetooth strap or watch, a watch running the ufeel-watch app, or a dedicated sensor.

A smartwatch works in one of three ways:

- Its built-in heart-rate broadcast, often in the settings of Garmin, Polar, Coros and Suunto watches. See [Bluetooth strap or watch](#bluetooth-strap-or-watch).
- A heart-rate broadcast app installed from the watch's store, for watches without the built-in option (most Wear OS watches). Same section.
- The [ufeel-watch](https://github.com/UFeel-dev/ufeel-watch) app over Wi-Fi, installed by sideloading. See [Smartwatch app](#smartwatch-app).

Some Bluetooth devices also give heart-rate variability.

## Smartwatch app

1. Install the [ufeel-watch](https://github.com/UFeel-dev/ufeel-watch) app on your watch.
2. Connect the watch and your computer to the same Wi-Fi.
3. Open UDP port `9999` on your computer:

```bash
sudo ufw allow 9999/udp                                                           # Ubuntu
sudo firewall-cmd --permanent --add-port=9999/udp && sudo firewall-cmd --reload   # Fedora
```

On Windows, in an administrator PowerShell:

```powershell
New-NetFirewallRule -DisplayName "UFeel watch" -Direction Inbound -Protocol UDP -LocalPort 9999 -Action Allow
```

4. Tap **Start** in the watch app and keep the watch on your wrist. The first reading usually takes 10-20 seconds.

The watch sends the BPM as plain text in a UDP packet to port `9999`, such as `72`, or `4821:72` with a pairing code.

### Pairing

After `ufeel_set_heart_rate_pairing_code(processor, "4821")`, only `4821:BPM` packets are read, and only from the first watch that sends one, until it is silent for 12 seconds. Enter the same code in the watch app. Without a code, every packet is read. Packets are not encrypted, so anyone on the network can read the code.

## Bluetooth strap or watch

Any device with the standard Heart Rate Service (0x180D) works, such as chest straps, arm bands, and watches in heart-rate broadcast mode. On a watch, turn on its built-in heart-rate broadcast, or install a heart-rate broadcast app from its store and start it.

1. On a watch, start the broadcast before pairing. Some apps only broadcast during a workout.
2. Pair it once in the system Bluetooth settings. UFeel does not scan, so other Bluetooth devices (headsets) are not disturbed.
3. Wear it. UFeel connects to it within 30 s, and reconnects when it comes back in range.

Some of these devices also send the RR intervals (time between beats). `ufeel_get_heart_rate_variability()` gives their RMSSD over the last minute, which drops under stress. Without RR intervals, as with some watch apps, it returns `UFEEL_STATUS_NO_HEARTRATE`.

## Dedicated sensor

A local HTTP server at `http://localhost:8000` must answer with:

```json
{"bpm": 72}
```

## Choosing a source

The sources open when the heart rate is read for the first time.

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

`bpm` is only valid when `status` is `UFEEL_HEARTRATE_STATUS_VALID`.

| `UFEEL_HEARTRATE_STATUS_*` | Value | Meaning |
| --- | --- | --- |
| `INTERNAL_ERROR` | 0 | Unexpected failure |
| `UNSUPPORTED_FEATURE` | 2 | Heart rate is not built in |
| `VALID` | 7 | Fresh reading |
| `NO_DATA` | 8 | Nothing received, or last reading older than 5 seconds (12 for the watch app) |
| `REQUEST_FAILED` | 9 | The dedicated sensor did not answer |
| `JSON_PARSE_ERROR` | 10 | The dedicated sensor sent invalid JSON |
| `JSON_PARSE_OUT_OF_RANGE` | 11 | The dedicated sensor sent no `bpm` |
| `WRONG_PAIRING_CODE` | 12 | A watch is sending with another pairing code, or without one |

## Troubleshooting

`WRONG_PAIRING_CODE`: enter the code shown by the game in the watch app. Each game has its own code.

Always `NO_DATA` with the watch:

- Check that UDP port `9999` is open and both devices are on the same network.
- If your router blocks broadcast, set `TARGET` to your computer's IP in the watch app.
- Test the receiver without the watch: `echo 72 | nc -u -w0 127.0.0.1 9999` (`echo 4821:72` with a pairing code)

Always `NO_DATA` with a Bluetooth watch: start the broadcast, remove the watch from the system Bluetooth settings and pair it again.
