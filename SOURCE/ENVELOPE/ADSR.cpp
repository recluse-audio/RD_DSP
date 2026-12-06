#include "ADSR.h"
#include "../INTERPOLATOR/Interpolator.h"

#include <algorithm>

namespace rd_dsp
{

void ADSR::prepare (double sampleRate) noexcept
{
    mSampleRate = sampleRate;
    reset();
}

void ADSR::setAttackSeconds (float seconds) noexcept
{
    mAttackSeconds = std::max (seconds, 0.0f);
}

void ADSR::setDecaySeconds (float seconds) noexcept
{
    mDecaySeconds = std::max (seconds, 0.0f);
}

void ADSR::setSustainLevel (float level) noexcept
{
    mSustainLevel = std::clamp (level, kMinLevel, kMaxLevel);
}

void ADSR::setReleaseSeconds (float seconds) noexcept
{
    mReleaseSeconds = std::max (seconds, 0.0f);
}

void ADSR::noteOn() noexcept
{
    _startStage (State::kInAttackStage, kMaxLevel, mAttackSeconds);
}

void ADSR::noteOff() noexcept
{
    if (mState == State::kOff)
    {
        return;
    }
    _startStage (State::kInReleaseStage, 0.0f, mReleaseSeconds);
}

void ADSR::reset() noexcept
{
    mState               = State::kOff;
    mCurrentLevel        = 0.0f;
    mStageStartLevel     = 0.0f;
    mStageEndLevel       = 0.0f;
    mStageSamplesTotal   = 0;
    mStageSamplesElapsed = 0;
}

float ADSR::getNextSample() noexcept
{
    if (mState == State::kOff)
    {
        return mCurrentLevel;
    }
    if (mState == State::kInSustainStage)
    {
        mCurrentLevel = mSustainLevel;
        return mCurrentLevel;
    }

    mStageSamplesElapsed++;
    double elapsed = static_cast<double> (mStageSamplesElapsed);
    double total = static_cast<double> (mStageSamplesTotal);
    double deltaPercent = elapsed / total;
    double level = Interpolator::linearInterp (mStageStartLevel, mStageEndLevel, deltaPercent);
    mCurrentLevel = static_cast<float> (level);

    if (mStageSamplesElapsed >= mStageSamplesTotal)
    {
        _startNextStage();
    }
    return mCurrentLevel;
}

void ADSR::_startStage (State stage, float endLevel, float seconds) noexcept
{
    mState               = stage;
    mStageStartLevel     = mCurrentLevel;
    mStageEndLevel       = endLevel;
    mStageSamplesElapsed = 0;
    double samples = static_cast<double> (seconds) * mSampleRate;
    mStageSamplesTotal = static_cast<int> (samples);

    if (mStageSamplesTotal == 0)
    {
        mCurrentLevel = endLevel;
        _startNextStage();
    }
}

void ADSR::_startNextStage() noexcept
{
    if (mState == State::kInAttackStage)
    {
        _startStage (State::kInDecayStage, mSustainLevel, mDecaySeconds);
    }
    else if (mState == State::kInDecayStage)
    {
        mState = State::kInSustainStage;
        mCurrentLevel = mSustainLevel;
    }
    else if (mState == State::kInReleaseStage)
    {
        reset();
    }
}

} // namespace rd_dsp
