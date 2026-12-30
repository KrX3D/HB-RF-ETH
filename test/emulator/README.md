# Run the firmware in the ESP32 emulator

Use this to check that a change boots, before anybody flashes a board. It runs Espressif's QEMU. The setup is manual; CI does not use it.

**Covered:** boot, web UI, API, MQTT, CCU connection, NTP, upload, online update, rollback after a crash.

**Not covered:** network chip and its clock, radio module, board detection, LEDs, reset button, RTC, GPS, DCF. Only a real board shows these.

Last used for the update to ESP-IDF 6.1.1 (1.5.0), with QEMU `esp-develop-9.2.2-20261109` in a `debian:12` container. It needs the packages `libsdl2-2.0-0 libslirp0 libglib2.0-0 libpixman-1-0 libgcrypt20`.

## 1. Patch a scratch copy

The emulator has another network card and no radio module, ADC input or button. Work in a copy and never commit these changes.

- Append to `sdkconfig.defaults`, and delete `sdkconfig.hb-rf-eth` if it exists:

  ```
  CONFIG_ETH_USE_OPENETH=y
  CONFIG_ETH_OPENETH_DMA_RX_BUFFER_NUM=4
  CONFIG_ETH_OPENETH_DMA_TX_BUFFER_NUM=1
  ```

- `src/ethernet.cpp`: create the MAC with `esp_eth_mac_new_openeth(&_mac_config)` and the PHY with `esp_eth_phy_new_generic`. Set the PHY address to 1, the reset GPIO to -1 and `autonego_timeout_ms` to 100.
- `src/sysinfo.cpp`: replace the `get_voltage(...)` call in `detectBoard()` with `550`.
- `src/main.cpp`: remove the `handleStartupFactoryReset` call.

## 2. Build the flash image

Run `pio run -e hb-rf-eth`, then write the files into a 4 MB image filled with `0xFF`:

| Offset | File |
| --- | --- |
| `0x1000` | bootloader |
| `0x8000` | partition table |
| `0xd000` | `ota_data_initial.bin` |
| `0x10000` | firmware |

To test an update, use the bootloader of the release you update from: online updates never replace it.

## 3. Start it

```sh
qemu-system-xtensa -nographic -machine esp32 \
  -drive file=run.bin,if=mtd,format=raw \
  -global driver=timer.esp32.timg,property=wdt_disable,value=true \
  -nic user,model=open_eth,mac=00:00:00:00:00:03,hostfwd=tcp:127.0.0.1:8080-:80,hostfwd=udp:127.0.0.1:3008-:3008
```

The start takes about 20 seconds, because no radio module is found. The web UI is then at `http://127.0.0.1:8080`.

## Known problems

- **Port forwarding stops after an update from ESP-IDF 4:** the emulated card gets another IP address. The fixed `mac=` option prevents it.
- **The network hangs after UDP bursts during an update check:** this happens with 1.4.14 and 1.5.0. It is probably the driver of the emulated card, which the board does not use.
- **HTTP 403 from GitHub:** update checks without a login share 60 API calls per hour and IP address.
- **Debugging:** use `xtensa-esp32-elf-gdb`. The `xtensa-esp-elf-gdb` variants fail with a register packet error.
