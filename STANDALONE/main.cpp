// RD_DSP_Standalone - renders one or two Synth notes to WAV file
// SPECTRUM block in .cmd_project/CMD.org - runs it / then print_wav_spectrum.py
// plot_wav_spectrum.py - reruns it on every Slider change

#include "SynthRender.h"

#include <cstdio>
#include <string>

int main(int argc, char* argv[])
{
    rd_dsp_standalone::SynthRenderSettings settings;
    double seconds = 1.0;
    int sampleRate = 44100;
    std::string outPath = "BUILD/Synth_Spectrum.wav";

    for (int argIndex = 1; argIndex + 1 < argc; argIndex += 2)
    {
        const std::string flag = argv[argIndex];
        const std::string value = argv[argIndex + 1];
        if (flag == "--midi")
        {
            settings.midiNote = std::stoi(value);
        }
        else if (flag == "--second-midi")
        {
            settings.secondMidiNote = std::stoi(value);
        }
        else if (flag == "--note-off")
        {
            settings.noteOffSeconds = std::stod(value);
        }
        else if (flag == "--attack")
        {
            settings.attackSeconds = std::stof(value);
        }
        else if (flag == "--release")
        {
            settings.releaseSeconds = std::stof(value);
        }
        else if (flag == "--voices")
        {
            settings.numVoices = std::stoi(value);
        }
        else if (flag == "--seconds")
        {
            seconds = std::stod(value);
        }
        else if (flag == "--sample-rate")
        {
            sampleRate = std::stoi(value);
        }
        else if (flag == "--out")
        {
            outPath = value;
        }
        else
        {
            const char* flagText = flag.c_str();
            std::fprintf(stderr, "unknown flag %s\n", flagText);
            return 2;
        }
    }

    const double totalSamples = seconds * sampleRate;
    const int numSamples = static_cast<int>(totalSamples);
    rd_dsp::RD_Buffer buffer(1, numSamples);
    rd_dsp_standalone::renderSynthNotes(buffer, sampleRate, settings);

    const char* outPathText = outPath.c_str();
    const bool written = rd_dsp_standalone::writeWavFile(buffer, sampleRate, outPath);
    if (!written)
    {
        std::fprintf(stderr, "could not write %s\n", outPathText);
        return 1;
    }
    std::printf("wrote %s\n", outPathText);
    return 0;
}
