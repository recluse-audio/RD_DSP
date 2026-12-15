#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "SynthRender.h"
#include "RD_BUFFER/RD_Buffer.h"

#ifndef RD_DSP_TESTS_DIR
#define RD_DSP_TESTS_DIR "."
#endif

TEST_CASE("renderSynthNotes renders MIDI 69 at 440 Hz for one second", "[SynthRender]")
{
    constexpr double kSampleRate = 44100.0;
    constexpr int kNumSamples = 44100;
    rd_dsp::RD_Buffer buffer(1, kNumSamples);
    rd_dsp_standalone::SynthRenderSettings settings;
    rd_dsp_standalone::renderSynthNotes(buffer, kSampleRate, settings);

    int risingZeroCrossings = 0;
    for (int sampleIndex = 1; sampleIndex < kNumSamples; sampleIndex++)
    {
        const float previous = buffer.getSample(0, sampleIndex - 1);
        const float current = buffer.getSample(0, sampleIndex);
        if (previous < 0.0f && current >= 0.0f)
        {
            risingZeroCrossings++;
        }
    }
    CHECK(risingZeroCrossings >= 438);
    CHECK(risingZeroCrossings <= 442);
}

static int readLittleEndianInt16(const std::vector<char>& bytes, int offset)
{
    const unsigned char low = static_cast<unsigned char>(bytes[offset]);
    const unsigned char high = static_cast<unsigned char>(bytes[offset + 1]);
    const int combined = low | (high << 8);
    const std::int16_t value = static_cast<std::int16_t>(combined);
    return value;
}

TEST_CASE("writeWavFile writes a 16-bit PCM header and four samples", "[SynthRender]")
{
    rd_dsp::RD_Buffer buffer(1, 4);
    buffer.setSample(0, 0, 0.0f);
    buffer.setSample(0, 1, 0.5f);
    buffer.setSample(0, 2, -0.5f);
    buffer.setSample(0, 3, 1.0f);

    const std::string testsDir = RD_DSP_TESTS_DIR;
    const std::string outPath = testsDir + "/WAVEFORM/OUTPUT/SynthRender_Output.wav";
    const bool written = rd_dsp_standalone::writeWavFile(buffer, 44100, outPath);
    REQUIRE(written);

    std::ifstream file(outPath, std::ios::binary);
    std::vector<char> bytes(52);
    char* byteStart = bytes.data();
    file.read(byteStart, 52);
    const std::streamsize bytesRead = file.gcount();
    REQUIRE(bytesRead == 52);

    const std::string riffTag(byteStart, 4);
    const std::string dataTag(byteStart + 36, 4);
    CHECK(riffTag == "RIFF");
    CHECK(dataTag == "data");
    CHECK(readLittleEndianInt16(bytes, 40) == 8);
    CHECK(readLittleEndianInt16(bytes, 44) == 0);
    CHECK(readLittleEndianInt16(bytes, 46) == 16384);
    CHECK(readLittleEndianInt16(bytes, 48) == -16384);
    CHECK(readLittleEndianInt16(bytes, 50) == 32767);
}

static float findLoudestMagnitude(const rd_dsp::RD_Buffer& buffer, int startSample, int endSample)
{
    float loudest = 0.0f;
    for (int sampleIndex = startSample; sampleIndex < endSample; sampleIndex++)
    {
        const float sample = buffer.getSample(0, sampleIndex);
        const float magnitude = std::fabs(sample);
        if (magnitude > loudest)
        {
            loudest = magnitude;
        }
    }
    return loudest;
}

TEST_CASE("renderSynthNotes releases the first note at noteOffSeconds", "[SynthRender]")
{
    rd_dsp::RD_Buffer buffer(1, 44100);
    rd_dsp_standalone::SynthRenderSettings settings;
    settings.noteOffSeconds = 0.25;
    settings.releaseSeconds = 0.25;
    rd_dsp_standalone::renderSynthNotes(buffer, 44100.0, settings);
    const float loudestBeforeNoteOff = findLoudestMagnitude(buffer, 0, 11025);
    const float loudestAfterRelease = findLoudestMagnitude(buffer, 22050, 44100);
    CHECK(loudestBeforeNoteOff > 0.5f);
    CHECK(loudestAfterRelease == 0.0f);
}

TEST_CASE("renderSynthNotes starts secondMidiNote at noteOffSeconds", "[SynthRender]")
{
    rd_dsp::RD_Buffer buffer(1, 44100);
    rd_dsp_standalone::SynthRenderSettings settings;
    settings.secondMidiNote = 72;
    settings.noteOffSeconds = 0.25;
    settings.releaseSeconds = 0.25;
    settings.numVoices = 4;
    rd_dsp_standalone::renderSynthNotes(buffer, 44100.0, settings);
    const float loudestAfterRelease = findLoudestMagnitude(buffer, 22050, 44100);
    CHECK(loudestAfterRelease > 0.5f);
}
