#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "../SOURCE/ENVELOPE/ADSR.h"
#include "../SOURCE/ENVELOPE/EnvelopeHandler.h"

using rd_dsp::ADSR;
using rd_dsp::EnvelopeHandler;

TEST_CASE ("EnvelopeHandler getNextSample ramps attack then decay then holds sustain", "[EnvelopeHandler]")
{
    ADSR adsr;
    adsr.setAttackSeconds (1.0f);
    adsr.setDecaySeconds (1.0f);
    adsr.setSustainLevel (0.5f);
    EnvelopeHandler handler (adsr);
    handler.prepare (4.0);
    handler.noteOn();

    const float expected[] = { 0.25f, 0.5f, 0.75f, 1.0f, 0.875f, 0.75f, 0.625f, 0.5f, 0.5f };
    for (float expectedLevel : expected)
    {
        float level = handler.getNextSample();
        CHECK (level == Catch::Approx (expectedLevel).margin (1e-6));
    }
    CHECK (handler.getState() == EnvelopeHandler::State::kInSustainStage);
}

TEST_CASE ("EnvelopeHandler noteOff ramps from the current level to zero then turns off", "[EnvelopeHandler]")
{
    ADSR adsr;
    adsr.setAttackSeconds (1.0f);
    adsr.setReleaseSeconds (1.0f);
    EnvelopeHandler handler (adsr);
    handler.prepare (4.0);
    handler.noteOn();
    handler.getNextSample();
    handler.getNextSample();
    handler.noteOff();

    const float expected[] = { 0.375f, 0.25f, 0.125f, 0.0f };
    for (float expectedLevel : expected)
    {
        float level = handler.getNextSample();
        CHECK (level == Catch::Approx (expectedLevel).margin (1e-6));
    }
    CHECK (handler.getState() == EnvelopeHandler::State::kOff);
}

TEST_CASE ("EnvelopeHandler noteOn on one handler leaves a second handler on the same ADSR off", "[EnvelopeHandler]")
{
    ADSR adsr;
    adsr.setAttackSeconds (1.0f);
    EnvelopeHandler first (adsr);
    EnvelopeHandler second (adsr);
    first.prepare (4.0);
    second.prepare (4.0);
    first.noteOn();

    float firstLevel = first.getNextSample();
    float secondLevel = second.getNextSample();
    CHECK (firstLevel == Catch::Approx (0.25f).margin (1e-6));
    CHECK (secondLevel == Catch::Approx (0.0f).margin (1e-6));
    CHECK (second.getState() == EnvelopeHandler::State::kOff);
}

TEST_CASE ("EnvelopeHandler noteOn ramps attack to the ADSR peak level", "[EnvelopeHandler]")
{
    ADSR adsr;
    adsr.setAttackSeconds (1.0f);
    adsr.setPeakLevel (0.7f);
    EnvelopeHandler handler (adsr);
    handler.prepare (2.0);
    handler.noteOn();

    float firstLevel = handler.getNextSample();
    float secondLevel = handler.getNextSample();
    CHECK (firstLevel == Catch::Approx (0.35f).margin (1e-6));
    CHECK (secondLevel == Catch::Approx (0.7f).margin (1e-6));
}
