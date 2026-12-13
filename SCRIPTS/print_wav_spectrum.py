#!/usr/bin/env python3
# Reads 16-bit PCM WAV file written by RD_DSP_Standalone
# SPECTRUM block in .cmd_project/CMD.org - runs it after RD_DSP_Standalone
from __future__ import annotations

import argparse
import operator
import sys
import wave
from pathlib import Path

import numpy as np


def read_wav_samples(path: Path) -> tuple[np.ndarray, int]:
    path_text = str(path)
    with wave.open(path_text, "rb") as wav_file:
        num_channels = wav_file.getnchannels()
        sample_width = wav_file.getsampwidth()
        sample_rate = wav_file.getframerate()
        num_frames = wav_file.getnframes()
        raw_bytes = wav_file.readframes(num_frames)
    if sample_width != 2:
        raise ValueError(f"{path} is {sample_width * 8}-bit, expected 16-bit PCM")
    interleaved = np.frombuffer(raw_bytes, dtype="<i2")
    frames = interleaved.reshape(-1, num_channels)
    first_channel = frames[:, 0]
    first_channel_floats = first_channel.astype(np.float64)
    samples = first_channel_floats / 32768.0
    return samples, sample_rate


def compute_magnitude_spectrum(samples: np.ndarray, sample_rate: int) -> tuple[np.ndarray, np.ndarray]:
    num_samples = len(samples)
    window = np.hanning(num_samples)
    windowed = samples * window
    spectrum = np.fft.rfft(windowed)
    magnitudes = np.abs(spectrum)
    bin_spacing = 1.0 / sample_rate
    frequencies = np.fft.rfftfreq(num_samples, d=bin_spacing)
    return frequencies, magnitudes


def find_spectrum_peaks(frequencies: np.ndarray, magnitudes: np.ndarray, peak_count: int) -> list[tuple[float, float]]:
    peaks: list[tuple[float, float]] = []
    last_bin = len(magnitudes) - 1
    for bin_index in range(1, last_bin):
        magnitude = float(magnitudes[bin_index])
        previous_magnitude = float(magnitudes[bin_index - 1])
        next_magnitude = float(magnitudes[bin_index + 1])
        if magnitude > previous_magnitude and magnitude >= next_magnitude:
            frequency = float(frequencies[bin_index])
            peaks.append((frequency, magnitude))
    magnitude_of_peak = operator.itemgetter(1)
    peaks.sort(key=magnitude_of_peak, reverse=True)
    return peaks[:peak_count]


def format_spectrum_table(peaks: list[tuple[float, float]]) -> list[str]:
    lines = [f"{'hertz':>10}  {'dB':>8}"]
    if not peaks:
        lines.append("no peaks")
        return lines
    loudest_magnitude = peaks[0][1]
    for frequency, magnitude in peaks:
        ratio = magnitude / loudest_magnitude
        decibels = 20.0 * np.log10(ratio)
        lines.append(f"{frequency:10.1f}  {decibels:8.1f}")
    return lines


def main() -> int:
    parser = argparse.ArgumentParser(description="Print the loudest spectrum peaks of a WAV file")
    parser.add_argument("wav_path", type=Path)
    parser.add_argument("--peaks", type=int, default=10)
    args = parser.parse_args()
    samples, sample_rate = read_wav_samples(args.wav_path)
    frequencies, magnitudes = compute_magnitude_spectrum(samples, sample_rate)
    peaks = find_spectrum_peaks(frequencies, magnitudes, args.peaks)
    lines = format_spectrum_table(peaks)
    for line in lines:
        print(line)
    return 0


if __name__ == "__main__":
    exit_code = main()
    sys.exit(exit_code)
