#include "SynthRender.h"

#include "SYNTH/Synth.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <vector>

namespace rd_dsp_standalone
{
static void writeLittleEndianBytes(std::ofstream& file, std::uint32_t value, int numBytes)
{
    for (int byteIndex = 0; byteIndex < numBytes; byteIndex++)
    {
        const std::uint32_t shifted = value >> (8 * byteIndex);
        const char byte = static_cast<char>(shifted & 0xFF);
        file.put(byte);
    }
}

void renderSynthNotes(rd_dsp::RD_Buffer& buffer, double sampleRate, const SynthRenderSettings& settings)
{
    constexpr int kBlockSize = 512;
    rd_dsp::Synth synth;
    synth.setNumVoices(settings.numVoices);
    synth.prepare(sampleRate, kBlockSize);
    rd_dsp::ADSR& adsr = synth.getADSR();
    adsr.setAttackSeconds(settings.attackSeconds);
    adsr.setReleaseSeconds(settings.releaseSeconds);
    synth.noteOn(settings.midiNote, 1.0f);

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    std::vector<float*> blockPointers(numChannels);
    float** blockPointerArray = blockPointers.data();

    int noteOffSample = -1;
    if (settings.noteOffSeconds >= 0.0)
    {
        const double noteOffPosition = settings.noteOffSeconds * sampleRate;
        noteOffSample = static_cast<int>(noteOffPosition);
    }

    int startSample = 0;
    while (startSample < numSamples)
    {
        if (startSample == noteOffSample)
        {
            synth.noteOff(settings.midiNote, 0.0f);
            if (settings.secondMidiNote >= 0)
            {
                synth.noteOn(settings.secondMidiNote, 1.0f);
            }
        }
        int blockLength = numSamples - startSample;
        if (blockLength > kBlockSize)
        {
            blockLength = kBlockSize;
        }
        // block ends at noteOffSample - noteOff() lands on exact sample
        const int blockEnd = startSample + blockLength;
        if (startSample < noteOffSample && blockEnd > noteOffSample)
        {
            blockLength = noteOffSample - startSample;
        }
        for (int channel = 0; channel < numChannels; channel++)
        {
            float* channelStart = buffer.getWritePointer(channel);
            blockPointers[channel] = channelStart + startSample;
        }
        synth.process(blockPointerArray, blockPointerArray, numChannels, blockLength);
        startSample += blockLength;
    }
}

bool writeWavFile(const rd_dsp::RD_Buffer& buffer, int sampleRate, const std::string& path)
{
    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }

    const std::uint32_t numChannels = static_cast<std::uint32_t>(buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    const std::uint32_t bytesPerSample = 2;
    const std::uint32_t blockAlign = numChannels * bytesPerSample;
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(numSamples) * blockAlign;
    const std::uint32_t byteRate = static_cast<std::uint32_t>(sampleRate) * blockAlign;

    file.write("RIFF", 4);
    writeLittleEndianBytes(file, 36 + dataBytes, 4);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    writeLittleEndianBytes(file, 16, 4);
    writeLittleEndianBytes(file, 1, 2);
    writeLittleEndianBytes(file, numChannels, 2);
    writeLittleEndianBytes(file, static_cast<std::uint32_t>(sampleRate), 4);
    writeLittleEndianBytes(file, byteRate, 4);
    writeLittleEndianBytes(file, blockAlign, 2);
    writeLittleEndianBytes(file, 16, 2);
    file.write("data", 4);
    writeLittleEndianBytes(file, dataBytes, 4);

    for (int sampleIndex = 0; sampleIndex < numSamples; sampleIndex++)
    {
        for (int channel = 0; channel < static_cast<int>(numChannels); channel++)
        {
            float sample = buffer.getSample(channel, sampleIndex);
            if (sample > 1.0f)
            {
                sample = 1.0f;
            }
            if (sample < -1.0f)
            {
                sample = -1.0f;
            }
            const float scaled = sample * 32767.0f;
            const long rounded = std::lround(scaled);
            const std::int16_t pcmValue = static_cast<std::int16_t>(rounded);
            const std::uint16_t pcmBits = static_cast<std::uint16_t>(pcmValue);
            writeLittleEndianBytes(file, pcmBits, 2);
        }
    }
    return file.good();
}
}
