#include <cstdio>
#include <cstdlib>
#include "../Source/Juno106Params.h"

static int failures = 0;

#define CHECK(cond, msg) \
    do { if (!(cond)) { printf("FAIL: %s\n", msg); ++failures; } \
         else         { printf("pass: %s\n", msg); } } while(0)

static void testSysExBytes()
{
    // VCF Freq (0x05) = 64 (0x40) on channel 1 (0x00)
    auto msg = makeJuno106SysEx (0x05, 64, 0);
    CHECK (msg[0] == 0xF0, "SysEx start byte");
    CHECK (msg[1] == 0x41, "Roland manufacturer ID");
    CHECK (msg[2] == 0x32, "Juno-106 model byte");
    CHECK (msg[3] == 0x00, "MIDI channel 1 = 0x00");
    CHECK (msg[4] == 0x05, "VCF Freq param ID");
    CHECK (msg[5] == 0x40, "value 64 = 0x40");
    CHECK (msg[6] == 0xF7, "SysEx end byte");
}

static void testChannelByte()
{
    CHECK (makeJuno106SysEx (0x00, 0, 0)[3]  == 0x00, "ch 1 -> byte 0x00");
    CHECK (makeJuno106SysEx (0x00, 0, 15)[3] == 0x0F, "ch 16 -> byte 0x0F");
    CHECK (makeJuno106SysEx (0x00, 0, 16)[3] == 0x00, "channel wraps at 16");
}

static void testValueClamping()
{
    CHECK (makeJuno106SysEx (0x00, 127, 0)[5] == 0x7F, "max value 127");
    CHECK (makeJuno106SysEx (0x00, 0,   0)[5] == 0x00, "min value 0");
    // high bit must always be clear (MIDI data byte)
    CHECK ((makeJuno106SysEx (0x00, 127, 0)[5] & 0x80) == 0, "high bit clear");
}

static void testParamMap()
{
    // No duplicate IDs
    for (int i = 0; i < JUNO106_PARAM_COUNT; ++i)
        for (int j = i + 1; j < JUNO106_PARAM_COUNT; ++j)
            CHECK (JUNO106_PARAMS[i].id != JUNO106_PARAMS[j].id, "no duplicate param IDs");

    // Counts are consistent
    CHECK (JUNO106_CONTINUOUS_COUNT < JUNO106_PARAM_COUNT, "continuous < total");

    // All continuous params have valid 0-127 range
    for (int i = 0; i < JUNO106_CONTINUOUS_COUNT; ++i)
    {
        CHECK (JUNO106_PARAMS[i].minVal >= 0,   "min >= 0");
        CHECK (JUNO106_PARAMS[i].maxVal <= 127, "max <= 127");
        CHECK (!JUNO106_PARAMS[i].isBitmask,    "continuous params not bitmask");
    }
}

int main()
{
    printf("--- Uni SysEx Tests ---\n");
    testSysExBytes();
    testChannelByte();
    testValueClamping();
    testParamMap();
    printf("-----------------------\n");
    if (failures > 0)
        printf("FAILED: %d test(s)\n", failures);
    else
        printf("All tests passed.\n");
    return failures > 0 ? 1 : 0;
}
