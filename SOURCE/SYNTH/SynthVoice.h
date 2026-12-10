/**
 * Created on 2026-05-13 by Ryan Devens with Peace and Love
 */

#pragma once

#include "../ENVELOPE/EnvelopeHandler.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rd_dsp
{
class Wavetable;
class Oscillator;
class RD_Buffer;

// oscillator runs at SynthVoice mNoteFrequency times ratio
// depth - FM index
//    - carrier offset Hz = depth times oscillator Hz times its sample
struct FrequencyModulator
{
    std::unique_ptr<Oscillator> oscillator;
    float ratio = 1.f;
    float depth = 0.f;
};

/**
 * Owns an oscillator and is aware of envelopes / note on events.
 * Turns the oscillator on/off as needed.
 */
class SynthVoice
{
public:
    SynthVoice(Wavetable& waveTable, const ADSR& adsr);
    ~SynthVoice();

    SynthVoice(SynthVoice&&) noexcept;
    SynthVoice(const SynthVoice&) = delete;
    SynthVoice& operator=(SynthVoice&&) = delete;       // cannot reseat reference member
    SynthVoice& operator=(const SynthVoice&) = delete;

    std::string getEngineName() const { return "rd_dsp::SynthVoice"; }

    void prepare(double sampleRate, int maxBlockSize);
    void process(const float* const* readPointers, float* const* writePointers,
                 int numChannels, int numSamples);

    void noteOn(int midiNoteNumber, float velocity);
    // this sends the message, but doesn't always automatically free the voice
    // that may be prolonged if there is an envelope
    void noteOff(float velocity);

    static float midiToHertz (int midiNoteNumber) noexcept;

    bool isActive();
    int getCurrentActiveNote();

    void setNumModulators(int numModulators);
    void setModulatorRatio(int modulatorIndex, float ratio);
    void setModulatorDepth(int modulatorIndex, float depth);

    void setAge(std::uint64_t age) noexcept { mAge = age; }
    std::uint64_t getAge() const noexcept { return mAge; }
private:
    friend class SynthVoiceTester;

    void _stopOscillatorsWhenEnvelopeOff();
    void _processFrequencyModulated(float* const* voiceChannels, int numChannels, int numSamples);

    Wavetable& mWavetable;
    std::unique_ptr<Oscillator> mOscillator;
    // empty - process() runs mOscillator->process() unmodulated
    std::vector<FrequencyModulator> mModulators;
    float mNoteFrequency = 0.f;
    // Oscillator::process() overwrites / process() adds this into writePointers
    std::unique_ptr<RD_Buffer> mVoiceBuffer;
    EnvelopeHandler mEnvelopeHandler;
    int mCurrentMidiNote = -1;
    std::uint64_t mAge = 0;
    
    double mSampleRate = 48000;
    int mBlockSize = 512;
};

} // namespace rd_dsp
