#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "../SOURCE/ENVELOPE/ADSR.h"

using rd_dsp::ADSR;

TEST_CASE ("ADSR getNextSample ramps attack then decay then holds sustain", "[ADSR]")
{
    ADSR adsr;
    adsr.prepare (4.0);
    adsr.setAttackSeconds (1.0f);
    adsr.setDecaySeconds (1.0f);
    adsr.setSustainLevel (0.5f);
    adsr.noteOn();

    const float expected[] = { 0.25f, 0.5f, 0.75f, 1.0f, 0.875f, 0.75f, 0.625f, 0.5f, 0.5f };
    for (float expectedLevel : expected)
    {
        float level = adsr.getNextSample();
        CHECK (level == Catch::Approx (expectedLevel).margin (1e-6));
    }
    CHECK (adsr.getState() == ADSR::State::kInSustainStage);
}

TEST_CASE ("ADSR noteOff ramps from the current level to zero then turns off", "[ADSR]")
{
    ADSR adsr;
    adsr.prepare (4.0);
    adsr.setAttackSeconds (1.0f);
    adsr.setReleaseSeconds (1.0f);
    adsr.noteOn();
    adsr.getNextSample();
    adsr.getNextSample();
    adsr.noteOff();

    const float expected[] = { 0.375f, 0.25f, 0.125f, 0.0f };
    for (float expectedLevel : expected)
    {
        float level = adsr.getNextSample();
        CHECK (level == Catch::Approx (expectedLevel).margin (1e-6));
    }
    CHECK (adsr.getState() == ADSR::State::kOff);
}

TEST_CASE ("ADSR setSustainLevel clamps to kMinLevel", "[ADSR]")
{
    ADSR adsr;
    adsr.prepare (4.0);
    adsr.setAttackSeconds (0.0f);
    adsr.setDecaySeconds (0.0f);
    adsr.setSustainLevel (-3.0f);
    adsr.noteOn();

    float level = adsr.getNextSample();
    CHECK (level == Catch::Approx (ADSR::kMinLevel));
}
