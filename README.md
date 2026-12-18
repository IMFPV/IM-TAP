<p align="center">
  <img src="docs/logo-imtap.png" width="560" alt="IM-TAP · 60 Mbit/s · native H.264 / H.265 · no OSD">
</p>

<p align="center">
  <b>The drone's native video from your DJI Goggles 3, over USB-C.</b><br>
  H.264 or H.265 · 1440×1080 · up to 100 fps · no OSD · no re-encode
</p>

<p align="center">
  <a href="../../releases/latest"><img src="https://img.shields.io/badge/Download-latest%20release-fed401?style=for-the-badge&labelColor=111111" alt="Download"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/DJI%20Goggles%203-only-111111" alt="DJI Goggles 3 only">
  <img src="https://img.shields.io/badge/status-experimental-ff5d5d?labelColor=111111" alt="Experimental">
  <img src="https://img.shields.io/badge/price-free-fed401?labelColor=111111" alt="Free">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-fed401?labelColor=111111" alt="AGPL-3.0 license"></a>
  <a href="https://buymeacoffee.com/imfpv"><img src="https://img.shields.io/badge/Buy%20me%20a%20coffee-%E2%98%95-fed401?logo=buymeacoffee&logoColor=white&labelColor=111111" alt="Buy me a coffee"></a>
  <a href="https://www.instagram.com/_ivanmole_/"><img src="https://img.shields.io/badge/by-IMFPV-fed401?logo=instagram&logoColor=white&labelColor=111111" alt="by IMFPV"></a>
</p>

> [!CAUTION]
> **IM-TAP modifies your goggles.** It is a root modification of the DJI Goggles 3.
> Use it at your own risk: it may void your warranty and could damage the device.
> Read the [disclaimer](#disclaimer) before you install it.

## What it is

Stock DJI Goggles 3 share a reduced live view, about 10 Mbit/s.
IM-TAP is an add-on for the goggles that gives you the **drone's own video stream** over the USB-C cable instead:

- **The drone's own stream**, untouched: 1440×1080, H.264 or H.265 depending on the O4 video mode (see below).
- **No OSD** in the picture: clean footage for recording and streaming.
- **No re-encode**: the original stream is passed through as it is, so you can record it bit-exact.
- **Auto-start** (optional): a background service on your computer starts the tap again when needed.

The video is fisheye, as it comes from the camera.

### Codec and frame rate

IM-TAP does not choose the codec: it passes on what the air unit sends.
The **video mode set on the O4** decides it:

| O4 video mode | Stream from IM-TAP |
|---|---|
| **4K 60 fps** | H.264 (High), 60 fps armed |
| **1080p 100 fps** | H.265 (Main), 100 fps armed, about 66 Mbit/s |

With the drone disarmed the stream drops to about 30 fps. IM-LINK recognizes the codec by itself.

## Works with IM-LINK

IM-TAP is made for [IM-LINK](https://github.com/IMFPV/IM-LINK), the free app that shows the goggles' video
on your Mac or PC. With IM-TAP, IM-LINK reads the native stream over the USB-C cable, records the original
file bit-exact and can straighten the fisheye with **Correct the lens**.

IM-LINK also works **without** IM-TAP, with stock goggles: IM-TAP is optional.

## Requirements

- **DJI Goggles 3** on a tested firmware (see [Tested with](#tested-with)). Other goggles are not supported.
- A **USB-C data cable** between the goggles and the computer.
- **macOS.** On Windows the installer opens and shows the status, but **Install is disabled** in this version.
- **Python 3** (3.12 or 3.13 recommended) and **Android Platform Tools** (`adb`) installed on the computer.
- For auto-start: **PyUSB** with a working **libusb**, in the Python used by the background service.
- Internet on the first start only, to download the installer's own dependencies.

## Download and install

1. Download the IM-TAP Installer zip from the [Releases](../../releases) page.
2. **Extract the whole folder** first. Do not run the files from inside the zip.
3. Open `Start-Mac.command`. If macOS blocks it, open Terminal in the extracted folder and run
   `bash Start-Mac.command`.
4. The first start sets up a local Python environment. Then the installer shows a live status
   of the goggles and of the tap.
5. With the goggles **on the bench**, powered on and plugged in, press **Install** and confirm.

The installer runs on your computer only and does not connect to any online service.
It changes nothing on the goggles while it is only checking their status: only Install does.

**Uninstall** removes the auto-start from your computer. It does **not** remove IM-TAP from the goggles
and does **not** return them to stock firmware.

## Tested with

DJI Goggles 3, firmware **01.00.16.00**, with O4 air units.

DJI firmware updates can change the goggles and stop IM-TAP from working.
**Before updating the goggles, check this page** for a new tested version.

## Disclaimer

**Read this before installing.**

- **At your own risk.** IM-TAP is a root modification of the DJI Goggles 3. Installing, using or removing it
  is entirely at your own risk. It may void your DJI warranty, and it could damage the goggles or make them
  stop working.
- **No warranty.** IM-TAP is provided "as is", without warranty of any kind, express or implied.
  IMFPV accepts no responsibility for any damage, data loss, crash, injury or other loss caused directly
  or indirectly by installing or using it.
- **Experimental.** It is tested only on the firmware listed above. Other firmware versions, DJI updates
  or other hardware may not work, or may behave in unexpected ways.
- **No guaranteed way back.** Uninstall does not restore the goggles to stock, and restoring the stock
  firmware has not been verified. Install IM-TAP only if you accept this.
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

The tap is loaded at run time into the goggles' media server. Its files are stored in `/vendor/odji/imtap`; DJI's own firmware files are not changed.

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

Thanks to all of them for sharing their work.

## Support

IM-TAP is free. I build it in my spare time, between flights and test benches.
If it helps your flying, you can [buy me a coffee ☕](https://buymeacoffee.com/imfpv).

Questions and problems: open an [issue](../../issues). Please include the goggles firmware version.

---

IM-TAP by IMFPV · [@_ivanmole_](https://www.instagram.com/_ivanmole_/)
