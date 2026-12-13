import sys
import tempfile
import unittest
import wave
from pathlib import Path

import numpy as np

SCRIPTS_DIR = Path(__file__).resolve().parents[2] / "SCRIPTS"
scripts_path = str(SCRIPTS_DIR)
sys.path.insert(0, scripts_path)

import print_wav_spectrum


class ReadWavSamplesTest(unittest.TestCase):
    def test_read_wav_samples(self):
        pcm_values = np.array([0, 16384, -16384, 32767], dtype="<i2")
        raw_bytes = pcm_values.tobytes()
        with tempfile.TemporaryDirectory() as temp_dir:
            wav_path = Path(temp_dir) / "four_samples.wav"
            wav_path_text = str(wav_path)
            with wave.open(wav_path_text, "wb") as wav_file:
                wav_file.setnchannels(1)
                wav_file.setsampwidth(2)
                wav_file.setframerate(8000)
                wav_file.writeframes(raw_bytes)
            samples, sample_rate = print_wav_spectrum.read_wav_samples(wav_path)
        sample_count = len(samples)
        self.assertEqual(sample_rate, 8000)
        self.assertEqual(sample_count, 4)
        self.assertAlmostEqual(samples[1], 0.5)
        self.assertAlmostEqual(samples[2], -0.5)


class ComputeMagnitudeSpectrumTest(unittest.TestCase):
    def test_compute_magnitude_spectrum(self):
        sample_rate = 8000
        sample_indices = np.arange(sample_rate)
        sample_times = sample_indices / sample_rate
        phases = 2.0 * np.pi * 1000.0 * sample_times
        samples = np.sin(phases)
        frequencies, magnitudes = print_wav_spectrum.compute_magnitude_spectrum(samples, sample_rate)
        loudest_bin = np.argmax(magnitudes)
        self.assertAlmostEqual(frequencies[loudest_bin], 1000.0)


class FindSpectrumPeaksTest(unittest.TestCase):
    def test_find_spectrum_peaks(self):
        frequencies = np.array([0.0, 100.0, 200.0, 300.0, 400.0, 500.0, 600.0])
        magnitudes = np.array([0.0, 5.0, 1.0, 9.0, 2.0, 3.0, 0.0])
        peaks = print_wav_spectrum.find_spectrum_peaks(frequencies, magnitudes, 2)
        self.assertEqual(peaks, [(300.0, 9.0), (100.0, 5.0)])


class FormatSpectrumTableTest(unittest.TestCase):
    def test_format_spectrum_table(self):
        peaks = [(440.0, 10.0), (880.0, 1.0)]
        lines = print_wav_spectrum.format_spectrum_table(peaks)
        expected = [
            "     hertz        dB",
            "     440.0       0.0",
            "     880.0     -20.0",
        ]
        self.assertEqual(lines, expected)
