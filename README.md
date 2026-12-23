# ESP32 Discord Chat

A standalone PlatformIO project for an ESP32 DevKit (classic ESP32/WROOM-32). It serves a small mobile-friendly chat page and uses Discord's v10 REST API to read and send messages in one configured channel. Wi-Fi credentials, the bot token, and channel ID are stored in ESP32 NVS, not in source files.

## What you need

- An ESP32 DevKit board with at least 4 MB flash
- USB data cable
- PlatformIO (VS Code extension or PlatformIO Core) for local builds
- A Discord application and bot invited to the server, with **View Channel**, **Read Message History**, and **Send Messages** permissions

Use a bot token from the Discord Developer Portal. Keep it private: anyone with the token can act as the bot. This firmware does not support Discord user tokens.

## Flash the prebuilt firmware

The GitHub Actions workflow builds on every push and pull request. Pushes to the repository's default branch also update the rolling **Latest firmware** GitHub Release.

### Browser flasher

1. Enable GitHub Pages for this repository using the `docs/` folder on the default branch (Settings → Pages → Deploy from a branch).
2. Open the published Pages URL in a recent Chrome or Microsoft Edge browser.
3. Connect the ESP32 to your computer over USB, click **Install**, choose the serial port, and confirm the flash. This writes the merged image at offset `0x0` and erases existing flash contents.
4. If browser installation is unavailable, download `firmware.bin` from the workflow run's **Artifacts** or the [latest release](https://github.com/kecktai54-beep/Discord-Chat-View/releases/latest), then flash the merged image at address `0x0` using Espressif's `esptool`:

   ```sh
   python -m esptool --chip esp32 --port PORT --baud 460800 write-flash 0x0 firmware.bin
   ```

   Replace `PORT` with the device's serial port (for example, `/dev/ttyUSB0` or `COM5`). Both the workflow artifact and release contain the full merged image.

The prebuilt image targets the generic ESP32 DevKit (`esp32dev`) and 4 MB flash. Other ESP32 variants need a matching PlatformIO board configuration and Web Tools `chipFamily`.

## First-time setup

1. Power on the ESP32. If it has no saved configuration (or cannot join the saved Wi-Fi), it starts an open setup hotspot named **ESP32-Discord-Setup**.
2. Join that network from your phone or computer. Accept any captive-portal prompt, or browse to [http://192.168.4.1/](http://192.168.4.1/).
3. Enter your Wi-Fi network name and password, the Discord **bot token**, and the numeric ID of the target channel, then select **Save and restart**.
4. Wait for the ESP32 to restart and join Wi-Fi. Find its IP address in the serial monitor at 115200 baud, then open `http://<ESP32-IP>/` on a device on the same network.
5. The chat page refreshes messages every eight seconds. Enter a message and press **Send** to post it to the configured channel.

To get a channel ID, enable Developer Mode in Discord, then use the channel's context menu → **Copy Channel ID**. Ensure the bot is in the server and has the channel permissions listed above.

**Setup security:** the configuration hotspot is open, and the setup form uses local HTTP. Only enter your credentials while connected directly to your ESP32 in a trusted location. The saved token stays in NVS and is sent only to `discord.com` over TLS with certificate-bundle verification.

## Build and upload from source

```sh
pio run
pio run --target upload
pio device monitor
```

The project uses the `esp32dev` PlatformIO environment, Arduino framework, ESPAsyncWebServer, and ArduinoJson. `partitions.csv` reserves a large application slot for the firmware and requires a 4 MB flash device.

## GitHub Actions and Web Flasher

The workflow compiles and uploads a merged image as an Actions artifact on every push and pull request. On each push to the default branch, it also updates the `firmware-latest` rolling GitHub Release with `firmware.bin`; the Web Tools manifest downloads this release asset. GitHub Pages must be enabled once in repository settings for the `/docs` flasher page to be served.

## Troubleshooting

- **Setup hotspot is missing:** wait for boot; check the serial monitor at 115200 baud. If saved Wi-Fi credentials no longer work, the setup hotspot starts after the connection timeout.
- **Chat page cannot load/send:** verify the bot token, numeric channel ID, bot membership, and channel permissions. The UI shows a generic error rather than exposing the Discord response or token.
- **Release link is missing:** the rolling release is created after a successful push to the default branch; inspect that push's Actions run.
- **Browser flasher cannot connect:** use a data-capable USB cable and Chrome/Edge on a desktop operating system that supports Web Serial.
