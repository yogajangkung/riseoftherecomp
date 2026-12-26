# Rise of the Recomp

An unofficial Android port of the Xbox 360 version of *Rise of the Tomb Raider*,
built on your own phone from your own disc. This project was heavily relied on Claude Code.

This is not an emulator. The game's PowerPC code is translated to C++, compiled
to native ARM64 code on your phone, and run with a runtime that stands in for the
console, including a Vulkan renderer.

> **Unofficial fan project.** Not affiliated with or endorsed by Crystal Dynamics,
> Nixxes, Square Enix or Microsoft. All trademarks belong to their owners.
>
> **No game included.** This repository and its APK contain no game files and no
> translated game code. You need a disc image made from a copy you own. Please do
> not ask for one here.

## Status

Version 0.1.0 is an early release. It has been played on one phone and has not
been tested from start to finish.

| Device | Chip / GPU | Result |
|---|---|---|
| Samsung Galaxy S25 Ultra | Snapdragon 8 Elite / Adreno 830 | About 30 FPS in short gameplay sessions, with dips when new effects first appear |
| Other Snapdragon phones | Adreno | Not tested |
| Mali, Xclipse and PowerVR phones | - | Not tested |

## What you need

- A 64-bit ARM Android phone with Vulkan. The app installs on Android 8.0 or
  later, but older versions and weaker phones are untested.
- An `.iso` image of your own Xbox 360 disc. Only the original disc version,
  without a title update, is supported.
- About 6.5 GB for the installed game and 1 GB free for the build, in addition
  to the disc image.
- Patience on the first run: the build took about 5 minutes on the S25 Ultra
  and will take longer on slower phones.

## Install and play

1. Download the APK from [Releases](https://github.com/yogajangkung/riseoftherecomp/releases)
   and install it.
2. Open the app and choose your disc image.
3. Press **BUILD THE GAME** and keep the phone cool and charged until it
   finishes. The build tools are included in the APK.
4. Press **Play**.

An update normally keeps the game code you built. The app asks for a new build
when an update needs one.

**Do not share the installed game folder or the library built on your phone.**
Both contain the game.

## Features

- On-screen controls with both analog sticks, arranged to fit the screen and
  avoid the camera cutout. Every control can be moved and resized.
- Gamepad, gyro and vibration support
- Resolution, FPS limit and sharpening settings
- Bundled Mesa Turnip drivers for supported Adreno GPUs
- A resolution that adapts to the GPU load to limit heat

## Known issues

- Stutter the first time an area or effect appears, while shaders are compiled
- The phone gets hot in long sessions
- A loading pause of around 13 seconds can occur when a level starts
- Audio may crackle near the waterfall in The Lost Tomb

## Reporting a problem

Open an issue with your phone model, Android version, app version, where it
happened in the game, and the app's log. Do not attach game files, the built
library or your disc image.

## Building the APK

You need JDK 17 or later, the Android SDK and NDK 27.3.13750724. The on-device
tools come from the `recomp-toolchain.apk` published by
[mw3-recomp](https://github.com/yassinsolim/mw3-recomp).

```bash
git clone https://github.com/yogajangkung/riseoftherecomp.git
cd riseoftherecomp
bash android/fetch_deps.sh
cd android
MW2_TOOLCHAIN_APK=/path/to/recomp-toolchain.apk \
MW2_NDK_VERSION=27.3.13750724 MW2_LTO=OFF \
  ./gradlew :app:assembleRottrTu0Debug
```

No game file is needed to build the APK. Some internal names still begin with
`mw2` or `mw3` because of the projects this one grew from.

## Credits

This port is based on the work of others:

- [mw3-recomp](https://github.com/yassinsolim/mw3-recomp) by Yassin Soliman and
  contributors: the direct base of this project, including its runtime, Vulkan
  renderer, Android app and on-device build
- [mw2-recompiled](https://github.com/PaulCombal/mw2-recompiled) by PaulCombal
  and contributors: the original runtime and recompilation pipeline
- [mw3recomp](https://github.com/the-drk/mw3recomp) by DrK: desktop bring-up
- mw2-android by OpenPort-Labs and
  [its fork](https://github.com/flavinxs0/mw2-android) by GuruMachanica,
  flavinxs0 and contributors: the Android layer
- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) by hedge-dev: the
  PowerPC recompiler
- [Xenia](https://github.com/xenia-project/xenia): reference for the console's
  behaviour, and the XMA audio decoder in its FFmpeg branch
- [Mesa Turnip](https://gitlab.freedesktop.org/mesa/mesa), with builds by
  [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers) and
  [The412Banner](https://github.com/The412Banner/Banners-Turnip), and
  [libadrenotools](https://github.com/bylaws/libadrenotools)
- [LLVM](https://github.com/llvm/llvm-project), SDL, FFmpeg, zlib and the other
  components listed in [THIRD_PARTY.md](THIRD_PARTY.md)

*Rise of the Tomb Raider* was developed by Crystal Dynamics, with the Xbox 360
version by Nixxes. If you enjoy it, please support the official releases.

## License

GPL-3.0-only. See [LICENSE](LICENSE) and [NOTICE](NOTICE). Third-party
components keep their own licences. The license does not cover the game.
