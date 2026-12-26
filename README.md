<p align="center">
  <img src="docs/logo-imtap.png" width="560" alt="IM-TAP · 60 Mbit/s · native H.264 / H.265 · no OSD">
</p>

<p align="center">
  <b>The drone's native video from your DJI Goggles 3 and Goggles Integra, over USB.</b><br>
  H.264 or H.265 · 1440×1080 · up to 100 fps · no OSD · no re-encode
</p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/badge/Download-latest%20release-fed401?style=for-the-badge&labelColor=111111" alt="Download"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/DJI-Goggles%203%20%C2%B7%20Integra-111111" alt="DJI Goggles 3 and Goggles Integra">
  <img src="https://img.shields.io/badge/status-experimental-ff5d5d?labelColor=111111" alt="Experimental">
  <img src="https://img.shields.io/badge/price-free-fed401?labelColor=111111" alt="Free">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-fed401?labelColor=111111" alt="AGPL-3.0 license"></a>
  <a href="https://buymeacoffee.com/imfpv"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-%E2%98%95-fed401?logo=buymeacoffee&logoColor=white&labelColor=111111" alt="Buy me a coffee"></a>
  <a href="https://www.instagram.com/_ivanmole_/"><img src="https://img.shields.io/badge/by-IMFPV-fed401?logo=instagram&logoColor=white&labelColor=111111" alt="by IMFPV"></a>
</p>

