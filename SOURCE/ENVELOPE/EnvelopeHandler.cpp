#include "EnvelopeHandler.h"
#include "../INTERPOLATOR/Interpolator.h"

namespace rd_dsp
{

EnvelopeHandler::EnvelopeHandler (const ADSR& adsr)
    : mADSR (adsr)
{
}

void EnvelopeHandler::prepare (double sampleRate) noexcept
{
    mSampleRate = sampleRate;
    reset();
}

void EnvelopeHandler::noteOn() noexcept
{
    _startStage (State::kInAttackStage, mADSR.getPeakLevel(), mADSR.getAttackSeconds());
}

void EnvelopeHandler::noteOff() noexcept
{
    if (mState == State::kOff)
    {
        return;
    }
    _startStage (State::kInReleaseStage, 0.0f, mADSR.getReleaseSeconds());
}

void EnvelopeHandler::reset() noexcept
{
    mState               = State::kOff;
    mCurrentLevel        = 0.0f;
    mStageStartLevel     = 0.0f;
    mStageEndLevel       = 0.0f;
    mStageSamplesTotal   = 0;
    mStageSamplesElapsed = 0;
}

float EnvelopeHandler::getNextSample() noexcept
{
    if (mState == State::kOff)
    {
        return mCurrentLevel;
    }
    if (mState == State::kInSustainStage)
    {
        mCurrentLevel = mADSR.getSustainLevel();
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

void EnvelopeHandler::_startStage (State stage, float endLevel, float seconds) noexcept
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

void EnvelopeHandler::_startNextStage() noexcept
{
    if (mState == State::kInAttackStage)
    {
        _startStage (State::kInDecayStage, mADSR.getSustainLevel(), mADSR.getDecaySeconds());
    }
    else if (mState == State::kInDecayStage)
    {
        mState = State::kInSustainStage;
        mCurrentLevel = mADSR.getSustainLevel();
    }
    else if (mState == State::kInReleaseStage)
    {
        reset();
    }
}

} // namespace rd_dsp
