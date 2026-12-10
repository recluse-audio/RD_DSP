#include "SynthVoice.h"

#include "../WAVEFORM/Wavetable.h"
#include "../OSCILLATOR/Oscillator.h"
#include "../RD_BUFFER/RD_Buffer.h"

#include <cmath>

namespace rd_dsp
{

static constexpr int kMaxVoiceChannels = 2;

SynthVoice::SynthVoice (Wavetable& waveTable, const ADSR& adsr)
    : mWavetable (waveTable)
    , mOscillator (std::make_unique<Oscillator>(waveTable))
    , mVoiceBuffer (std::make_unique<RD_Buffer>(kMaxVoiceChannels, 512))
    , mEnvelopeHandler (adsr)
{
}

SynthVoice::~SynthVoice() = default;
SynthVoice::SynthVoice (SynthVoice&&) noexcept = default;

void SynthVoice::prepare (double sampleRate, int maxBlockSize)
{
    mSampleRate = sampleRate; mBlockSize = maxBlockSize;
    mOscillator->prepare(sampleRate, maxBlockSize);
    for(FrequencyModulator& modulator : mModulators)
    {
        modulator.oscillator->prepare(sampleRate, maxBlockSize);
    }
    mVoiceBuffer->setSize(kMaxVoiceChannels, maxBlockSize);
    mEnvelopeHandler.prepare(sampleRate);
}

void SynthVoice::process (const float* const* readPointers, float* const* writePointers,
                          int numChannels, int numSamples)
{
    if(!isActive())
        return;

    if(numChannels > mVoiceBuffer->getNumChannels())
        numChannels = mVoiceBuffer->getNumChannels();

    if(numSamples > mVoiceBuffer->getNumSamples())
        numSamples = mVoiceBuffer->getNumSamples();

    float* const* voiceChannels = mVoiceBuffer->getWriteArray();
    if(mModulators.empty())
    {
        mOscillator->process(readPointers, voiceChannels, numChannels, numSamples);
    }
    else
    {
        _processFrequencyModulated(voiceChannels, numChannels, numSamples);
    }

    for(int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {
        float envelopeLevel = mEnvelopeHandler.getNextSample();
        for(int ch = 0; ch < numChannels; ++ch)
        {
            float voiceSample = voiceChannels[ch][sampleIndex] * envelopeLevel;
            writePointers[ch][sampleIndex] += voiceSample;
        }
    }

    _stopOscillatorsWhenEnvelopeOff();
}

void SynthVoice::_processFrequencyModulated (float* const* voiceChannels, int numChannels, int numSamples)
{
    for(int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {
        float frequencyOffset = 0.f;
        for(FrequencyModulator& modulator : mModulators)
        {
            float modulatorSample = modulator.oscillator->processSingleSample();
            float modulatorFrequency = mNoteFrequency * modulator.ratio;
            frequencyOffset += modulator.depth * modulatorFrequency * modulatorSample;
        }

        float carrierFrequency = mNoteFrequency + frequencyOffset;
        float carrierSample = mOscillator->processSingleSampleAtFrequency (carrierFrequency);
        for(int ch = 0; ch < numChannels; ++ch)
        {
            voiceChannels[ch][sampleIndex] = carrierSample;
        }
    }
}

void SynthVoice::noteOn (int midiNoteNumber, float velocity)
{
    mCurrentMidiNote = midiNoteNumber;
    mNoteFrequency = midiToHertz (midiNoteNumber);
    mOscillator->setFreq (mNoteFrequency);
    mOscillator->start();
    for(FrequencyModulator& modulator : mModulators)
    {
        float modulatorFrequency = mNoteFrequency * modulator.ratio;
        modulator.oscillator->setFreq (modulatorFrequency);
        modulator.oscillator->start();
    }
    mEnvelopeHandler.noteOn();
}

void SynthVoice::noteOff (float velocity)
{
    mCurrentMidiNote = -1;
    mEnvelopeHandler.noteOff();
    _stopOscillatorsWhenEnvelopeOff();
}

bool SynthVoice::isActive()
{
    return mEnvelopeHandler.getState() != EnvelopeHandler::State::kOff;
}

void SynthVoice::_stopOscillatorsWhenEnvelopeOff()
{
    if(mEnvelopeHandler.getState() == EnvelopeHandler::State::kOff)
    {
        mOscillator->stop();
        for(FrequencyModulator& modulator : mModulators)
        {
            modulator.oscillator->stop();
        }
    }
}

void SynthVoice::setNumModulators (int numModulators)
{
    if(numModulators < 0)
    {
        return;
    }

    mModulators.clear();
    for(int i = 0; i < numModulators; i++)
    {
        FrequencyModulator modulator;
        modulator.oscillator = std::make_unique<Oscillator>(mWavetable);
        modulator.oscillator->prepare(mSampleRate, mBlockSize);
        mModulators.push_back(std::move(modulator));
    }
}

void SynthVoice::setModulatorRatio (int modulatorIndex, float ratio)
{
    int numModulators = static_cast<int>(mModulators.size());
    if(modulatorIndex < 0 || modulatorIndex >= numModulators)
    {
        return;
    }

    FrequencyModulator& modulator = mModulators[modulatorIndex];
    modulator.ratio = ratio;
    float modulatorFrequency = mNoteFrequency * ratio;
    modulator.oscillator->setFreq (modulatorFrequency);
}

void SynthVoice::setModulatorDepth (int modulatorIndex, float depth)
{
    int numModulators = static_cast<int>(mModulators.size());
    if(modulatorIndex < 0 || modulatorIndex >= numModulators)
    {
        return;
    }

    mModulators[modulatorIndex].depth = depth;
}

int SynthVoice::getCurrentActiveNote()
{
    return mCurrentMidiNote;
}

float SynthVoice::midiToHertz (int midiNoteNumber) noexcept
{
    return 440.0f * std::pow (2.0f, (static_cast<float> (midiNoteNumber) - 69.0f) / 12.0f);
}

} // namespace rd_dsp
