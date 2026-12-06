#pragma once

namespace rd_dsp
{

class ADSR
{
public:
    static constexpr float kMinLevel = -1.0f;
    static constexpr float kMaxLevel = 1.0f;

    void setAttackSeconds (float seconds) noexcept;
    void setDecaySeconds (float seconds) noexcept;
    void setPeakLevel (float level) noexcept;
    void setSustainLevel (float level) noexcept;
    void setReleaseSeconds (float seconds) noexcept;

    float getAttackSeconds() const noexcept { return mAttackSeconds; }
    float getDecaySeconds() const noexcept { return mDecaySeconds; }
    float getPeakLevel() const noexcept { return mPeakLevel; }
    float getSustainLevel() const noexcept { return mSustainLevel; }
    float getReleaseSeconds() const noexcept { return mReleaseSeconds; }

private:
    float  mAttackSeconds  = 0.01f;
    float  mDecaySeconds   = 0.1f;
    float  mPeakLevel      = kMaxLevel;
    float  mSustainLevel   = 0.7f;
    float  mReleaseSeconds = 0.2f;
};

} // namespace rd_dsp
