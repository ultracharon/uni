# Uni — Juno-106 Editor

Real-time AU MIDI Effect plugin for the Roland Juno-106. Built with JUCE 8, targeting Logic Pro on Apple Silicon.

Sends individual parameter SysEx directly to the hardware. All parameters update live as you move sliders. Plugin state (parameter values, MIDI port, channel) saves and restores with Logic sessions and presets.

---

## Current State

- 16 continuous parameter sliders (LFO, DCO, VCF, VCA, ENV)
- Switch panel: DCO range (16'/8'/4'/32'), Pulse, Saw, Chorus I/II, PWM source, VCF polarity, VCA mode, HPF
- Three-part patch selector (Group A/B · Bank 1–8 · Patch 1–8), shows `--` in manual mode
- Hardware sync: plugin updates sliders/switches when you change patches or press MANUAL on the hardware
- MIDI output port selector and channel selector
- State persists across Logic sessions and plugin presets
- Patch librarian: Load and Save individual patches as `.syx` files
- Dump All: cycles through all 128 patches and saves them as `000.syx`–`127.syx`

**Not yet implemented:**
- Virtual modulation matrix (virtual LFOs/envelopes modulating hardware params)

---

## Building

Requires JUCE 8 at `/Applications/JUCE/`.

1. Open `Uni.jucer` in Projucer
2. Save Project — generates `Builds/MacOSX/Uni.xcodeproj`
3. Build in Xcode or via terminal:

```bash
cd Builds/MacOSX
xcodebuild -project Uni.xcodeproj -target "Uni - AU" -configuration Debug
```

4. Copy to AU folder:

```bash
cp -R Builds/MacOSX/build/Debug/Uni.component ~/Library/Audio/Plug-Ins/Components/
```

5. Rescan in Logic: **Logic Pro → Settings → Plug-in Manager → Reset & Rescan Selection**

Tests run automatically as a post-build phase. See [Testing](#testing) below.

---

## Logic Setup

1. Create a **Software Instrument** track
2. Set the instrument to **External Instrument** (AU Instruments → Apple)
3. In the External Instrument plugin: set MIDI Destination to your interface/Juno port and channel
4. Set Audio Input to whichever interface channel the Juno's audio returns on
5. Insert **Uni** in the **MIDI FX** slot on the same track
6. In Uni: set MIDI Out to the same port as the External Instrument, set Ch to match

---

## SysEx Format

Roland Juno-106 Individual Parameter change:

```
F0 41 32 [ch] [param] [value] F7
```

| Byte | Value | Meaning |
|------|-------|---------|
| F0 | — | SysEx start |
| 41 | — | Roland manufacturer ID |
| 32 | — | Juno-106 model |
| ch | 0x00–0x0F | MIDI channel (channel - 1) |
| param | see below | Parameter ID |
| value | 0–127 | Parameter value |
| F7 | — | SysEx end |

### Parameter Map

| ID | Name | Range |
|----|------|-------|
| 00 | LFO Rate | 0–127 |
| 01 | LFO Delay | 0–127 |
| 02 | DCO LFO | 0–127 |
| 03 | DCO PWM | 0–127 |
| 04 | DCO Noise | 0–127 |
| 05 | VCF Freq | 0–127 |
| 06 | VCF Res | 0–127 |
| 07 | VCF Env | 0–127 |
| 08 | VCF LFO | 0–127 |
| 09 | VCF Key | 0–127 |
| 0A | VCA Level | 0–127 |
| 0B | ENV Attack | 0–127 |
| 0C | ENV Decay | 0–127 |
| 0D | ENV Sustain | 0–127 |
| 0E | ENV Release | 0–127 |
| 0F | DCO Sub | 0–127 |
| 10 | Switches 1 | bitmask — DCO waveforms, range, PWM source |
| 11 | Switches 2 | bitmask — Chorus, HPF, VCA mode, VCF polarity |

Switch bit layouts are documented and confirmed in `Source/Juno106Params.h`.

---

## Testing

Tests run automatically after every build via a post-build Xcode phase. To run manually:

```bash
./test.sh
```

Tests cover SysEx byte construction, channel encoding, value clamping, and parameter map integrity. All tests are pure C++ with no JUCE dependency — compile and run in under a second.

Add new tests to `Tests/SysExTest.cpp` as new logic is introduced (especially the mod matrix).

---

## Roadmap

- [x] Switch parameter UI (buttons for DCO waveforms, chorus, HPF, etc.)
- [x] Patch dump/load (SysEx bulk dump from hardware)
- [x] Patch librarian (local patch storage, naming, browsing)
- [ ] Virtual modulation matrix (internal LFO/envelope sources → hardware params)
  - Virtual LFO with multiple waveforms (sine, square, S&H, random)
  - LFO-to-LFO modulation (LFO1 rate modulated by LFO2)
  - Tempo sync to DAW transport
  - Throttled SysEx output (~50Hz per param) to avoid flooding the 106's UART
