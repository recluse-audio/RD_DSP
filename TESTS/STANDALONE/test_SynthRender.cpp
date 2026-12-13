#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "SynthRender.h"
#include "RD_BUFFER/RD_Buffer.h"

#ifndef RD_DSP_TESTS_DIR
#define RD_DSP_TESTS_DIR "."
#endif

TEST_CASE("renderSynthNote renders MIDI 69 at 440 Hz for one second", "[SynthRender]")
{
    constexpr double kSampleRate = 44100.0;
    constexpr int kNumSamples = 44100;
    rd_dsp::RD_Buffer buffer(1, kNumSamples);
    rd_dsp_standalone::renderSynthNote(buffer, kSampleRate, 69);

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