> [!CAUTION]
> **IM-TAP modifies your goggles.** It is a root modification of DJI goggles.
> Use it at your own risk: it may void your warranty and could damage the device.
> Read the [disclaimer](#disclaimer) before you install it.

## What it is

Stock DJI Goggles 3 share a reduced live view, about 10 Mbit/s.
IM-TAP is an add-on for the goggles that gives you the **drone's own video stream** over the USB cable instead:

| Goggles | Native stream | Also needed |
|:---|:---|:---|
| **DJI Goggles 3** | 60+ Mbit/s | nothing else on the goggles |
| **DJI Goggles Integra** | up to 50 Mbit/s | a one-time SD bootstrap, then nothing else |


- **The drone's own stream**, untouched: 1440×1080, H.264 or H.265 depending on the O4 video mode (see below).
- **No OSD** in the picture: clean footage for recording and streaming.
- **No re-encode**: the original stream is passed through as it is, so you can record it bit-exact.
- **Auto-start**: on Goggles 3 a background service on your computer starts the tap again when needed.
  On Integra, IM-LINK starts it when you choose the Integra source and stops it when you close it.

The video is fisheye, as it comes from the camera.

### Codec and frame rate

IM-TAP does not choose the codec: it passes on what the air unit sends.
The **video mode set on the O4** decides it:

| O4 video mode | Codec | Armed | Disarmed |
|:---|:---|:---|:---|
| **4K 60 fps** | H.264 (High) | 60 fps | 30 fps |
| **1080p 100 fps** | H.265 (Main) | 100 fps | 30 fps |

IM-LINK recognizes the codec by itself.

## Works with IM-LINK

IM-TAP is made for [IM-LINK](https://github.com/IMFPV/IM-LINK), the app that shows the goggles' video
on your Mac or PC. IM-LINK reads the IM-TAP stream over the USB cable, records the original
file bit-exact and can straighten the fisheye with **Correct the lens**.

**IM-TAP is free and open.** To get the native video stream inside the app (Goggles 3 / N3 / Integra)
you need **[IM-LINK Pro](https://github.com/IMFPV/IM-LINK)**.
*IM-TAP è gratis e open. Per avere il flusso video nativo dentro l'app (Goggles 3 / N3 / Integra) serve IM-LINK Pro.*

IM-LINK also works **without** IM-TAP, with stock goggles: IM-TAP is optional.

## What you need

IM-TAP is a small mod that runs **on your DJI Goggles**. It makes the goggles send the drone's
full native video to your computer over USB. **On its own it shows nothing** — you watch and record
it in **IM-LINK Pro** on the computer.

Install once, in this order:

1. **On the computer:** [IM-LINK Pro](https://github.com/IMFPV/IM-LINK) — the app that shows and records the video.
2. **On the computer:** the **IM-TAP Installer** (from the [Releases](../../releases) page) — it installs IM-TAP onto the goggles over USB.
   - **macOS:** unzip `IM-TAP-Desktop-…zip` and run `Build-Mac.command`. Needs [Homebrew](https://brew.sh) (`python`, `libusb`, `android-platform-tools`).
   - **Windows:** run `Build-Windows.cmd`. Needs the WinUSB driver via [Zadig](https://zadig.akeo.ie) for Goggles 3; **Goggles N3** also needs **DJI Assistant 2**.
3. **On the goggles:** nothing to download — the installer puts IM-TAP there for you.

Full steps are below, and in the PDF/video guides on the [Releases](../../releases) page.

## Requirements

- **DJI Goggles 3** on a tested firmware (see [Tested with](#tested-with)), or **DJI Goggles Integra** (a one-time SD bootstrap enables it).
  No other goggles are supported.
- A data cable: **USB-C** for Goggles 3, **USB-A to USB-C** for Integra (USB-C to USB-C did not work in our tests).
- A **Mac with Apple Silicon**, macOS 14 or later.
  **Windows**: working, final tests in progress. The download will be on the Releases page soon.
- [Homebrew](https://brew.sh), then in Terminal:

  ```sh
  brew install python libusb
  brew install --cask android-platform-tools
  python3 -m pip install --user --break-system-packages pyusb
  ```

  The installer uses `adb` to talk to the goggles. The background service uses Python with PyUSB.
- [IM-LINK](https://github.com/IMFPV/IM-LINK) to watch and record the video. Integra needs a version with the **INTEGRA** source.

## Download and install

1. Download the **macOS** zip from the [Releases](../../releases) page and extract it.
2. Open **IM-TAP Installer.app**. The app is not notarized by Apple, so macOS blocks it the first time:
   go to **System Settings → Privacy & Security** and press **Open Anyway**.
3. Put the goggles **on the bench** and power them on. Then follow the steps for your model.

**Goggles 3**

1. On the goggles, open **Settings → About** and turn on **OTG Wired Connection to Computer**.
2. Connect the USB-C data cable.
3. Press **Detect goggles**, then **Continue**, then **Install** and confirm. Keep the cable connected until it finishes.
4. Open IM-LINK, choose **IM-TAP** as video source and power on the drone.

**Goggles Integra**

First time only — enable adb root (once):

1. In IM-TAP Installer, open the Integra page and press **Prepare Integra SD**, choose a microSD and write it.
2. Power off the goggles, insert the microSD, power on.
3. Wait ~30 seconds, then power off.
4. Remove the microSD and power on again. The goggles now have **adb root** (`2ca3:0021`) and keep it until a factory reset.

Then install IM-TAP (once):

5. Connect the goggles with a **USB-A to USB-C** cable (USB-C to USB-C does not work). No OTG setting is needed.
6. Press **Detect goggles**, then **Continue**, then **Install** and confirm. Keep the cable connected until it finishes.
7. Open IM-LINK, choose **INTEGRA** as video source, then power on the drone last.

Daily use: goggles → IM-LINK → INTEGRA · IM-TAP → power on the O4. Closing IM-LINK returns the goggles to stock.

The installer runs on your computer only and does not connect to any online service.
It changes nothing on the goggles while it is only checking their status.

## Pause or remove it

- **Switch to STOCK** (Goggles 3) pauses IM-TAP and keeps its files. **Enable IM-TAP** brings it back.
- **Uninstall IM-TAP** removes the IM-TAP files from the goggles. On Goggles 3 it also removes the auto-start
  from your computer and restores SELinux. Restart the goggles when the app asks for it, then check the DJI video.

## Tested with

- **DJI Goggles 3**, firmware **01.00.16.00**, with O4 air units.
- **DJI Goggles Integra** (IM-TAP), with an O4 air unit.

DJI firmware updates can change the goggles and stop IM-TAP from working.
**Before updating the goggles, check this page** for a new tested version.

## Disclaimer

**Read this before installing.**

- **At your own risk.** IM-TAP is a root modification of DJI goggles. Installing, using or removing it
  is entirely at your own risk. It may void your DJI warranty, and it could damage the goggles or make them
  stop working.
- **No warranty.** IM-TAP is provided "as is", without warranty of any kind, express or implied.
  IMFPV accepts no responsibility for any damage, data loss, crash, injury or other loss caused directly
  or indirectly by installing or using it.
- **Experimental.** It is tested only on the firmware listed above. Other firmware versions, DJI updates
  or other hardware may not work, or may behave in unexpected ways.
- **No guaranteed way back.** Uninstall removes IM-TAP's own files and settings and the app checks the result,
  but it is not a DJI firmware restore. Install IM-TAP only if you accept this.
- **On the bench only.** Install, update or remove IM-TAP with the goggles on the bench,
  never with a drone in the air.
- **Always fly with the goggles.** The tapped video has no OSD and goes to a computer:
  it is for watching, recording and streaming, not for flying.
- **Your responsibility.** Fly safely and follow the rules where you fly. Respect other people's privacy
  when you record or stream.
- **Not affiliated with DJI.** IM-TAP is an independent project, not made, endorsed, supported or
  affiliated with DJI. DJI and DJI Goggles are trademarks of SZ DJI Technology Co., Ltd.
  Do not contact DJI support about IM-TAP.

By downloading or installing IM-TAP you accept these terms.

## Source code

The source of everything IM-TAP runs on the goggles is in [`src/`](src):

| File | What it does |
|---|---|
| [`mod_drone_tap.c`](src/mod_drone_tap.c) | The tap, loaded into the goggles' media server: copies each frame of the drone's video to a local socket |
| [`drone_stream.c`](src/drone_stream.c) | The streamer: sends those frames to the computer over TCP port 5901 |
| [`grey_idr.h`](src/grey_idr.h) | Builds a grey start picture, so a player can join the stream at any moment |
| [`drone_tap.sh`](src/drone_tap.sh) | Starts and stops the goggles' media server with the tap |
| [`dump_ffs.c`](src/dump_ffs.c) | Integra only: sends the drone's video stream to the computer over USB |

On Goggles 3 the tap is loaded at run time into the goggles' media server. Its files are stored in `/vendor/odji/imtap`; DJI's own firmware files are not changed.

### Build from source

Built with the Android NDK (r27c, API 28, aarch64):

```sh
cd src

# tap
aarch64-linux-android28-clang -O2 -fPIC -fvisibility=hidden -shared -o mod_drone_tap.so mod_drone_tap.c

# streamer (grey_idr.h next to it)
aarch64-linux-android28-clang -O2 -I. -o drone_stream drone_stream.c
```

The streamer listens on `127.0.0.1:5901` on the goggles only. The computer reaches it through `adb forward`.

## License and credits

Copyright (C) 2026 IMFPV - Ivan Molè.
IM-TAP is free software under the [GNU Affero General Public License v3.0](LICENSE) or later.
It comes with **no warranty**: see sections 15 and 16 of the license.

IM-TAP is built on open research by the DJI Goggles 3 community:

- [OpenG3](https://github.com/LeZed97/OpenG3) (AGPL-3.0): the drone video tap point and the grey start picture.
  IM-TAP's tap is a port of OpenG3's tap.
- [OpenDJI](https://github.com/LAP87/OpenDJI) (MIT): DUML and ADB root on the Goggles 3.
- [Tinkerglass](https://github.com/tinkerglass-org/tinkerglass) (AGPL-3.0): DUML over WebUSB and the SELinux permissive setup.
- [OpenG2](https://github.com/unRealityWorks/OpenG2) (MIT): the `/data/enable_uvc` → `uvc,adb` → adb root route on the Goggles 2 / Integra.

Thanks to all of them for sharing their work.

## Support

IM-TAP is free. I build it in my spare time, between flights and test benches.
If it helps your flying, you can [buy me a coffee ☕](https://buymeacoffee.com/imfpv).

Questions and problems: open an [issue](../../issues). Please include the goggles firmware version.

---

IM-TAP by IMFPV · [@_ivanmole_](https://www.instagram.com/_ivanmole_/)
