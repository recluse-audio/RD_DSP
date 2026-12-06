#pragma once

#include "ADSR.h"

namespace rd_dsp
{

class EnvelopeHandler
{
public:
    enum class State
    {
        kInAttackStage,
        kInDecayStage,
        kInSustainStage,
        kInReleaseStage,
        kOff
    };

    explicit EnvelopeHandler (const ADSR& adsr);

    void prepare (double sampleRate) noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;
    void reset() noexcept;

    float getNextSample() noexcept;

    State getState() const noexcept { return mState; }
    float getCurrentLevel() const noexcept { return mCurrentLevel; }

private:
    void _startStage (State stage, float endLevel, float seconds) noexcept;
    void _startNextStage() noexcept;

    const ADSR& mADSR;
    double mSampleRate = 44100.0;

    State mState               = State::kOff;
    float mCurrentLevel        = 0.0f;
    float mStageStartLevel     = 0.0f;
    float mStageEndLevel       = 0.0f;
    int   mStageSamplesTotal   = 0;
    int   mStageSamplesElapsed = 0;
};

} // namespace rd_dsp
