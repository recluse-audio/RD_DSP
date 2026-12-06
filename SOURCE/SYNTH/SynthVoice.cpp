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
    mOscillator->process(readPointers, voiceChannels, numChannels, numSamples);

    for(int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
    {
        float envelopeLevel = mEnvelopeHandler.getNextSample();
        for(int ch = 0; ch < numChannels; ++ch)
        {
            float voiceSample = voiceChannels[ch][sampleIndex] * envelopeLevel;
            writePointers[ch][sampleIndex] += voiceSample;
        }
    }

    _stopOscillatorWhenEnvelopeOff();
}

void SynthVoice::noteOn (int midiNoteNumber, float velocity)
{
    mCurrentMidiNote = midiNoteNumber;
    mOscillator->setFreq (midiToHertz (midiNoteNumber));
    mOscillator->start();
    mEnvelopeHandler.noteOn();
}

void SynthVoice::noteOff (float velocity)
{
    mCurrentMidiNote = -1;
    mEnvelopeHandler.noteOff();
    _stopOscillatorWhenEnvelopeOff();
}

bool SynthVoice::isActive()
{
    return mEnvelopeHandler.getState() != EnvelopeHandler::State::kOff;
}

void SynthVoice::_stopOscillatorWhenEnvelopeOff()
{
    if(mEnvelopeHandler.getState() == EnvelopeHandler::State::kOff)
    {
        mOscillator->stop();
    }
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
