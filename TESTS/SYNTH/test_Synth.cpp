/**
 * Created on 2026-05-13 by Ryan Devens with peace and love
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

#include "SYNTH/Synth.h"
#include "SYNTH/SynthVoice.h"
#include "ENVELOPE/ADSR.h"
#include "OSCILLATOR/Oscillator.h"
#include "WAVEFORM/Wavetable.h"
#include "RD_BUFFER/RD_Buffer.h"
#include "RD_BUFFER/BufferFiller.h"

#ifndef RD_DSP_TESTS_DIR
#define RD_DSP_TESTS_DIR "."
#endif

namespace rd_dsp
{
class SynthTester
{
public:
    static std::vector<SynthVoice>& voices (Synth& s) { return s.mSynthVoices; }
    static double sampleRate (const Synth& s) { return s.mSampleRate; }
    static int    blockSize  (const Synth& s) { return s.mBlockSize; }
    static Wavetable& wavetable (Synth& s) { return *s.mWavetable; }

    static SynthVoice* findFreeVoice   (Synth& s)            { return s._findFreeVoice(); }
    static SynthVoice* findActiveVoice (Synth& s, int note)  { return s._findActiveVoice (note); }
    static SynthVoice* findOldestVoice (Synth& s)            { return s._findOldestVoice(); }
    static void applyModulatorSettings (Synth& s, SynthVoice& v) { s._applyModulatorSettings (v); }
};

class SynthVoiceTester
{
public:
    static Oscillator* oscillator (SynthVoice& v) { return v.mOscillator.get(); }
    static double sampleRate (const SynthVoice& v) { return v.mSampleRate; }
    static int    blockSize  (const SynthVoice& v) { return v.mBlockSize; }
    static Wavetable& wavetable (SynthVoice& v) { return v.mWavetable; }

    static double oscillatorSampleRate (SynthVoice& v) { return v.mOscillator->mSampleRate; }
    static int    oscillatorBlockSize  (SynthVoice& v) { return v.mOscillator->mBlockSize; }
    static const Wavetable* oscillatorWavetable (SynthVoice& v) { return &v.mOscillator->mWavetable; }
    static float  oscillatorFrequency  (SynthVoice& v) { return v.mOscillator->mFrequency; }
    static bool   oscillatorIsRunning  (SynthVoice& v) { return v.mOscillator->mIsRunning; }
    static void   resetOscillatorPhase (SynthVoice& v) { v.mOscillator->mCurrentIndex = 0.f; }
    static float  oscillatorCurrentIndex (SynthVoice& v) { return v.mOscillator->mCurrentIndex; }
    static std::vector<FrequencyModulator>& modulators (SynthVoice& v) { return v.mModulators; }
    static const Wavetable* modulatorWavetable (FrequencyModulator& m) { return &m.oscillator->mWavetable; }
    static float  modulatorFrequency (FrequencyModulator& m) { return m.oscillator->mFrequency; }
    static bool   modulatorIsRunning (FrequencyModulator& m) { return m.oscillator->mIsRunning; }
};
} // namespace rd_dsp

using rd_dsp::SynthTester;
using rd_dsp::SynthVoiceTester;

static rd_dsp::ADSR makeInstantADSR()
{
    rd_dsp::ADSR adsr;
    adsr.setAttackSeconds (0.0f);
    adsr.setDecaySeconds (0.0f);
    adsr.setSustainLevel (1.0f);
    adsr.setReleaseSeconds (0.0f);
    return adsr;
}

static void setInstantEnvelope (rd_dsp::Synth& synth)
{
    rd_dsp::ADSR instantADSR = makeInstantADSR();
    synth.getADSR() = instantADSR;
}

TEST_CASE ("Synth::getEngineName returns rd_dsp::Synth", "[Synth]")
{
    rd_dsp::Synth synth;
    REQUIRE (synth.getEngineName() == "rd_dsp::Synth");
}

TEST_CASE ("Synth::setNumVoices adjusts voice count", "[Synth]")
{
    rd_dsp::Synth synth;

    // ctor seeds with 1 voice
    REQUIRE (synth.getNumVoices() == 1);

    synth.setNumVoices (5);
    CHECK (synth.getNumVoices() == 5);

    synth.setNumVoices (10); // upper bound
    CHECK (synth.getNumVoices() == 10);

    synth.setNumVoices (0); // lower bound
    CHECK (synth.getNumVoices() == 0);

    // out-of-range values are ignored; count must not change
    synth.setNumVoices (3);
    REQUIRE (synth.getNumVoices() == 3);

    synth.setNumVoices (-1);
    CHECK (synth.getNumVoices() == 3);

    synth.setNumVoices (11);
    CHECK (synth.getNumVoices() == 3);
}

TEST_CASE ("Synth instantiates voice+oscillator hierarchy sharing wavetable", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (4);

    auto& voices = SynthTester::voices (synth);
    REQUIRE (voices.size() == 4);

    const rd_dsp::Wavetable* sharedWavetable = &SynthTester::wavetable (synth);

    for (auto& voice : voices)
    {
        // voice references the synth's wavetable
        CHECK (&SynthVoiceTester::wavetable (voice) == sharedWavetable);

        // oscillator constructed in voice ctor
        REQUIRE (SynthVoiceTester::oscillator (voice) != nullptr);

        // oscillator references the same wavetable
        CHECK (SynthVoiceTester::oscillatorWavetable (voice) == sharedWavetable);
    }
}

TEST_CASE ("Synth::_findFreeVoice returns first inactive voice or nullptr", "[Synth]")
{
    rd_dsp::Synth synth;
    setInstantEnvelope (synth);
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    // all voices inactive on fresh synth -> first voice returned
    rd_dsp::SynthVoice* free0 = SynthTester::findFreeVoice (synth);
    REQUIRE (free0 != nullptr);
    CHECK (free0 == &voices[0]);

    // activate voice 0 -> next free is voice 1
    voices[0].noteOn (60, 1.0f);
    rd_dsp::SynthVoice* free1 = SynthTester::findFreeVoice (synth);
    REQUIRE (free1 != nullptr);
    CHECK (free1 == &voices[1]);

    // activate voice 1 -> next free is voice 2
    voices[1].noteOn (62, 1.0f);
    rd_dsp::SynthVoice* free2 = SynthTester::findFreeVoice (synth);
    REQUIRE (free2 != nullptr);
    CHECK (free2 == &voices[2]);

    // activate all -> nullptr
    voices[2].noteOn (64, 1.0f);
    CHECK (SynthTester::findFreeVoice (synth) == nullptr);

    // free middle voice -> that one returned
    voices[1].noteOff (0.f);
    rd_dsp::SynthVoice* freeMid = SynthTester::findFreeVoice (synth);
    CHECK (freeMid == &voices[1]);
}

TEST_CASE ("Synth::noteOn steals oldest voice when pool is full", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    // fill the pool: voice 0 oldest, voice 2 newest
    synth.noteOn (60, 1.0f);
    synth.noteOn (62, 1.0f);
    synth.noteOn (64, 1.0f);

    REQUIRE (voices[0].getCurrentActiveNote() == 60);
    REQUIRE (voices[1].getCurrentActiveNote() == 62);
    REQUIRE (voices[2].getCurrentActiveNote() == 64);

    // pool full -> next noteOn steals oldest (voice 0)
    synth.noteOn (67, 1.0f);
    CHECK (voices[0].getCurrentActiveNote() == 67);
    CHECK (voices[1].getCurrentActiveNote() == 62);
    CHECK (voices[2].getCurrentActiveNote() == 64);

    // stolen voice is now newest -> next steal hits voice 1 (now oldest)
    synth.noteOn (69, 1.0f);
    CHECK (voices[0].getCurrentActiveNote() == 67);
    CHECK (voices[1].getCurrentActiveNote() == 69);
    CHECK (voices[2].getCurrentActiveNote() == 64);
}

TEST_CASE ("Synth::_findOldestVoice returns active voice with smallest age or nullptr", "[Synth]")
{
    rd_dsp::Synth synth;
    setInstantEnvelope (synth);
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    // nothing active -> nullptr
    CHECK (SynthTester::findOldestVoice (synth) == nullptr);

    // stamp ages in non-index order: v1 oldest, v2 middle, v0 newest
    voices[1].noteOn (60, 1.0f); voices[1].setAge (10);
    voices[2].noteOn (62, 1.0f); voices[2].setAge (20);
    voices[0].noteOn (64, 1.0f); voices[0].setAge (30);

    CHECK (SynthTester::findOldestVoice (synth) == &voices[1]);

    // release oldest -> next oldest active wins
    voices[1].noteOff (0.f);
    CHECK (SynthTester::findOldestVoice (synth) == &voices[2]);

    // release remaining -> nullptr
    voices[2].noteOff (0.f);
    voices[0].noteOff (0.f);
    CHECK (SynthTester::findOldestVoice (synth) == nullptr);
}

TEST_CASE ("Synth::_findActiveVoice returns voice holding the midi note or nullptr", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    // nothing playing -> nullptr for any note
    CHECK (SynthTester::findActiveVoice (synth, 60) == nullptr);

    voices[0].noteOn (60, 1.0f);
    voices[1].noteOn (64, 1.0f);
    voices[2].noteOn (67, 1.0f);

    CHECK (SynthTester::findActiveVoice (synth, 60) == &voices[0]);
    CHECK (SynthTester::findActiveVoice (synth, 64) == &voices[1]);
    CHECK (SynthTester::findActiveVoice (synth, 67) == &voices[2]);

    // unknown note -> nullptr
    CHECK (SynthTester::findActiveVoice (synth, 42) == nullptr);

    // noteOff clears the current note; lookup no longer finds it
    voices[1].noteOff (0.f);
    CHECK (SynthTester::findActiveVoice (synth, 64) == nullptr);
    CHECK (SynthTester::findActiveVoice (synth, 60) == &voices[0]);
    CHECK (SynthTester::findActiveVoice (synth, 67) == &voices[2]);
}

TEST_CASE ("SynthVoice::midiToHertz converts MIDI note numbers to frequencies", "[SynthVoice]")
{
    // A4 = MIDI 69 = 440 Hz (reference)
    CHECK (rd_dsp::SynthVoice::midiToHertz (69) == Catch::Approx (440.0).margin (1e-4));

    // octave relationships
    CHECK (rd_dsp::SynthVoice::midiToHertz (57) == Catch::Approx (220.0).margin (1e-4)); // A3
    CHECK (rd_dsp::SynthVoice::midiToHertz (81) == Catch::Approx (880.0).margin (1e-4)); // A5
    CHECK (rd_dsp::SynthVoice::midiToHertz (45) == Catch::Approx (110.0).margin (1e-4)); // A2

    // middle C
    CHECK (rd_dsp::SynthVoice::midiToHertz (60) == Catch::Approx (261.6255653006).margin (1e-3));

    // semitone above A4 = A#4
    CHECK (rd_dsp::SynthVoice::midiToHertz (70) == Catch::Approx (466.1637615181).margin (1e-3));

    // MIDI 0
    CHECK (rd_dsp::SynthVoice::midiToHertz (0) == Catch::Approx (8.1757989156).margin (1e-4));
}

TEST_CASE ("SynthVoice::noteOn activates voice and stores midi note", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice voice (wavetable, adsr);

    // fresh voice inactive, no note
    REQUIRE (voice.isActive() == false);
    REQUIRE (voice.getCurrentActiveNote() == -1);

    voice.noteOn (60, 1.0f);
    CHECK (voice.isActive() == true);
    CHECK (voice.getCurrentActiveNote() == 60);

    // second noteOn overwrites stored note
    voice.noteOn (72, 0.5f);
    CHECK (voice.isActive() == true);
    CHECK (voice.getCurrentActiveNote() == 72);
}

TEST_CASE ("SynthVoice::noteOn sets oscillator frequency from midi note", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice voice (wavetable, adsr);

    voice.noteOn (69, 1.0f); // A4
    CHECK (SynthVoiceTester::oscillatorFrequency (voice) == Catch::Approx (440.0f).margin (1e-3));

    voice.noteOn (60, 1.0f); // middle C
    CHECK (SynthVoiceTester::oscillatorFrequency (voice) == Catch::Approx (261.6255653f).margin (1e-2));

    voice.noteOn (81, 0.5f); // A5
    CHECK (SynthVoiceTester::oscillatorFrequency (voice) == Catch::Approx (880.0f).margin (1e-3));
}

TEST_CASE ("SynthVoice::noteOn starts oscillator, noteOff stops it", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice voice (wavetable, adsr);

    REQUIRE (SynthVoiceTester::oscillatorIsRunning (voice) == false);

    voice.noteOn (60, 1.0f);
    CHECK (SynthVoiceTester::oscillatorIsRunning (voice) == true);

    voice.noteOff (0.0f);
    CHECK (SynthVoiceTester::oscillatorIsRunning (voice) == false);
}

TEST_CASE ("SynthVoice::noteOff deactivates voice and clears midi note", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice voice (wavetable, adsr);

    voice.noteOn (64, 1.0f);
    REQUIRE (voice.isActive() == true);
    REQUIRE (voice.getCurrentActiveNote() == 64);

    voice.noteOff (0.0f);
    CHECK (voice.isActive() == false);
    CHECK (voice.getCurrentActiveNote() == -1);

    // noteOff on already-inactive voice stays inactive
    voice.noteOff (0.0f);
    CHECK (voice.isActive() == false);
    CHECK (voice.getCurrentActiveNote() == -1);
}

TEST_CASE ("Synth::noteOn routes to first free voice", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    synth.noteOn (60, 1.0f);
    CHECK (voices[0].isActive() == true);
    CHECK (voices[0].getCurrentActiveNote() == 60);
    CHECK (voices[1].isActive() == false);
    CHECK (voices[2].isActive() == false);

    synth.noteOn (64, 1.0f);
    CHECK (voices[1].isActive() == true);
    CHECK (voices[1].getCurrentActiveNote() == 64);
    CHECK (voices[2].isActive() == false);

    synth.noteOn (67, 1.0f);
    CHECK (voices[2].isActive() == true);
    CHECK (voices[2].getCurrentActiveNote() == 67);
}

TEST_CASE ("Synth::noteOn with no free voice is a no-op (no stealing yet)", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (2);
    auto& voices = SynthTester::voices (synth);

    synth.noteOn (60, 1.0f);
    synth.noteOn (62, 1.0f);
    REQUIRE (voices[0].getCurrentActiveNote() == 60);
    REQUIRE (voices[1].getCurrentActiveNote() == 62);

    // all voices busy -> steals oldest voice
    synth.noteOn (64, 1.0f);
    CHECK (voices[0].getCurrentActiveNote() == 64); 
    CHECK (voices[1].getCurrentActiveNote() == 62);
}

TEST_CASE ("Synth::noteOff releases the voice holding that midi note", "[Synth]")
{
    rd_dsp::Synth synth;
    setInstantEnvelope (synth);
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    synth.noteOn (60, 1.0f);
    synth.noteOn (64, 1.0f);
    synth.noteOn (67, 1.0f);

    synth.noteOff (64, 0.0f);
    CHECK (voices[0].isActive() == true);
    CHECK (voices[0].getCurrentActiveNote() == 60);
    CHECK (voices[1].isActive() == false);
    CHECK (voices[1].getCurrentActiveNote() == -1);
    CHECK (voices[2].isActive() == true);
    CHECK (voices[2].getCurrentActiveNote() == 67);

    // noteOff for note no voice is holding -> no change
    synth.noteOff (42, 0.0f);
    CHECK (voices[0].isActive() == true);
    CHECK (voices[2].isActive() == true);

    // released voice is reusable
    synth.noteOn (70, 1.0f);
    CHECK (voices[1].isActive() == true);
    CHECK (voices[1].getCurrentActiveNote() == 70);
}

TEST_CASE ("Synth::noteOff on synth with no voices is a no-op", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (0);

    synth.noteOff (60, 0.0f); // must not crash
    SUCCEED();
}

TEST_CASE ("Synth::process matches golden synth sine CSVs across noteOn changes (M69/M76/M81)", "[Synth]")
{
    rd_dsp::Synth synth;
    setInstantEnvelope (synth);
    synth.setNumVoices (1);
    synth.prepare (44100.0, 32);

    auto& voices = SynthTester::voices (synth);
    REQUIRE (voices.size() == 1);
    auto& voice = voices[0];

    struct ProcessBlockCall
    {
        int kMidiNote;
        int kCSV_ReadSize;
        const char* kGoldenCSV;
    };

    const ProcessBlockCall processBlockCalls[] =
    {
        { 69, 100, "GOLDEN_SYNTH_SINE_M69_44100SR.csv" }, // 440 Hz
        { 76,  67, "GOLDEN_SYNTH_SINE_M76_44100SR.csv" }, // ~659.26 Hz
        { 81,  50, "GOLDEN_SYNTH_SINE_M81_44100SR.csv" }, // 880 Hz
    };

    constexpr int    processBlockSize = 32;
    constexpr double margin           = 1e-3;
    constexpr int    amplitudeChannel = 2;

    int previousMidiNote = -1;
    for (const auto& call : processBlockCalls)
    {
        // release prior note (if any) so the same voice is free to retrigger
        if (previousMidiNote >= 0)
            synth.noteOff (previousMidiNote, 0.0f);

        synth.noteOn (call.kMidiNote, 1.0f);

        // align phase with golden CSV origin
        SynthVoiceTester::resetOscillatorPhase (voice);

        rd_dsp::RD_Buffer processBuffer (1, processBlockSize);
        synth.process (processBuffer.getReadArray(), processBuffer.getWriteArray(),
                       1, processBlockSize);

        rd_dsp::RD_Buffer csvBuffer (3, call.kCSV_ReadSize);
        const std::string csvPath =
            std::string (RD_DSP_TESTS_DIR) + "/SYNTH/GOLDEN/OUTPUT/" + call.kGoldenCSV;
        REQUIRE (rd_dsp::BufferFiller::fillFromCSV (csvPath, csvBuffer));

        for (int i = 0; i < processBlockSize; ++i)
        {
            const float expected = csvBuffer.getSample (amplitudeChannel, i);
            CHECK (processBuffer.getSample (0, i) == Catch::Approx (expected).margin (margin));
        }

        previousMidiNote = call.kMidiNote;
    }
}

TEST_CASE ("Synth::loadWavetable replaces wavetable contents in place", "[Synth]")
{
    rd_dsp::Synth synth;

    // before load, default ctor populates basic shapes; just record the count
    auto& wt = SynthTester::wavetable (synth);
    REQUIRE (wt.getNumWaveforms() > 0);

    const std::string tablePath =
        std::string (RD_DSP_TESTS_DIR) + "/WAVEFORM/GOLDEN/WAVETABLES/RMS_PEAK_SCALED/GOLDEN_Wavetable_BasicShapes_8192.csv";

    synth.loadWavetable (tablePath);

    CHECK (wt.getNumWaveforms() == 4);
    CHECK (wt.getWaveformSize() == 8192);
}

TEST_CASE ("Synth::process at varied wave positions matches per-shape golden CSVs", "[Synth]")
{
    rd_dsp::Synth synth;
    setInstantEnvelope (synth);

    // RAW variant wavetable: the generate_golden_synth_sine.py generator reads the same
    // WAVEFORMS/RAW/ per-shape files, so process output matches the regenerated goldens.
    const std::string tablePath =
        std::string (RD_DSP_TESTS_DIR) + "/WAVEFORM/GOLDEN/WAVETABLES/RAW/GOLDEN_Wavetable_BasicShapes_8192.csv";
    synth.loadWavetable (tablePath);

    synth.setNumVoices (1);
    synth.prepare (44100.0, 32);
    synth.noteOn (69, 1.0f); // 440 Hz

    auto& voices = SynthTester::voices (synth);
    REQUIRE (voices.size() == 1);
    auto& voice = voices[0];

    struct WavePosCall
    {
        float kWavePos;
        const char* kGoldenCSV;
        int   kCSV_ReadSize;
    };

    // Basic table mapping (matches WaveFactory test): 0=sine, 0.25=triangle, 0.5=square, 0.75=saw
    const WavePosCall calls[] =
    {
        { 0.00f, "GOLDEN_SYNTH_SINE_M69_44100SR.csv",     100 },
        { 0.25f, "GOLDEN_SYNTH_TRIANGLE_M69_44100SR.csv", 100 },
        { 0.50f, "GOLDEN_SYNTH_SQUARE_M69_44100SR.csv",   100 },
        { 0.75f, "GOLDEN_SYNTH_SAW_M69_44100SR.csv",      100 },
    };

    constexpr int    processBlockSize = 32;
    constexpr double margin           = 1e-3;
    constexpr int    amplitudeChannel = 2;

    for (const auto& call : calls)
    {
        synth.setWavePosition (call.kWavePos);
        SynthVoiceTester::resetOscillatorPhase (voice);

        rd_dsp::RD_Buffer processBuffer (1, processBlockSize);
        synth.process (processBuffer.getReadArray(), processBuffer.getWriteArray(),
                       1, processBlockSize);

        rd_dsp::RD_Buffer csvBuffer (3, call.kCSV_ReadSize);
        const std::string csvPath =
            std::string (RD_DSP_TESTS_DIR) + "/SYNTH/GOLDEN/OUTPUT/" + call.kGoldenCSV;
        REQUIRE (rd_dsp::BufferFiller::fillFromCSV (csvPath, csvBuffer));

        for (int i = 0; i < processBlockSize; ++i)
        {
            const float expected = csvBuffer.getSample (amplitudeChannel, i);
            REQUIRE (processBuffer.getSample (0, i) == Catch::Approx (expected).margin (margin));
        }
    }
}

TEST_CASE ("Synth::prepare propagates to every voice and oscillator", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (3);

    constexpr double kSampleRate = 48000.0;
    constexpr int    kBlockSize  = 256;
    synth.prepare (kSampleRate, kBlockSize);

    auto& voices = SynthTester::voices (synth);
    REQUIRE (voices.size() == 3);

    for (auto& voice : voices)
    {
        CHECK (SynthVoiceTester::sampleRate (voice) == kSampleRate);
        CHECK (SynthVoiceTester::blockSize  (voice) == kBlockSize);

        REQUIRE (SynthVoiceTester::oscillator (voice) != nullptr);
        CHECK (SynthVoiceTester::oscillatorSampleRate (voice) == kSampleRate);
        CHECK (SynthVoiceTester::oscillatorBlockSize  (voice) == kBlockSize);
    }
}

TEST_CASE ("Synth::fillWithBasicShapes resizes the shared wavetable", "[Synth]")
{
    rd_dsp::Synth synth;
    auto& wavetable = SynthTester::wavetable (synth);

    synth.fillWithBasicShapes (2048);

    CHECK (wavetable.getNumWaveforms() == 4);
    CHECK (wavetable.getWaveformSize() == 2048);
}

TEST_CASE ("Synth::allNotesOff releases every active voice", "[Synth]")
{
    rd_dsp::Synth synth;
    setInstantEnvelope (synth);
    synth.setNumVoices (3);
    auto& voices = SynthTester::voices (synth);

    synth.noteOn (60, 1.0f);
    synth.noteOn (64, 1.0f);
    synth.noteOn (67, 1.0f);

    synth.allNotesOff();

    CHECK (voices[0].isActive() == false);
    CHECK (voices[1].isActive() == false);
    CHECK (voices[2].isActive() == false);
}

TEST_CASE ("SynthVoice::process adds its voice onto the existing samples", "[SynthVoice]")
{
    constexpr int   kBlockSize   = 64;
    constexpr float kExisting    = 0.25f;

    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice aloneVoice (wavetable, adsr);
    rd_dsp::SynthVoice summedVoice (wavetable, adsr);
    aloneVoice.prepare (48000.0, kBlockSize);
    summedVoice.prepare (48000.0, kBlockSize);
    aloneVoice.noteOn (69, 1.0f);
    summedVoice.noteOn (69, 1.0f);

    rd_dsp::RD_Buffer aloneBuffer (1, kBlockSize);
    rd_dsp::RD_Buffer summedBuffer (1, kBlockSize);
    aloneBuffer.clear();
    for (int i = 0; i < kBlockSize; ++i)
        summedBuffer.setSample (0, i, kExisting);

    aloneVoice.process (aloneBuffer.getReadArray(), aloneBuffer.getWriteArray(), 1, kBlockSize);
    summedVoice.process (summedBuffer.getReadArray(), summedBuffer.getWriteArray(), 1, kBlockSize);

    float alonePeak = 0.f;
    for (int i = 0; i < kBlockSize; ++i)
    {
        const float aloneSample = aloneBuffer.getSample (0, i);
        const float aloneMagnitude = std::abs (aloneSample);
        alonePeak = std::max (alonePeak, aloneMagnitude);
        CHECK (summedBuffer.getSample (0, i) == Catch::Approx (kExisting + aloneSample).margin (1e-6));
    }

    CHECK (alonePeak > 0.1f);
}

TEST_CASE("Synth::getNumActiveVoices() returns correct number of voices", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices(10);

    constexpr double kSampleRate = 48000.0;
    constexpr int    kBlockSize  = 256;
    synth.prepare (kSampleRate, kBlockSize);

    synth.noteOn (69, 1.0f); // 440 Hz

    // create a fake processBuffer/ call process() to trigger noteOn propogation
    int processBlockSize(32);
    rd_dsp::RD_Buffer processBuffer (1, processBlockSize);
    synth.process (processBuffer.getReadArray(), processBuffer.getWriteArray(), 1, processBlockSize);

    REQUIRE(synth.getNumActiveVoices() == 1);

    synth.noteOn(70, 1.0f);
    REQUIRE(synth.getNumActiveVoices() == 2);
}

TEST_CASE("Synth::getMultiVoiceGainScaleFactor() returns scaled gain based on number of active voices", "[Synth]")
{

    rd_dsp::Synth synth;
    setInstantEnvelope (synth);
    synth.setNumVoices(10);

    constexpr double kSampleRate            = 44000.0;
    constexpr int    kSamplesPer440HzPeriod = 100;
    constexpr int    kOneVoiceBlockSize     = 4 * kSamplesPer440HzPeriod;
    constexpr int    kTwoVoiceBlockSize     = 44000;
    synth.prepare (kSampleRate, kTwoVoiceBlockSize);

    // 1 voice, factor of 1.0
    synth.noteOn (69, 1.0f);
    REQUIRE(synth.getMultiVoiceGainScaleFactor() == 1.f);

    // create a fake processBuffer/ call process() to trigger noteOn propogation
    int processBlockSize(kOneVoiceBlockSize);
    rd_dsp::RD_Buffer processBuffer (1, processBlockSize);
    synth.process (processBuffer.getReadArray(), processBuffer.getWriteArray(), 1, processBlockSize);

    // sine wave at 1.f gain should be this right?
    float expectedSineRMS = 1.f / std::sqrt (2.f);
    REQUIRE(processBuffer.getRMS(0) == Catch::Approx (expectedSineRMS).margin (1e-3));

    synth.noteOn(70, 1.0f);
    rd_dsp::RD_Buffer twoVoiceBuffer (1, kTwoVoiceBlockSize);
    synth.process (twoVoiceBuffer.getReadArray(), twoVoiceBuffer.getWriteArray(), 1, kTwoVoiceBlockSize);
    float expectedTwoVoiceRMS = expectedSineRMS * std::sqrt (2.f) / 2.f;
    REQUIRE(twoVoiceBuffer.getRMS(0) == Catch::Approx(expectedTwoVoiceRMS).margin(1e-2));
    REQUIRE(synth.getMultiVoiceGainScaleFactor() == Catch::Approx (0.5f));
}

TEST_CASE ("SynthVoice::process scales the voice by its envelope level", "[SynthVoice]")
{
    constexpr int    kBlockSize  = 64;
    constexpr double kSampleRate = 64.0;

    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR instantADSR = makeInstantADSR();
    rd_dsp::ADSR attackADSR = makeInstantADSR();
    attackADSR.setAttackSeconds (1.0f);
    rd_dsp::SynthVoice plainVoice (wavetable, instantADSR);
    rd_dsp::SynthVoice envelopedVoice (wavetable, attackADSR);
    plainVoice.prepare (kSampleRate, kBlockSize);
    envelopedVoice.prepare (kSampleRate, kBlockSize);
    plainVoice.noteOn (69, 1.0f);
    envelopedVoice.noteOn (69, 1.0f);

    rd_dsp::RD_Buffer plainBuffer (1, kBlockSize);
    rd_dsp::RD_Buffer envelopedBuffer (1, kBlockSize);
    plainBuffer.clear();
    envelopedBuffer.clear();
    plainVoice.process (plainBuffer.getReadArray(), plainBuffer.getWriteArray(), 1, kBlockSize);
    envelopedVoice.process (envelopedBuffer.getReadArray(), envelopedBuffer.getWriteArray(), 1, kBlockSize);

    float plainPeak = 0.f;
    for (int i = 0; i < kBlockSize; ++i)
    {
        float plainSample = plainBuffer.getSample (0, i);
        float plainMagnitude = std::abs (plainSample);
        plainPeak = std::max (plainPeak, plainMagnitude);
        float envelopeLevel = static_cast<float> (i + 1) / static_cast<float> (kBlockSize);
        float expected = plainSample * envelopeLevel;
        CHECK (envelopedBuffer.getSample (0, i) == Catch::Approx (expected).margin (1e-6));
    }
    CHECK (plainPeak > 0.1f);
}

TEST_CASE ("SynthVoice::noteOff keeps the voice active until the release ends", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    adsr.setReleaseSeconds (1.0f);
    rd_dsp::SynthVoice voice (wavetable, adsr);
    voice.prepare (4.0, 4);
    voice.noteOn (64, 1.0f);
    voice.noteOff (0.0f);

    CHECK (voice.isActive() == true);
    CHECK (voice.getCurrentActiveNote() == -1);

    rd_dsp::RD_Buffer buffer (1, 4);
    buffer.clear();
    voice.process (buffer.getReadArray(), buffer.getWriteArray(), 1, 4);

    CHECK (voice.isActive() == false);
    CHECK (SynthVoiceTester::oscillatorIsRunning (voice) == false);
}

TEST_CASE ("Synth::setNumModulators gives every voice that many modulators", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (3);
    synth.setNumModulators (2);

    std::vector<rd_dsp::SynthVoice>& voices = SynthTester::voices (synth);
    for (rd_dsp::SynthVoice& voice : voices)
    {
        std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
        CHECK (modulators.size() == 2);
    }

    synth.setNumModulators (0);
    for (rd_dsp::SynthVoice& voice : voices)
    {
        std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
        CHECK (modulators.empty());
    }
}

TEST_CASE ("Synth::setModulatorRatio sets that modulator ratio on every voice", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (2);
    synth.setNumModulators (2);
    synth.setModulatorRatio (1, 3.0f);
    synth.setModulatorRatio (5, 7.0f);

    std::vector<rd_dsp::SynthVoice>& voices = SynthTester::voices (synth);
    for (rd_dsp::SynthVoice& voice : voices)
    {
        std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
        CHECK (modulators[0].ratio == 1.0f);
        CHECK (modulators[1].ratio == 3.0f);
    }
}

TEST_CASE ("Synth::setModulatorDepth sets that modulator depth on every voice", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (2);
    synth.setNumModulators (2);
    synth.setModulatorDepth (0, 4.0f);
    synth.setModulatorDepth (-1, 9.0f);

    std::vector<rd_dsp::SynthVoice>& voices = SynthTester::voices (synth);
    for (rd_dsp::SynthVoice& voice : voices)
    {
        std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
        CHECK (modulators[0].depth == 4.0f);
        CHECK (modulators[1].depth == 0.0f);
    }
}

TEST_CASE ("Synth::setNumVoices gives new voices the stored modulator settings", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumModulators (1);
    synth.setModulatorRatio (0, 2.0f);
    synth.setModulatorDepth (0, 4.0f);
    synth.setNumVoices (3);

    std::vector<rd_dsp::SynthVoice>& voices = SynthTester::voices (synth);
    REQUIRE (voices.size() == 3);
    for (rd_dsp::SynthVoice& voice : voices)
    {
        std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
        REQUIRE (modulators.size() == 1);
        CHECK (modulators[0].ratio == 2.0f);
        CHECK (modulators[0].depth == 4.0f);
    }
}

TEST_CASE ("Synth::_applyModulatorSettings copies stored settings onto one voice", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumModulators (2);
    synth.setModulatorDepth (1, 6.0f);
    rd_dsp::ADSR adsr;
    rd_dsp::Wavetable& wavetable = SynthTester::wavetable (synth);
    rd_dsp::SynthVoice voice (wavetable, adsr);

    SynthTester::applyModulatorSettings (synth, voice);

    std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
    REQUIRE (modulators.size() == 2);
    CHECK (modulators[1].depth == 6.0f);
}

TEST_CASE ("SynthVoice::setNumModulators builds modulators reading the voice wavetable", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr;
    rd_dsp::SynthVoice voice (wavetable, adsr);
    std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
    CHECK (modulators.empty());

    voice.setNumModulators (3);

    REQUIRE (modulators.size() == 3);
    for (rd_dsp::FrequencyModulator& modulator : modulators)
    {
        const rd_dsp::Wavetable* modulatorWavetable = SynthVoiceTester::modulatorWavetable (modulator);
        CHECK (modulatorWavetable == &wavetable);
        CHECK (modulator.ratio == 1.0f);
        CHECK (modulator.depth == 0.0f);
    }
}

TEST_CASE ("SynthVoice::setModulatorRatio sets modulator Hz to note Hz times ratio", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr;
    rd_dsp::SynthVoice voice (wavetable, adsr);
    voice.setNumModulators (1);
    voice.noteOn (69, 1.0f);
    voice.setModulatorRatio (0, 2.5f);
    voice.setModulatorRatio (1, 9.0f);

    std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
    const float modulatorFrequency = SynthVoiceTester::modulatorFrequency (modulators[0]);
    CHECK (modulators[0].ratio == 2.5f);
    CHECK (modulatorFrequency == Catch::Approx (1100.0f));
}

TEST_CASE ("SynthVoice::setModulatorDepth stores depth and ignores a bad index", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr;
    rd_dsp::SynthVoice voice (wavetable, adsr);
    voice.setNumModulators (1);
    voice.setModulatorDepth (0, 3.0f);
    voice.setModulatorDepth (-1, 8.0f);

    std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
    CHECK (modulators[0].depth == 3.0f);
}

TEST_CASE ("SynthVoice::noteOn starts each modulator at note Hz times ratio", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr;
    rd_dsp::SynthVoice voice (wavetable, adsr);
    voice.setNumModulators (2);
    voice.setModulatorRatio (0, 0.5f);
    voice.setModulatorRatio (1, 3.0f);
    voice.noteOn (69, 1.0f);

    std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
    const bool firstIsRunning = SynthVoiceTester::modulatorIsRunning (modulators[0]);
    const bool secondIsRunning = SynthVoiceTester::modulatorIsRunning (modulators[1]);
    const float firstFrequency = SynthVoiceTester::modulatorFrequency (modulators[0]);
    const float secondFrequency = SynthVoiceTester::modulatorFrequency (modulators[1]);
    CHECK (firstIsRunning == true);
    CHECK (secondIsRunning == true);
    CHECK (firstFrequency == Catch::Approx (220.0f));
    CHECK (secondFrequency == Catch::Approx (1320.0f));
}

TEST_CASE ("SynthVoice::_processFrequencyModulated offsets carrier by depth times modulator Hz times sample", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice voice (wavetable, adsr);
    voice.prepare (48000.0, 2);
    voice.setNumModulators (1);
    voice.setModulatorRatio (0, 2.0f);
    voice.setModulatorDepth (0, 3.0f);
    voice.noteOn (69, 1.0f);
    SynthVoiceTester::resetOscillatorPhase (voice);
    rd_dsp::RD_Buffer buffer (1, 2);
    buffer.clear();
    voice.process (buffer.getReadArray(), buffer.getWriteArray(), 1, 2);

    const float size = static_cast<float> (wavetable.getWaveformSize());
    const float modulatorIndex = 880.0f * size / 48000.0f;
    const float modulatorSample = wavetable.getSampleAtIndex (modulatorIndex);
    const float secondCarrierFrequency = 440.0f + 3.0f * 880.0f * modulatorSample;
    const float expectedIndex = (440.0f + secondCarrierFrequency) * size / 48000.0f;
    const float carrierIndex = SynthVoiceTester::oscillatorCurrentIndex (voice);
    CHECK (carrierIndex == Catch::Approx (expectedIndex).margin (1e-3f));
}

TEST_CASE ("SynthVoice::_stopOscillatorsWhenEnvelopeOff stops every modulator", "[SynthVoice]")
{
    rd_dsp::Wavetable wavetable;
    rd_dsp::ADSR adsr = makeInstantADSR();
    rd_dsp::SynthVoice voice (wavetable, adsr);
    voice.setNumModulators (2);
    voice.noteOn (60, 1.0f);
    voice.noteOff (0.0f);

    std::vector<rd_dsp::FrequencyModulator>& modulators = SynthVoiceTester::modulators (voice);
    const bool firstIsRunning = SynthVoiceTester::modulatorIsRunning (modulators[0]);
    const bool secondIsRunning = SynthVoiceTester::modulatorIsRunning (modulators[1]);
    CHECK (firstIsRunning == false);
    CHECK (secondIsRunning == false);
}

static float findLargestSecondDifference (const rd_dsp::RD_Buffer& buffer, int startSample, int endSample)
{
    float largest = 0.0f;
    for (int sampleIndex = startSample + 1; sampleIndex < endSample - 1; sampleIndex++)
    {
        const float previous = buffer.getSample (0, sampleIndex - 1);
        const float current = buffer.getSample (0, sampleIndex);
        const float next = buffer.getSample (0, sampleIndex + 1);
        const float bend = next - 2.0f * current + previous;
        const float secondDifference = std::fabs (bend);
        if (secondDifference > largest)
        {
            largest = secondDifference;
        }
    }
    return largest;
}

static float findLoudestMagnitude (const rd_dsp::RD_Buffer& buffer, int startSample, int endSample)
{
    float loudest = 0.0f;
    for (int sampleIndex = startSample; sampleIndex < endSample; sampleIndex++)
    {
        const float sample = buffer.getSample (0, sampleIndex);
        const float magnitude = std::fabs (sample);
        if (magnitude > loudest)
        {
            loudest = magnitude;
        }
    }
    return loudest;
}

static void processInBlocks (rd_dsp::Synth& synth, rd_dsp::RD_Buffer& buffer, int startSample, int endSample)
{
    constexpr int kBlockSize = 512;
    float* channelStart = buffer.getWritePointer (0);
    int blockStart = startSample;
    while (blockStart < endSample)
    {
        int blockLength = endSample - blockStart;
        if (blockLength > kBlockSize)
        {
            blockLength = kBlockSize;
        }
        float* blockPointer = channelStart + blockStart;
        synth.process (&blockPointer, &blockPointer, 1, blockLength);
        blockStart += blockLength;
    }
}

TEST_CASE ("Synth::process ramps gain with no click when a second note starts", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (4);
    synth.prepare (44100.0, 512);
    synth.getADSR().setAttackSeconds (0.5f);
    synth.getADSR().setReleaseSeconds (1.0f);
    rd_dsp::RD_Buffer buffer (1, 44100);
    synth.noteOn (69, 1.0f);
    processInBlocks (synth, buffer, 0, 35280);
    synth.noteOn (72, 1.0f);
    processInBlocks (synth, buffer, 35280, 44100);
    const float steadyLargest = findLargestSecondDifference (buffer, 30000, 35000);
    const float noteOnLargest = findLargestSecondDifference (buffer, 35000, 36000);
    const float twoVoiceLoudest = findLoudestMagnitude (buffer, 36000, 37000);
    CHECK (noteOnLargest < 2.0f * steadyLargest);
    CHECK (twoVoiceLoudest < 0.5f);
}

TEST_CASE ("Synth::process ramps gain with no click when a release ends", "[Synth]")
{
    rd_dsp::Synth synth;
    synth.setNumVoices (4);
    synth.prepare (44100.0, 512);
    synth.getADSR().setReleaseSeconds (0.2f);
    rd_dsp::RD_Buffer buffer (1, 44100);
    synth.noteOn (69, 1.0f);
    synth.noteOn (72, 1.0f);
    processInBlocks (synth, buffer, 0, 22050);
    synth.noteOff (69, 0.0f);
    processInBlocks (synth, buffer, 22050, 44100);
    const float steadyLargest = findLargestSecondDifference (buffer, 36000, 44000);
    const float releaseEndLargest = findLargestSecondDifference (buffer, 30000, 32000);
    const float twoVoiceLoudest = findLoudestMagnitude (buffer, 29000, 30500);
    CHECK (releaseEndLargest < 2.0f * steadyLargest);
    CHECK (twoVoiceLoudest < 0.5f);
}
