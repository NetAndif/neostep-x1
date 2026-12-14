# Neostep X1

Open Source VST3 / AU / Standalone MIDI-Step-Sequencer

<img width="1914" height="1098" alt="NeostepX1_Screenshot" src="https://github.com/user-attachments/assets/86c6fa34-0775-4ca8-860b-2adafb558c5e" />
<br/><br/>
Neostep X1 is a 4-track, 32-step MIDI sequencer plugin designed for fast, hands-on pattern creation and live modulation. Built with JUCE, it combines a multi-track step grid with dual per-track LFOs, macro controls, probability features and a synchronized transport and settings workflow.

---

## Key Features

### Multi-Track Step Sequencer & Transport
* **4-Track / 32-Step Architecture:** Sequence up to four independent tracks with per-track step state, pitch, velocity, and gate scaling.
* **Synchronized Transport & Metronome:** Unified transport state with a three-state metronome (`OFF`, `COUNT-IN`, `ON`) synchronized between the top bar and settings overlay.

### Dual Per-Track LFOs, Macro Controls & Probability Controls
* **Two LFOs per Track:** Selectable waveforms (`SIN`, `TRI`, `SAW`, `SQR`, `RND`), stepped tempo-synced rate divisions (`8B` down to `1/8`), depth control, and routable destinations (`PITCH`, `VEL`, `GATE`, `CC1`, `CC2`) with live waveform and phase feedback.
* **Macro Knobs:** Quick-access bipolar and unipolar controls for pitch offset (`st`), velocity offset, and gate scaling with visual arc feedback and double-click reset.
* **Probability Knobs:** Directly control the amount of random variations for Trigger, Velocity, Gate and Octave per Track.

### Preset Management, MIDI & Scalable UI
* **Presets & Settings Overlay:** Dedicated settings overlay for MIDI/CC configuration and clear visual state feedback.
* **Responsive Overlay UI:** High-DPI / scalable vector and overlay rendering tailored to different window sizes.
* **Global MIDI-Learn and Assignment:** Map frequently used functions to your controller.
* **4 extra Encoders:** Freely assignable with direct GUI access. Support absolute and relative Modes. 

---

## Building from Source

Neostep X1 uses **CMake** (3.22+) and automatically fetches **JUCE 8.0.4** via `FetchContent` during the initial configuration step.

### Prerequisites (All Platforms)
* **Git**
* **CMake** `3.22` or newer
* A C++20-compatible compiler (Apple Clang, GCC/Clang, or MSVC 2022)

---

### macOS (Apple Silicon & Intel)

#### 1. Install Build Tools
Install Xcode Command Line Tools and CMake (via [Homebrew](https://brew.sh/)):
```bash
xcode-select --install
brew install cmake
```

#### 2. Configure & Build (Universal Binary)
```bash
git clone https://github.com/NetAndif/neostep-x1.git
cd neostep-x1

cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release -j
```

#### 3. Install Plugins & Standalone App
The compiled artifacts are located in `build/NeotepX1_artefacts/Release/`:
```bash
cp -R "build/NeostepX1_artefacts/Release/VST3/NeostepX1.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "build/NeostepX1_artefacts/Release/AU/NeostepX1.component" ~/Library/Audio/Plug-Ins/Components/
cp -R "build/NeostepX1_artefacts/Release/Standalone/NeostepX1.app" /Applications/
```

#### 4. macOS Gatekeeper & Unsigned App Notice
Pre-built GitHub releases (or bundles copied from another Mac) are **ad-hoc signed** and not notarized with an Apple Developer ID certificate. When launching the Standalone app or scanning the VST3/AU plugins in your DAW for the first time, macOS Gatekeeper may show a warning (*"Neostep X1 cannot be opened because the developer cannot be verified"* or *"is damaged and can't be opened"*).

To allow macOS to run the unsigned binaries, remove the quarantine attribute in Terminal:
```bash
xattr -cr "/Applications/NeostepX1.app"
xattr -cr ~/Library/Audio/Plug-Ins/VST3/"NeostepX1.vst3"
xattr -cr ~/Library/Audio/Plug-Ins/Components/"NeostepX1.component"
```
Alternatively, open **System Settings → Privacy & Security**, scroll down to the **Security** section, and click **Open Anyway** / **Allow Anyway** next to the blocked Neostep X1 entry.

*(Note: After installing a new Audio Unit `.component` on macOS, you may need to log out and back in—or run `killall -9 AudioComponentRegistrar`—for Logic Pro / GarageBand to recognize the new AU plugin.)*

---

### Ubuntu / Debian Linux

#### 1. Install Dependencies
Install the required compiler toolchain and JUCE Linux development libraries (X11, ALSA, FreeType, WebKit/GTK, cURL):
```bash
sudo apt update
sudo apt install -y build-essential cmake git \
            pkg-config g++ ninja-build \
            libasound2-dev libjack-jackd2-dev \
            libx11-dev libxcomposite-dev libxcursor-dev \
            libxinerama-dev libxrandr-dev libxrender-dev \
            libgl1-mesa-dev libglu1-mesa-dev \
            libfreetype6-dev libfontconfig1-dev \
            libcurl4-openssl-dev libgtk-3-dev \
            libpipewire-0.3-dev liblilv-dev lv2-dev
```
*(Note: On older Ubuntu releases such as 22.04 LTS, replace `libwebkit2gtk-4.1-dev` with `libwebkit2gtk-4.0-dev`.)*

#### 2. Configure & Build
```bash
git clone https://github.com/NetAndif/neostep-x1.git
cd neostep-x1

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j$(nproc)
```

#### 3. Install VST3 & Standalone Binary
```bash
mkdir -p ~/.vst3 ~/.local/bin
cp -r "build/NeostepX1_artefacts/Release/VST3/NeostepX1.vst3" ~/.vst3/
cp "build/NeostepX1_artefacts/Release/Standalone/NeostepX1" ~/.local/bin/
```

---

### Windows (10 / 11)

#### 1. Install Build Tools
* Install **Visual Studio 2022** (Community Edition is sufficient) with the **"Desktop development with C++"** workload selected.
* Install **CMake** (or use the CMake version bundled with Visual Studio) and **Git for Windows**.

#### 2. Configure & Build (PowerShell or x64 Native Tools Command Prompt)
```powershell
git clone https://github.com/NetAndif/neostep-x1.git
cd neostep-x1

cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

#### 3. Install VST3 & Standalone Executable
Copy the build outputs from `build\NeostepX1_artefacts\Release\`:
* **VST3 Plugin:** Copy `NeostepX1.vst3` to `C:\Program Files\Common Files\VST3\`
* **Standalone App:** Copy `NeostepX1.exe` to any folder of your choice (e.g., `C:\Program Files\NeostepX1\`)

*(Note: If Windows Defender SmartScreen displays a warning on unsigned standalone builds, click **More info → Run anyway**.)*

## License

This project is licensed under the **GNU Affero General Public License v3.0 (AGPL-3.0-or-later)** – see the [LICENSE](LICENSE) file for details.

Built with [JUCE](https://juce.com) (licensed under AGPLv3).

