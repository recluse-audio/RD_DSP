/**
 * Created on 2026-05-13 by Ryan Devens with peace and love
 */

#pragma once

#include "SynthVoice.h"
#include "../ENVELOPE/ADSR.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rd_dsp
{
class Wavetable;

/**
 *
 */
class Synth
{
public:
    Synth();
    ~Synth();

    std::string getEngineName() const { return "rd_dsp::Synth"; }

    void prepare(double sampleRate, int maxBlockSize);
    void process(const float* const* readPointers, float* const* writePointers,
                 int numChannels, int numSamples);

    void noteOn(int midiNote, float midiVelocity);
    void noteOff(int midiNote, float midiVelocity);
    void allNotesOff();

    void controlChange(int controlNumber, float normalizedValue);
    void pitchBend(float signedNormalizedValue);

    void setNumVoices(int numVoices);
    int  getNumVoices() const noexcept;
    int getNumActiveVoices();

    void setNumModulators(int numModulators);
    void setModulatorRatio(int modulatorIndex, float ratio);
    void setModulatorDepth(int modulatorIndex, float depth);

    void setWavePosition(float wavePos);
    void loadWavetable(std::string tablePath);
    // synth.cpp in RECLUSE_SYNTH_WEB - wasm has no file for loadWavetable()
    void fillWithBasicShapes(int waveformSize);

    void setGain(float gain);
    float getGain();

    float getMultiVoiceGainScaleFactor();

    ADSR& getADSR() noexcept { return *mADSR; }
private:
friend class SynthTester;
    void _applyModulatorSettings(SynthVoice& voice);
    void _applySmoothedGainScaling (float* const* writePointers, int numChannels, int numSamples);

    std::unique_ptr<Wavetable> mWavetable;
    std::unique_ptr<ADSR> mADSR;
    std::vector<SynthVoice> mSynthVoices;
    // setNumVoices() / setNumModulators() copy both onto every voice
    std::vector<float> mModulatorRatios;
    std::vector<float> mModulatorDepths;

    double mGain = 1.0;
    double mSampleRate = 48000.0;
    int mBlockSize = 512;
    std::uint64_t mNextVoiceAge = 0;

    // full 0 to 1 change of mMultiVoiceGain takes this time
    static constexpr double kMultiVoiceGainRampSeconds = 0.01;
    // prepare() sets it / _applySmoothedGainScaling() moves mMultiVoiceGain by it per sample
    float mMultiVoiceGainIncrement = 1.0f / 480.0f;
    float mMultiVoiceGain = 1.0f;

    SynthVoice* _findFreeVoice();
    SynthVoice* _findActiveVoice(int midiNoteNumber);
    SynthVoice* _findOldestVoice();
};

} // namespace rd_dsp
