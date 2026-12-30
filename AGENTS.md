# HB-RF-ETH: agent guide

ESP32 firmware (C++, ESP-IDF 6.1.1 through PlatformIO) with an embedded web UI (Vue 2, Rsbuild 2). It connects a Homematic radio module to a CCU over the network. This is a fork of [alexreinert/HB-RF-ETH](https://github.com/alexreinert/HB-RF-ETH).

Features, REST API, MQTT topics, LED codes and factory reset are in [README.md](README.md) (German). Update it in the same PR when you change one of them.

Hardware test status, decisions and known issues are on the maintainer's knowledge page, `/workspace/_kb/HB-RF-ETH.md` (not in this repo). Update it when something was tested on a real board.

## Rules

- **Every merge to `master` publishes a release**, also for a docs-only change. Boards that use this repo as update source are then offered it, and install it themselves if automatic updates are on. See [Releases](#releases).
- Branch from an up-to-date `origin/master` and open the PR against `KrX3D/HB-RF-ETH`, never against upstream unless asked.
- `master` only takes PRs with a green `build` check, see [GitHub settings](#github-settings).
- This repo is public. Do not commit local IP addresses, serial numbers or passwords.
- A green build does not prove that the firmware boots: 1.4.0 built fine and crashed on every start. Say in the PR what ran on a real board, what ran in an emulator and what was only built.
- Do not commit build output (`.pio/`, `webui/dist/`, `webui/node_modules/`).

## Build and test

You need PlatformIO and Node 22.12 or newer (CI uses 24). In HomeClaude `pio` is not on the `PATH`:

```sh
export PATH=$HOME/.platformio/penv/bin:$PATH
```

Then, from the repo root:

```sh
(cd webui && NODE_ENV= npm ci --include=dev --ignore-scripts)   # NODE_ENV=production would skip the build tools
pio run -e hb-rf-eth                           # builds the web UI, then the firmware
test/host/run.sh                               # after pio run: uses the cJSON that pio run downloads
```

- Output: `.pio/build/hb-rf-eth/firmware_<version>.bin`. It must fit into a 1,900,544 byte OTA slot (`partitions.csv`).
- `build_webui.py` builds the web UI, checks that `webui/dist` holds exactly the expected files and compresses them. It stops the firmware build if `npm` or a file is missing.
- `(cd webui && npm run check)` opens the built pages in headless Chrome and fails on a blank page. A green bundle proves nothing: a missing `process.env.BUILD` in `rsbuild.config.mjs` builds fine and shows an empty page. Set `CHROME` if the browser is not found.
- **A local build carries the version from `version.txt`, not the next release version.** Flashed on a board, it can look older than the installed release, and the board then offers that release as an update. The PR build from CI has the right version.
- The host tests cover the helpers in `include/`, the CCU connection and the radio frames. MQTT, the HTTP handlers and the web UI logic have no tests.

To try a PR on a board, use the `firmware_*.bin` link that CI posts as a PR comment and upload it in the web UI under *Firmware*. Serial log: 115200 baud.

To run the firmware without a board, use the ESP32 emulator: [test/emulator/README.md](test/emulator/README.md).

## Releases

`.github/workflows/build.yml` runs on every push and PR. The build job runs third-party code and has read access only; the separate `comment` and `release` jobs write. Keep actions pinned to a commit. On `master` it also publishes the GitHub release with `firmware_*.bin`, which is the file the online update installs.

- The version comes from `.github/scripts/next-version.sh`: `version.txt` if it is higher than the newest `v*` tag, otherwise the newest tag with patch + 1. Run the script to see the next version (`git fetch --tags` first).
- Patch release: leave `version.txt` alone. It is normal that it is behind the newest tag.
- Minor or major release: set `version.txt` in the PR, **without a trailing newline** (`printf '%s' 1.5.0 > version.txt`). The newline would end up in the firmware file name.
- A `v*` tag pushed by hand also publishes, but only if it matches `version.txt`.
- To withdraw a bad release, delete the release and leave the tag. Boards read `releases/latest`, so they are no longer offered it. Boards that already installed it stay on it.

## GitHub settings

These are set in the repo settings, not in a file:

- **Ruleset "Protect master":** changes need a PR and a green `build` check, no approval. No force push, no deletion. It applies to the owner too. If you rename the `build` job, change the ruleset as well, or no PR can be merged.
- **Ruleset "Protect release tags":** existing `v*` tags cannot be moved or deleted. New ones can be created, which the `release` job needs.
- **Dependabot** alerts and security PRs are on, and so is private vulnerability reporting ([SECURITY.md](SECURITY.md)).

**Dependabot PRs for the web UI:** do not merge `vue` 3 or `vue-i18n` 9 and later on their own. Bootstrap-Vue 2, Vuelidate 0.7, vue-router 3, Vuex 3 and the Rsbuild plugin all need Vue 2, so everything has to move together. Both single updates fail the build (#23, #24).

## Where things are

| Path | Content |
| --- | --- |
| `src/main.cpp` | Start order; creates all service objects |
| `src/rawuartudplistener.cpp` | CCU connection (raw-uart over UDP), detects "CCU restart required" |
| `src/radiomoduleconnector.cpp`, `src/radiomoduledetector.cpp` | Radio module UART and detection |
| `src/webui.cpp` | HTTP server, all API routes, login, manual upload |
| `src/devicestatus.cpp` | Status JSON, shared by `/api/v1/status` and MQTT |
| `src/mqttpublisher.cpp` | MQTT, Home Assistant discovery, commands |
| `src/updatecheck.cpp`, `include/updatehelpers.h` | Online update from GitHub releases |
| `src/systemcontrol.cpp` | Restart, reset reason, confirming new firmware or rolling back |
| `src/networkwatchdog.cpp` | Optional restart when the network is gone |
| `src/settings.cpp` | Settings in NVS and their defaults |
| `webui/src/*.vue` | Pages, each with its own `de` and `en` texts |
| `sdkconfig.defaults` | ESP-IDF settings that differ from the defaults (stack sizes, watchdogs, rollback). `sdkconfig.hb-rf-eth` is generated from it and not committed |
| `src/idf_component.yml`, `dependencies.lock` | Pinned components that are not part of ESP-IDF (MQTT, mDNS, cJSON, LAN8720 driver) |

## When you change something

- **New setting:** load, save and default in `src/settings.cpp`, both `/settings.json` handlers in `src/webui.cpp`, and the form in `webui/src/settings.vue`. NVS keys have at most 15 characters.
- **Web UI text:** add it to both `de` and `en` in the same `.vue` file.
- **Request bodies:** parse JSON with `parse_request_json`, never `cJSON_Parse` directly. cJSON is recursive, and a body of nested brackets overflows the stack of the HTTP server.
- **lwIP callbacks** (`udp_recv`): never wait in them, e.g. use `xQueueSend` with 0 ticks. The tasks need the same thread to send, so waiting blocks the whole network. Log errors that anybody in the network can cause through `LogLimiter`.
- **New API route:** call `validate_auth` first. Only `/api/v1/status`, `/sysinfo.json` and `/login.json` work without a login.
- **New MQTT command:** keep ignoring retained messages. A retained `restart` would restart the board forever.
- **New service object in `app_main`:** it lives on the main task stack, for the whole runtime. That stack overflowed in 1.4.0 and is now 8192 bytes (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`).
- **ESP-IDF setting:** change `sdkconfig.defaults` and delete the generated `sdkconfig.hb-rf-eth`, otherwise the change is ignored.
- **ESP-IDF update:** online updates never replace the bootloader. Test the update from the last release, including the rollback, with the bootloader of the old release. The Ethernet clock pin (GPIO 17) is set in `src/ethernet.cpp`; without it the board has no network.
- **Large buffers:** heap is short while TLS and MQTT are active. A fixed 64 KB buffer failed on the board; `readAllGrowing` in `include/updatehelpers.h` starts small and grows.
- **Embedded files:** the web UI files have fixed names (`index.html`, `main.js`, `main.css`, `favicon.ico`), listed in `build_webui.py`, `platformio.ini`, `src/CMakeLists.txt` and `src/webui.cpp`. A new file must be added to all four. Certificates in `certs/github_ca.pem` are listed in `platformio.ini` and `src/CMakeLists.txt`.
- **Web UI libraries:** Bootstrap, Bootstrap-Vue and vue-i18n are pinned on purpose; Bootstrap 4.6.2 changes font sizes. The supported browsers are listed in `webui/rsbuild.config.mjs`.
- **GitHub changes its certificate authority:** online updates fail until the new root is in `certs/github_ca.pem`.
