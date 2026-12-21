#pragma once
#include <cstdint>
#include <array>

// Roland Juno-106 Individual Parameter change SysEx:
//   F0 41 32 [ch] [id] [value] F7
//   ch    = MIDI channel - 1  (0x00-0x0F)
//   id    = parameter number below
//   value = 0-127 for continuous, bitmask for switch params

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

// Switches 1 (0x10) — verify against service manual with physical unit:
//   bits [1:0]  DCO Range    (0=32', 1=16', 2=8', 3=4')
//   bit  [2]    DCO Saw      (0=off, 1=on)
//   bit  [3]    DCO Pulse    (0=off, 1=on)
//   bit  [4]    DCO Sub      (0=off, 1=on)
//   bit  [5]    Sub level    (0=level1, 1=level2)
//   bits [7:6]  PWM source   (0=LFO, 1=Manual, 2=Env)

// Switches 2 (0x11) — verify against service manual with physical unit:
//   bits [1:0]  HPF          (0-3)
//   bit  [2]    VCF polarity (0=+, 1=-)
//   bit  [3]    VCA mode     (0=Env, 1=Gate)
//   bits [5:4]  Chorus       (0=off, 1=I, 2=II, 3=I+II)
