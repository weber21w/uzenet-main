# UzeNet Nano size experiment

> Historical record from 2026-12-10. These reduced AT services later became the
> default in `tools/build_firmware.py` (`--nano` is now on by default). The
> measurements below describe the experiment build, not current firmware.

Nano is an opt-in ESP8266 profile. It retains the current WiFi/socket/base/user
and ping AT interfaces, UzeNet UART-v4 game/Radio services, provisioning and
diagnostics. All mbedTLS options, TLS record limits, verification settings and
certificate partition sizes match the existing single-slot 1 MiB build.

The omitted AT services are MQTT, mDNS, WPS, SmartConfig and RF factory-test
commands. WPS/SmartConfig wrappers refuse starts and safely accept stops without
linking the omitted SDK service implementations. The normal profile retains
its existing behavior. Nano has its own firmware fingerprint and requires a
matching explicit package flag. Neither normal build inputs nor published
firmware are replaced by this experiment.

## Result on 2026-12-10

| Single-slot 1 MiB profile | Application | Free in 832 KiB slot |
| --- | ---: | ---: |
| Existing full AT families | 849,168 bytes | 2,800 bytes |
| Nano | 739,920 bytes | 112,048 bytes |

Nano saves 109,248 bytes. It still does not fit conventional two-slot OTA on
1 MiB flash. With the existing 128 KiB certificate/customization area and other
partitions retained, the SDK parser allows at most 425,984 bytes (416 KiB) per
application slot. Nano exceeds that by 313,936 bytes. Even hypothetical 64 KiB
and 32 KiB customization areas only provide 448 KiB and 464 KiB slots, still
smaller than this application. Those credential relocations were not built.

An additional isolated build enabled the real AT OTA code and configured two
416 KiB app slots. The SDK linker rejected it: the flash-mapped code region
overflowed by 293,920 bytes. No ELF, installable image or package was produced
for that OTA attempt. Its sdkconfig and partition CSV are retained beside the
comparison report. The linker overflow and the earlier full-image capacity
overrun measure different regions and should not be interchanged.

The remaining application contains the WiFi/RTOS/TCP stack, modern TLS, the AT
transport and UzeNet services. Optional AT service removal alone does not meet
the 1 MiB OTA goal. The existing 2/4 MiB firmware already has two fitting slots.
An alternative for 1 MiB hardware is a UNTool-managed download followed by an
AVR-controlled ROM-loader application update; preserving settings/credentials
would need an explicit implementation, rather than using factory installation.

Measured hashes, configuration and capacity calculations are recorded in
`profiles/nano-20261210/`. These are software results; no physical flash, boot,
WiFi enrollment, TLS or multiplayer acceptance test has been performed.

## Reproduce the single-slot candidate

Use an isolated checkout at the existing ESP-AT/SDK locks and the recorded
sdkconfig. From `custom-firmware`:

```sh
python3 tools/build_firmware.py --checkout /path/to/isolated/esp-at \
  --single-slot-1m --nano --output /path/to/separate/nano-package
python3 tools/check_ota_capacity.py --checkout /path/to/isolated/esp-at \
  --report /path/to/separate/nano-package/package-report.json \
  --output /path/to/ota-capacity.json
```

Normal profiles do not enable Nano. Reusing a Nano configuration for a normal
build is rejected. The output above is an intermediate application package;
Uzebox deployment must still use a single padded UN_TOOL.UZE with all required
assets embedded through packrom dependency support.
