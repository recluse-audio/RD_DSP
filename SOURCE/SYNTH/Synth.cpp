#include "Synth.h"

#include "../WAVEFORM/Wavetable.h"
#include "../WAVEFORM/WaveformFileManager.h"

#include <cassert>
#include <cmath>

namespace rd_dsp
{

Synth::Synth()
    : mWavetable (std::make_unique<Wavetable>())
    , mADSR (std::make_unique<ADSR>())
{
    this->setNumVoices(1);
}

Synth::~Synth() = default;

void Synth::prepare (double sampleRate, int maxBlockSize)
{
    mSampleRate = sampleRate; mBlockSize = maxBlockSize;
    const double rampSamples = kMultiVoiceGainRampSeconds * sampleRate;
    const double gainIncrement = 1.0 / rampSamples;
    mMultiVoiceGainIncrement = static_cast<float> (gainIncrement);
    for(auto& voice : mSynthVoices)
        voice.prepare(sampleRate, maxBlockSize);
}

void Synth::process (const float* const* readPointers, float* const* writePointers,
                     int numChannels, int numSamples)
{
    for(int ch = 0; ch < numChannels; ch++)
    {
        float* channel = writePointers[ch];
        for(int sampleIndex = 0; sampleIndex < numSamples; sampleIndex++)
        {
            channel[sampleIndex] = 0.f;
        }
    }

    for(auto& voice : mSynthVoices)
    {
        if(voice.isActive())
            voice.process(readPointers, writePointers, numChannels, numSamples);
    }

    _applySmoothedGainScaling (writePointers, numChannels, numSamples);
}

void Synth::_applySmoothedGainScaling (float* const* writePointers, int numChannels, int numSamples)
{
    const float targetGain = getMultiVoiceGainScaleFactor();

    for (int sampleIndex = 0; sampleIndex < numSamples; sampleIndex++)
    {
        if (mMultiVoiceGain < targetGain)
        {
            mMultiVoiceGain += mMultiVoiceGainIncrement;
            if (mMultiVoiceGain > targetGain)
            {
                mMultiVoiceGain = targetGain;
            }
        }
        else if (mMultiVoiceGain > targetGain)
        {
            mMultiVoiceGain -= mMultiVoiceGainIncrement;
            if (mMultiVoiceGain < targetGain)
            {
                mMultiVoiceGain = targetGain;
            }
        }
        for (int ch = 0; ch < numChannels; ch++)
        {
            writePointers[ch][sampleIndex] *= mMultiVoiceGain;
        }
    }
}

void Synth::noteOn (int midiNote, float midiVelocity)
{
    auto* voice = this->_findFreeVoice();

    // steal oldest active voice when pool is full
    if(voice == nullptr)
        voice = this->_findOldestVoice();

    if(voice == nullptr)
        return;

    voice->noteOn(midiNote, midiVelocity);
    voice->setAge(mNextVoiceAge++);
}

void Synth::noteOff (int midiNote, float midiVelocity)
{
    auto* voice = this->_findActiveVoice(midiNote);
    if(voice == nullptr)
        return; // shouldn't end up here

    voice->noteOff(midiVelocity);
}

void Synth::allNotesOff()
{
    for(auto& voice : mSynthVoices)
    {
        if(voice.isActive())
            voice.noteOff(0.0f);
    }
}

void Synth::fillWithBasicShapes (int waveformSize)
{
    if (mWavetable == nullptr)
        return;

    mWavetable->fillWithBasicShapes (waveformSize);
}

void Synth::setWavePosition (float wavePos)
{
    if (mWavetable == nullptr)
        return;

    mWavetable->setNormalizedWavePosition (wavePos);
}

void Synth::loadWavetable (std::string tablePath)
{
    assert (mWavetable != nullptr && "Synth::loadWavetable called before mWavetable was initialized");
    if (mWavetable == nullptr)
        return;

    WaveformFileManager::fillFromCSV (*mWavetable, tablePath);
}

void Synth::controlChange (int controlNumber, float normalizedValue)
{
}

void Synth::pitchBend (float signedNormalizedValue)
{
}

int Synth::getNumVoices() const noexcept
{
    return static_cast<int>(mSynthVoices.size());
}

int Synth::getNumActiveVoices()
{
    int numActive = 0;
    for(auto& voice : mSynthVoices)
    {
        if(voice.isActive())
        {
           numActive++;
        }
    }

    return numActive;
}



void Synth::setNumVoices(int numVoices)
{
    // too big or too small
    if(numVoices < 0 || numVoices > 10 )
        return;

    assert (mWavetable != nullptr && "Synth::setNumVoices called before mWavetable was initialized");
    if(mWavetable == nullptr)
        return;

    mSynthVoices.clear();
    mSynthVoices.reserve(static_cast<std::size_t>(numVoices));

    for(int i = 0; i < numVoices; i++)
    {
        mSynthVoices.emplace_back(*mWavetable, *mADSR);
    }

    for(auto& voice : mSynthVoices)
    {
        _applyModulatorSettings(voice);
    }
}

void Synth::setNumModulators(int numModulators)
{
    if(numModulators < 0)
    {
        return;
    }

    mModulatorRatios.assign(static_cast<std::size_t>(numModulators), 1.0f);
    mModulatorDepths.assign(static_cast<std::size_t>(numModulators), 0.0f);

    for(auto& voice : mSynthVoices)
    {
        _applyModulatorSettings(voice);
    }
}

void Synth::setModulatorRatio(int modulatorIndex, float ratio)
{
    int numModulators = static_cast<int>(mModulatorRatios.size());
    if(modulatorIndex < 0 || modulatorIndex >= numModulators)
    {
        return;
    }

    mModulatorRatios[modulatorIndex] = ratio;

    for(auto& voice : mSynthVoices)
    {
        voice.setModulatorRatio(modulatorIndex, ratio);
    }
}

void Synth::setModulatorDepth(int modulatorIndex, float depth)
{
    int numModulators = static_cast<int>(mModulatorDepths.size());
    if(modulatorIndex < 0 || modulatorIndex >= numModulators)
    {
        return;
    }

    mModulatorDepths[modulatorIndex] = depth;

    for(auto& voice : mSynthVoices)
    {
        voice.setModulatorDepth(modulatorIndex, depth);
    }
}

void Synth::_applyModulatorSettings(SynthVoice& voice)
{
    int numModulators = static_cast<int>(mModulatorRatios.size());
    voice.setNumModulators(numModulators);

    for(int modulatorIndex = 0; modulatorIndex < numModulators; modulatorIndex++)
    {
        voice.setModulatorRatio(modulatorIndex, mModulatorRatios[modulatorIndex]);
        voice.setModulatorDepth(modulatorIndex, mModulatorDepths[modulatorIndex]);
    }
}

void Synth::setGain(float gain)
{
    mGain = gain;
}

float Synth::getGain()
{
    return mGain;
}

float Synth::getMultiVoiceGainScaleFactor()
{
    float numActiveVoices = getNumActiveVoices();
    // avoid dividing by 0
    if(numActiveVoices == 0)
        return 1.f;

    return 1.f / numActiveVoices;
}

SynthVoice* Synth::_findFreeVoice()
{
    // return first inactive voice
    for(auto& voice : mSynthVoices)
    {
        if(!voice.isActive())
            return &voice;
    }

    return nullptr;
}

SynthVoice* Synth::_findActiveVoice(int midiNoteNumber)
{
    // return first inactive voice
    for(auto& voice : mSynthVoices)
    {
        if(voice.getCurrentActiveNote() == midiNoteNumber)
            return &voice;
    }

    return nullptr;
}

SynthVoice* Synth::_findOldestVoice()
{
    // return active voice with smallest age
    SynthVoice* oldest = nullptr;
    for(auto& voice : mSynthVoices)
    {
        if(!voice.isActive())
            continue;

        if(oldest == nullptr || voice.getAge() < oldest->getAge())
            oldest = &voice;
    }

    return oldest;
}

} // namespace rd_dsp
