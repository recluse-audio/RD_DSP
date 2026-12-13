// main.cpp / test_SynthRender.cpp - only callers
// WAV file IO lives here - SOURCE/ stays free of std::ofstream for AUv3 / WASM

#pragma once

#include "RD_BUFFER/RD_Buffer.h"

#include <string>

namespace rd_dsp_standalone
{
void renderSynthNote(rd_dsp::RD_Buffer& buffer, double sampleRate, int midiNote);
bool writeWavFile(const rd_dsp::RD_Buffer& buffer, int sampleRate, const std::string& path);
}
