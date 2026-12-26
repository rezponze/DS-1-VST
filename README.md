# DS-1 VST

A distortion plugin that models the circuit of the classic orange DS-1 guitar pedal, built with [JUCE](https://juce.com). It builds as VST3, AU and a standalone app, and appears in your DAW as **Tangerine DS**.

[`demo.wav`](demo.wav) is a synthetic power chord rendered through the model: dry first, then with Dist at 2, 6 and 10.

## Controls

| Control | What it does |
| --- | --- |
| **Tone** | Blends a dark (234 Hz low-pass) and a bright (1063 Hz high-pass) branch. Noon gives the mid scoop, about 7 dB around 500 Hz. |
| **Level** | Output volume |
| **Dist** | Gain of the op-amp stage |
| **Footswitch** | Turns the effect on or off with a short, click-free fade. The LED shows the state. |

Drag a knob to turn it and double-click to reset it to 5. The window is resizable.

## Download (macOS)

Get the VST3, AU or standalone app from the [latest release](https://github.com/rezponze/DS-1-VST/releases/latest). They run on Apple Silicon and Intel, and target macOS 11 or later.

1. Unzip the download and move it into place:
   - **VST3:** `~/Library/Audio/Plug-Ins/VST3/`
   - **AU:** `~/Library/Audio/Plug-Ins/Components/`
   - **Standalone:** `/Applications/`
2. The builds aren't notarized by Apple, so macOS may block them. If you trust the download, clear the quarantine flag for the format you installed:

   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Tangerine DS.vst3"
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Tangerine DS.component"
   xattr -dr com.apple.quarantine /Applications/"Tangerine DS.app"
   ```
3. Rescan plugins in your DAW.

## Build (macOS)

You need Xcode and CMake 3.22 or later (`brew install cmake`).

```bash
git clone https://github.com/rezponze/DS-1-VST.git
cd DS-1-VST
git clone --depth 1 https://github.com/juce-framework/JUCE.git libs/JUCE
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
```

The last JUCE commit this was built with is `70ab2dbca5af5768dea1c1c2de71cff9f74e7c85`. Use CMake's default Makefile generator; the Xcode generator failed to configure when tried.

Only macOS has been built and tested.

## Install your build

```bash
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
cp -R "build/TangerineDS_artefacts/Release/VST3/Tangerine DS.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "build/TangerineDS_artefacts/Release/AU/Tangerine DS.component" ~/Library/Audio/Plug-Ins/Components/
```

Then rescan plugins in your DAW.

## How it works

The model is in [`Source/DS1Model.h`](Source/DS1Model.h). It's plain C++ with no JUCE dependency and runs at 8× oversampling:

1. Input high-pass at 33 Hz, then a transistor booster (+25 dB) with soft, asymmetric clipping
2. Op-amp gain stage, `H(s) = 1 + Zf/Zg`, with Zf = Dist pot ‖ 100 pF and Zg = 4.7 kΩ + 0.47 µF
3. Op-amp rail saturation
4. A 2.2 kΩ / 10 nF filter into anti-parallel 1N4148 diodes, solved as a differential equation (trapezoidal rule and Newton's method)
5. Tone blend, level and a DC blocker

The booster gain and input level are estimates and haven't been compared with a real pedal. To adjust them, change `kBoosterGain` and `kInputVoltsPerFS`.

## Skin

The plugin draws its own skin. To use a photo instead, save an 840×1500 image as `Resources/pedal.jpg` and run both `cmake` commands again. The knob, LED and footswitch positions are set in [`Source/PluginEditor.cpp`](Source/PluginEditor.cpp). Git ignores that file, so only add images you have the right to share.

To render the plugin window to PNG files without a DAW:

```bash
cmake -B build -DBUILD_SKIN_SNAPSHOT=ON
cmake --build build -j8
build/SkinSnapshot_artefacts/Release/SkinSnapshot .
```

## License

[GPL-3.0](LICENSE). JUCE is downloaded separately and has its own license.

BOSS and DS-1 are trademarks of their respective owner. This project is not affiliated with or endorsed by BOSS or Roland.
