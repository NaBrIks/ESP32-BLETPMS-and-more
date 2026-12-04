# TPMS antenna comparison

`s3-antenna` targets an ESP32-S3 DevKitC with an external-antenna
module, 16 MiB flash, 8 MiB octal PSRAM and a WS2812 verified on GPIO48. It uses the
same application, web UI, settings and receiver as the display profiles.
Verify the actual module and partition table before installing it. The
profile's OTA table is intended for initial provisioning of a new board;
never install that table or a filesystem image over an existing device's data.

The [initial DevKitC-1 uses GPIO48; revision v1.1 uses GPIO38](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
Check the actual board rather than assuming a generic pinout image identifies
its revision.

This profile uses NaBootloader's S3 service layout: `service` factory at
`0x10000` (2 MiB), `firmware` OTA0 at `0x210000` (5 MiB), and `otadata` at
`0x710000` (8 KiB). NVS remains at `0x9000` (24 KiB), PHY at `0xF000` (4 KiB)
and project SPIFFS at `0xC00000` (4 MiB). Build/install the service from
NaBootloader's `boards/esp32_s3` project. MAIN's `firmware.bin` contains only
the TPMS application, never the service or a combined Flash image.

Ordinary PlatformIO upload targets are rejected for `s3-antenna`, because
their default factory target would overwrite the service. Update the
application through NaBootloader's `/bootloader` page instead. Settings has
a NaBootloader button when the `service` partition is present. Its protected
`POST /api/bootloader` queues service selection and restart on the application
owner, after allowing the HTTP response to leave. The UI then waits for the
service's plain-text `GET /api/bootloader/status` identity before navigating.
On USB, `wifi web state` returns the same owned telemetry snapshot as the web
API; `wifi web bootloader` queues the same service transition. These application
console commands also work when the PC cannot route into the phone's hotspot.

With application rollback enabled, TPMS confirms a pending OTA boot only
after BLE reaches `scanning` and the project store is writable. Wi-Fi and
NTP availability do not gate confirmation, so offline vehicle use remains
valid. A reset before confirmation returns to the factory service. Host tests
cover startup health gating, one-time confirmation, deferred service selection
and selection failure without a restart.

The Home page contains an RSSI table and a free-text **Run** label. Save a
different label for each antenna/placement. Saving starts fresh RAM statistics
and records a new session; earlier log entries are preserved. Reboots also
start fresh statistics, and every line includes a boot identifier and receiver
MAC address to distinguish measurements from different boards. Labels and
garage settings persist through the existing verified settings slots.

The private configured sensor set supplies first-use defaults. The explicit
`configured.import` settings command adds missing configured instruments and
a vehicle, selects that vehicle, and preserves existing vehicles and bindings.
It uses the same revision check and transactional commit as other settings
commands. No existing garage is silently replaced at boot.

## Measurements and time

Every valid TomTom advertising report delivered by NaBTools is queued before
discovery-table admission. `tpms.rssi.0` is the current JSONL file, followed by
`.1`, `.2`, `.3` in decreasing recency. Files rotate at 256 KiB each (up to
1 MiB total). This journal has no six-hour deadline; general diagnostic files
retain their existing limits. The shared 1 MiB free-space reserve and common
filesystem lock still apply. No foreign files are removed.

Records contain sticker code, BLE address, RSSI in dBm, integer pressure and
temperature, scan timing, sampled Wi-Fi state/RSSI, run label, session and
monotonic milliseconds. `unixMs` is UTC Unix milliseconds and remains `null`
until the clock is valid. A `clock-anchor` connects monotonic time to wall time
after an actual SNTP notification in the current boot; retained RTC time alone
never marks NTP ready. SNTP starts or restarts when a station IP becomes
available. Each subsequent synchronization adds another clock anchor, and
`signal.syncCount` exposes the number of notifications.
The anchor connects monotonic time to wall time
after NTP, including for earlier records from that boot. Receiver/clock
anchors recur in the 30-second receiver records. The web clock displays UTC+5.

Writes run on the storage worker, batched once per second with `fflush` and
`fsync`. Abrupt power loss can discard the pending batch or leave the last
line incomplete; ignore an incomplete last JSONL line when analyzing a trip.
The bounded queue holds 128 records. `storage.signalDropped` and
`storage.signalError` are visible on Home and in `/api/state`; overflow or
storage failures must not be interpreted as RF losses. Download files through
the Files page before subsequent tests rotate them away.

RSSI statistics are per boot/run and include min, max, arithmetic mean, packet
count, last-reception age and largest observed gap. A burst groups reports
separated by at most two seconds. Neither packet count nor burst count proves
how many advertisements a sensor transmitted. Continuous scan requests also
remain subject to the ESP32 Wi-Fi/BLE coexistence scheduler. Keep scan timing,
Wi-Fi workload, board placement and antenna orientation constant between runs.

LED: blue while waiting for Wi-Fi, amber while waiting for time, green
when time is valid, red when the project filesystem is unavailable.
Status colors use 25% brightness. The LED briefly flashes white at 100% (100 ms)
on a parsed TomTom report from a sensor
in the persisted known-sensor registry, then returns to the status color.
Closely spaced reports extend the flash; unrelated advertisements do not flash.
No display or LVGL objects are initialized by the headless board adapter.

## Host verification

`tests/signal_test.cpp` compiles the real signal module with fake monotonic and
wall clocks and a journal sink. It covers RSSI extrema/mean, packet and burst
counts, maximum gap, unavailable time before synchronization, the first clock
anchor, packet-time correction for processing delay, and a new run's reset.
The test does not inject advertisements into deployed hardware.

After provisioning managed components, build this host test using a native C++
toolchain: `cmake -S tests -B <external-build-dir>`,
`cmake --build <external-build-dir>`, then
`ctest --test-dir <external-build-dir> --output-on-failure`.

## Hardware validation and remaining limits

The N16R8 profile was built and booted on an external-antenna S3. A temporary
blue blink was physically observed on GPIO48; the delivered normal application
uses that pin, with the brightness and packet flash described above. Application
updates through NaBootloader retained the saved settings and existing log files.
The full antenna comparison and packet-flash verification near actual sensors
still require a vehicle test.

Earlier forced Wi-Fi reconnection produced a newlib `lock_release_generic`
assertion on a system-time call. The cause remains unresolved; successful later
boots, time synchronization and HTTP checks do not prove that it is fixed.
Separate log analysis by receiver, boot and session so a reboot is not mistaken
for an uninterrupted radio reception gap.
