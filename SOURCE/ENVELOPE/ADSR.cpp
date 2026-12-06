#include "ADSR.h"

#include <algorithm>

namespace rd_dsp
{

void ADSR::setAttackSeconds (float seconds) noexcept
{
    mAttackSeconds = std::max (seconds, 0.0f);
}

void ADSR::setDecaySeconds (float seconds) noexcept
{
    mDecaySeconds = std::max (seconds, 0.0f);
}

void ADSR::setPeakLevel (float level) noexcept
{
    mPeakLevel = std::clamp (level, kMinLevel, kMaxLevel);
}

void ADSR::setSustainLevel (float level) noexcept
{
    mSustainLevel = std::clamp (level, kMinLevel, kMaxLevel);
}

void ADSR::setReleaseSeconds (float seconds) noexcept
{
    mReleaseSeconds = std::max (seconds, 0.0f);
}

} // namespace rd_dsp
