# Hondo

**English** · [Español](README.es.md)

**Make your bass audible on small speakers.** Hondo is a free, open-source bass enhancer for VST3 and AU. It follows the low note, creates harmonics 2 to 6 from it, and adds them to your sound. The ear fills in the missing low note, so the bass line still reads on phones and laptops.

### [⬇ Download for Windows and macOS](https://github.com/n5jkdtddgt-png/hondo/releases/latest)

[![808 demo, with and without Hondo](Docs/demo/poster.png)](https://github.com/n5jkdtddgt-png/hondo/raw/main/Docs/demo/hondo-808-demo.mp4)

*Click to download the demo video (27 s, 2.3 MB): the same beat without and with Hondo, first on full-range speakers, then on a simulated small speaker. The mix level does not change; the 808 alone gains about 14 dB above 150 Hz.*

![Hondo's window](Docs/img/interfaz.png)

- **Windows 10/11** (64-bit, VST3) and **macOS 12 or later** (Apple Silicon and Intel, VST3 and AU)
- Tuned harmonics only: nothing above the 6th, and no stray tones when two notes overlap
- 10 presets, A/B compare, live display of the note and its harmonics
- 64 samples of latency at 44.1/48 kHz, under 1 % of one CPU core

## Install

**Windows.** Run `Hondo-1.0.0-Windows-x64-Setup.exe`. The installer is not code-signed, so SmartScreen may warn you: choose More info > Run anyway.

**macOS.** Open `Hondo-1.0.0-macOS.pkg`. It installs for your user only and asks for no password. It is not signed by Apple, so macOS blocks it the first time: go to System Settings > Privacy & Security and choose Open Anyway.

**FL Studio.** Options > Manage plugins > Find installed plugins. Then load Hondo as an effect on a Mixer track.

<details>
<summary>Manual install from the zip files</summary>

- Windows: copy the `Hondo.vst3` folder to `C:\Program Files\Common Files\VST3`.
- macOS: copy `Hondo.vst3` to `~/Library/Audio/Plug-Ins/VST3` and `Hondo.component` to `~/Library/Audio/Plug-Ins/Components`, then clear the quarantine flag once:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Hondo.vst3 ~/Library/Audio/Plug-Ins/Components/Hondo.component
```

</details>

## Use

1. **Frequency** (32 to 256 Hz): set it at the bass note or slightly above. The detected note shows in violet.
2. **Intensity** (−24 to +24 dB): level of the harmonics. Start between −12 and −4.
3. **Original bass**: *In* keeps the low end and adds harmonics. *Out* removes what is below Frequency and leaves the harmonics, which frees headroom.
4. **Output**: match the volume before you compare with bypass.

| Source | Frequency | Intensity | Preset |
|---|---|---|---|
| Kick | 60 to 80 | −7 to −3 | Kick Body |
| 808 and sub | 60 to 80 | −6 to 0 | 808 On Phones |
| Electric bass | 90 to 110 | −10 to −6 | Electric Bass |
| Voice | 150 to 180 | −15 to −10 | Vocal Chest |
| Full mix | 50 to 70 | −18 to −12 | Mix Floor |

Harsh? Lower Intensity. Boxy instead of deep? Lower Frequency. *Peak guard* always lit? Lower Output.

Hondo helps most on clean, sine-like bass. A bass that already has strong harmonics changes much less.

**Controls.** Shift or Cmd/Ctrl for fine drags, double-click to reset, click a value to type it, right-click for your DAW's automation menu. The window scales from 75 to 200 %.

## Status

Version 1.0.0 passes its own test suite and pluginval at strictness 10 on Windows and macOS, and auval on macOS. It has been used in FL Studio 2026 on macOS. **FL Studio on Windows and other DAWs have not been tried yet**: if you do, please [open an issue](https://github.com/n5jkdtddgt-png/hondo/issues) and say how it went.

Measurements and design notes, in Spanish: [tests](Docs/PRUEBAS.md) and [DSP](Docs/DSP.md).

## Build

CMake 3.22 or later and a C++17 compiler. JUCE 9.0.7 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel && ctest --test-dir build --output-on-failure
```

On Windows, run `Installer\build-windows.bat` with Visual Studio 2022.

## License

Copyright (C) 2026 VD Audio. Free software under the GNU Affero General Public License v3 ([LICENSE](LICENSE)), with no warranty. If you distribute a modified version, offer its source under the same license, and give it another name and other plug-in codes. Third-party notices: [THIRD_PARTY.txt](THIRD_PARTY.txt).

Hondo's controls follow the working method described in the public manual of Waves Renaissance Bass. The algorithm, code, graphics and presets are original, and it is not claimed to sound the same. Waves and Renaissance Bass are trademarks of Waves Audio Ltd.; VST is a trademark of Steinberg Media Technologies GmbH. Hondo is not affiliated with either.
