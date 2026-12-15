// main.cpp / test_SynthRender.cpp - only callers
// WAV file IO lives here - SOURCE/ stays free of std::ofstream for AUv3 / WASM

#pragma once

#include "RD_BUFFER/RD_Buffer.h"

#include <string>

namespace rd_dsp_standalone
{
// noteOffSeconds below zero - first note never released
// secondMidiNote below zero - no second note at noteOffSeconds
struct SynthRenderSettings
{
    int midiNote = 69;
    int secondMidiNote = -1;
    double noteOffSeconds = -1.0;
    float attackSeconds = 0.01f;
    float releaseSeconds = 0.2f;
    int numVoices = 1;
};

void renderSynthNotes(rd_dsp::RD_Buffer& buffer, double sampleRate, const SynthRenderSettings& settings);
bool writeWavFile(const rd_dsp::RD_Buffer& buffer, int sampleRate, const std::string& path);
}
