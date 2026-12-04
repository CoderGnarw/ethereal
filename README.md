<p align="center">
  <img src="branding/ethereal_logo_dark.png" alt="Ethereal" width="420">
</p>

<p align="center"><b>Record your voice. Make it sound expensive.</b><br>
A focused, DAW-style voice recording studio for Windows: podcasts, vocals, streaming and voice-over.</p>

<p align="center"><img src="docs/screenshot.png" alt="Ethereal screenshot" width="900"></p>

---

## Features

**Recording**
- Multitrack recording (up to 16 tracks). Import a beat or music bed and record over it.
- Live monitoring through the track's effects. Toggle it on/off with the headphone button or `I`.
- Metronome with a 1–2 bar count-in, plus tempo and time signature (drag or double-click the BPM display).
- Automatic latency compensation, and mono or stereo input capture.
- ASIO, WASAPI and DirectSound drivers. ASIO needs the Steinberg SDK at build time (see below).

**Editing**
- Move clips, including between tracks. Drag a clip's edges to trim it, `S` or Alt+click splits it, and you can duplicate or delete clips.
- Drag fade-in/out handles to fade clips. Overlapping clips crossfade automatically.
- Clip gain, normalize, reverse and rename.
- Volume and pan automation lanes per track.
- Full undo/redo for all edits.

**Clean-up**
- **Clean Voice**: one-click AI noise removal using the RNNoise neural network.
- **Spectral noise reduction**: learn a noise profile from a clip of pure room noise, then subtract it. Reduction, sensitivity and smoothing are adjustable.

**12 built-in effects**, each with its own editor, visual display and factory/user presets:

| Dynamics | Tone | Space | Pitch & Character |
|---|---|---|---|
| Noise Gate | Parametric EQ | Reverb | Pitch Shifter |
| Compressor | De-Esser | Delay | Auto-Tune style correction |
| Limiter | Telephone / Radio | Chorus | Saturation / Distortion |

**One-click chain presets:** Podcast Voice, Radio Host, Stream Ready, Audiobook Narrator, Warm Vocal, Pop Vocal (Tuned), Hard Tune, Ethereal Dream, Cathedral, Telephone Call, Megaphone and Monster. You can also save your own.

**Plug-ins**
- Host third-party **VST3** effects inside Ethereal (Settings → Manage VST3 Plug-ins).
- All 12 Ethereal effects also ship as **VST3 plug-ins** for other DAWs (installed optionally to `C:\Program Files\Common Files\VST3\Ethereal`).

**Mixing & export**
- Real-time spectrum analyzer, LUFS meter (momentary / short-term / integrated) and peak meters.
- Master bus effect chain and master volume.
- Export to WAV (16/24/32-bit float), FLAC, MP3 (128–320 kbps) or OGG Vorbis.
- Loudness normalization targets: Podcast **-16 LUFS**, Streaming **-14 LUFS**, Broadcast **-23 LUFS**, or peak. A peak-safe limiter keeps the result clean.

**Projects**
- `.ethereal` project files: a single file containing the arrangement plus lossless FLAC audio.
- Autosave every minute and crash recovery on the next start.

## Keyboard shortcuts

| Key | Action | Key | Action |
|---|---|---|---|
| `Space` | Play / pause | `S` | Split at playhead |
| `R` | Record / stop recording | `Del` | Delete clip |
| `Esc` | Stop | `Ctrl+D` | Duplicate clip |
| `Home` | Go to start | `Ctrl+K` | AI voice clean-up |
| `L` | Loop | `Ctrl+Z` / `Ctrl+Y` | Undo / redo |
| `M` | Metronome | `Ctrl+T` | Add track |
| `I` | Input monitoring | `Ctrl+E` | Export |
| `G` | Snap to grid | `+` / `-` / `F` | Zoom in / out / fit |

Mouse: Ctrl+wheel zooms, Shift+wheel scrolls horizontally, and dragging in the lower ruler strip sets a loop range.

## Building

### Option A: GitHub Actions (no local tools needed)
Push this repository to GitHub. The workflow in `.github/workflows/build-windows.yml` builds the app, the VST3 plug-ins and **`Ethereal-Setup-x.y.z.exe`** on a Windows runner. Download it from the run's **Artifacts** section.
If you push a tag such as `v1.0.0`, the installer is also attached to a GitHub Release.

```bash
git init
git add .
git commit -m "Ethereal 1.0.0"
git branch -M main
git remote add origin https://github.com/<you>/ethereal.git
git push -u origin main
git tag v1.0.0 && git push origin v1.0.0   # optional: creates a release
```

### Option B: local build on Windows
Requirements:
- **Visual Studio 2022** with "Desktop development with C++"
- **CMake** 3.22+ (bundled with VS)
- **Git**
- **Inno Setup 6** for the installer

```bat
build.bat
```

The installer appears in `dist\`. To build without the installer, run `build.bat noinstaller`. The app is then in `build\Ethereal_artefacts\Release\`.

**ASIO support:** download the ASIO SDK from Steinberg, then run:
```bat
set ASIO_SDK=C:\SDKs\asiosdk
build.bat
```

JUCE 8.0.9 is downloaded automatically. To use a local copy, pass `-DETHEREAL_JUCE_DIR=path\to\JUCE`.

## Project layout

```
Source/DSP       Effects, loudness meter, noise reduction (RNNoise + spectral), resampler
Source/Common    Look & feel, logo, effect editors and presets (shared by app + plug-ins)
Source/Plugin    Generic VST3 wrapper used for all 12 effect plug-ins
Source/App       Audio engine, project model, export, plug-in hosting, UI
third_party      RNNoise (BSD-3), Shine MP3 encoder (LGPL-2)
branding         Logo / icon sources (SVG) and renders
installer        Inno Setup script and wizard artwork
tests            Headless DSP tests (-DETHEREAL_BUILD_TESTS=ON)
```

## User data
- Settings: `%APPDATA%\Ethereal\Ethereal.settings`
- Effect presets: `%APPDATA%\Ethereal\Presets\<effect>\`
- Chain presets: `%APPDATA%\Ethereal\Chains\`
- Autosave / recovery: `%APPDATA%\Ethereal\Autosave\`

## License
Ethereal is free software under the **GNU Affero General Public License v3** (see `LICENSE`). This lets it use JUCE's free open-source licensing tier.

Third-party components:
- [JUCE](https://juce.com): AGPLv3
- [RNNoise](https://gitlab.xiph.org/xiph/rnnoise) (Xiph.Org / Mozilla): BSD-3-Clause
- [Shine](https://github.com/toots/shine): LGPL-2.0 (vendored 3.1.1; patched so `__attribute__((unused))` compiles on MSVC — see `third_party/shine/src/lib/types.h`)

VST is a registered trademark of Steinberg Media Technologies GmbH.
