#pragma once
#include <cstdint>
#include <array>

// Roland Juno-106 SysEx message formats (getSysExData() returns bytes after F0, excluding F7):
//
// IPR — Individual Parameter:   F0 41 32 [ch] [id] [val] F7              (sz=5)
//   ch  = MIDI channel - 1 (0x00–0x0F)
//   id  = parameter id (see table below)
//   val = 0–127 for continuous; bitmask for switch params (see bit layout below)
//
// APR — All Parameters:         F0 41 30 [ch] [pp] p0…p15 [sw1] [sw2] F7 (sz=22)
//   ch  = MIDI channel - 1
//   pp  = patch number (0–127)
//   p0…p15 = continuous params (ids 0x00–0x0F), one byte each
//   sw1 = switches 1 bitmask (id 0x10); sw2 = switches 2 bitmask (id 0x11)
//   Sent by hardware on patch recall and in response to a received Program Change.
//
// Manual mode:                  F0 41 31 [ch] [pp] p0…p15 [sw1] [sw2] F7 (sz=22)
//   Same layout as APR. Sent when the MANUAL button is pressed.
//   pp = last recalled patch; params = live front-panel values.
//
// Short patch-change:           F0 41 30 [ch] [pp] F7                     (sz=4)
//   Sent on patch recall; no parameter data included.

struct Juno106Param
{
    uint8_t     id;
    const char* name;
    int         minVal;
    int         maxVal;
    bool        isBitmask;
};

static constexpr std::array<Juno106Param, 18> JUNO106_PARAMS = {{
    { 0x00, "LFO Rate",    0, 127, false },
    { 0x01, "LFO Delay",   0, 127, false },
    { 0x02, "DCO LFO",     0, 127, false },
    { 0x03, "DCO PWM",     0, 127, false },
    { 0x04, "DCO Noise",   0, 127, false },
    { 0x05, "VCF Freq",    0, 127, false },
    { 0x06, "VCF Res",     0, 127, false },
    { 0x07, "VCF Env",     0, 127, false },
    { 0x08, "VCF LFO",     0, 127, false },
    { 0x09, "VCF Key",     0, 127, false },
    { 0x0A, "VCA Level",   0, 127, false },
    { 0x0B, "ENV Attack",  0, 127, false },
    { 0x0C, "ENV Decay",   0, 127, false },
    { 0x0D, "ENV Sustain", 0, 127, false },
    { 0x0E, "ENV Release", 0, 127, false },
    { 0x0F, "DCO Sub",     0, 127, false },
    { 0x10, "Switches 1",  0, 127, true  }, // see bit layout below
    { 0x11, "Switches 2",  0, 127, true  }, // see bit layout below
}};

static constexpr int JUNO106_PARAM_COUNT = 18;
static constexpr int JUNO106_CONTINUOUS_COUNT = 16; // params 0-15 are fader values

// Free function so it can be tested without JUCE
inline std::array<uint8_t, 7> makeJuno106SysEx (uint8_t paramId, int value, int midiChannel)
{
    return {{
        0xF0,
        0x41,
        0x32,
        static_cast<uint8_t> (midiChannel & 0x0F),
        paramId,
        static_cast<uint8_t> (value & 0x7F),
        0xF7
    }};
}

// Switches 1 (0x10) — confirmed layout:
//   bit  [0]    DCO 16' range  (1=selected; 32' = bits[2:0] all clear)
//   bit  [1]    DCO 8' range   (1=selected)
//   bit  [2]    DCO 4' range   (1=selected)
//   bit  [3]    DCO Pulse      (1=on)
//   bit  [4]    DCO Saw        (1=on)
//   bit  [5]    Chorus I       (0=on, 1=off — active-low)
//   bit  [6]    Chorus II      (0=on, 1=off — active-low)

// Switches 2 (0x11) — confirmed layout:
//   bit  [0]    PWM source     (0=LFO, 1=Manual)
//   bit  [1]    VCF polarity   (0=+, 1=-)
//   bit  [2]    VCA mode       (0=ENV, 1=GATE)
//   bits [4:3]  HPF            (00=HPF3, 01=HPF2, 10=HPF1, 11=off — inverted)

// --- Switches 1 (param index 16, SysEx id 0x10) bit helpers ---
// Range: three independent enable bits — can be combined
inline int sw1Get16 (int v) { return (v >> 0) & 1; }
inline int sw1Get8  (int v) { return (v >> 1) & 1; }
inline int sw1Get4  (int v) { return (v >> 2) & 1; }

inline int sw1Set16 (int v, int b) { return (v & ~(1 << 0)) | ((b & 1) << 0); }
inline int sw1Set8  (int v, int b) { return (v & ~(1 << 1)) | ((b & 1) << 1); }
inline int sw1Set4  (int v, int b) { return (v & ~(1 << 2)) | ((b & 1) << 2); }

inline int sw1GetPulse (int v) { return (v >> 3) & 1; }
inline int sw1GetSaw   (int v) { return (v >> 4) & 1; }

// Chorus: bit5 = enable (active-low: 0=on), bit6 = level (0=II, 1=I)
// I and II are mutually exclusive buttons; both off = chorus off
inline int sw1GetChorusI  (int v) { return  !((v >> 5) & 1) &&  ((v >> 6) & 1); }
inline int sw1GetChorusII (int v) { return  !((v >> 5) & 1) && !((v >> 6) & 1); }

inline int sw1SetChorusI   (int v) { return (v & ~(0x03 << 5)) | (1 << 6); }  // bit5=0, bit6=1
inline int sw1SetChorusII  (int v) { return  v & ~(0x03 << 5); }               // bit5=0, bit6=0
inline int sw1SetChorusOff (int v) { return (v & ~(0x03 << 5)) | (0x03 << 5); } // bit5=1, bit6=1

inline int sw1SetPulse (int v, int b) { return (v & ~(1 << 3)) | ((b & 1) << 3); }
inline int sw1SetSaw   (int v, int b) { return (v & ~(1 << 4)) | ((b & 1) << 4); }

// --- Switches 2 (param index 17, SysEx id 0x11) bit helpers ---
inline int sw2GetPwmSrc  (int v) { return (v >> 0) & 1; }
inline int sw2GetVcfPol  (int v) { return (v >> 1) & 1; }
inline int sw2GetVcaMode (int v) { return (v >> 2) & 1; }
// Returns display value: 0=off, 1=HPF1, 2=HPF2, 3=HPF3
// Hardware bits[4:3]: 00=HPF3, 01=HPF2, 10=HPF1, 11=off (inverted)
inline int sw2GetHpf (int v)     { return 3 - ((v >> 3) & 0x03); }

inline int sw2SetPwmSrc  (int v, int b) { return (v & ~(1 << 0))    | ((b & 1) << 0); }
inline int sw2SetVcfPol  (int v, int b) { return (v & ~(1 << 1))    | ((b & 1) << 1); }
inline int sw2SetVcaMode (int v, int b) { return (v & ~(1 << 2))    | ((b & 1) << 2); }
// h: display value 0=off → hardware bits=3; 3=HPF3 → hardware bits=0
inline int sw2SetHpf (int v, int h)     { return (v & ~(0x03 << 3)) | ((3 - h) << 3); }
