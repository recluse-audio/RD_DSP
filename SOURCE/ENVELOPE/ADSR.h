#pragma once

namespace rd_dsp
{

class ADSR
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

    static constexpr float kMinLevel = -1.0f;
    static constexpr float kMaxLevel = 1.0f;

    void prepare (double sampleRate) noexcept;

    void setAttackSeconds (float seconds) noexcept;
    void setDecaySeconds (float seconds) noexcept;
    void setSustainLevel (float level) noexcept;
    void setReleaseSeconds (float seconds) noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;
    void reset() noexcept;

    float getNextSample() noexcept;

    State getState() const noexcept { return mState; }
    float getCurrentLevel() const noexcept { return mCurrentLevel; }

private:
    void _startStage (State stage, float endLevel, float seconds) noexcept;
    void _startNextStage() noexcept;

    double mSampleRate     = 44100.0;
    float  mAttackSeconds  = 0.01f;
    float  mDecaySeconds   = 0.1f;
    float  mSustainLevel   = 0.7f;
    float  mReleaseSeconds = 0.2f;

    State mState               = State::kOff;
    float mCurrentLevel        = 0.0f;
    float mStageStartLevel     = 0.0f;
    float mStageEndLevel       = 0.0f;
    int   mStageSamplesTotal   = 0;
    int   mStageSamplesElapsed = 0;
};

} // namespace rd_dsp
