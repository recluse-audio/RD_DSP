import os
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

os.environ["MPLBACKEND"] = "Agg"
SCRIPTS_DIR = Path(__file__).resolve().parents[2] / "SCRIPTS"
scripts_path = str(SCRIPTS_DIR)
sys.path.insert(0, scripts_path)

import matplotlib.pyplot as plt

import plot_wav_spectrum
from print_wav_spectrum import read_wav_samples

STANDALONE_EXISTS = plot_wav_spectrum.STANDALONE_PATH.exists()


def create_settings() -> plot_wav_spectrum.RenderSettings:
    settings = plot_wav_spectrum.RenderSettings(69, 72, 1.0, 0.3, 0.05, 0.2, 4)
    return settings


class RenderSynthNotesToWavTest(unittest.TestCase):
    @unittest.skipUnless(STANDALONE_EXISTS, "BUILD/RD_DSP_Standalone is not built")
    def test_render_synth_notes_to_wav(self):
        settings = create_settings()
        with tempfile.TemporaryDirectory() as temp_dir:
            wav_path = Path(temp_dir) / "notes.wav"
            plot_wav_spectrum.render_synth_notes_to_wav(settings, wav_path)
            samples, sample_rate = read_wav_samples(wav_path)
        sample_count = len(samples)
        self.assertEqual(sample_rate, 44100)
        self.assertEqual(sample_count, 44100)


class ComputeSecondDifferenceTest(unittest.TestCase):
    def test_compute_second_difference(self):
        samples = np.array([0.0, 1.0, 0.0, 0.0])
        second_difference = plot_wav_spectrum.compute_second_difference(samples)
        values = list(second_difference)
        self.assertEqual(values, [2.0, 1.0])


class FindSampleJumpsTest(unittest.TestCase):
    def test_find_sample_jumps(self):
        second_difference = np.full(1000, 0.01)
        second_difference[500] = 1.0
        jump_indices = plot_wav_spectrum.find_sample_jumps(second_difference)
        silence = np.zeros(1000)
        silent_jump_indices = plot_wav_spectrum.find_sample_jumps(silence)
        jump_list = list(jump_indices)
        silent_jump_count = len(silent_jump_indices)
        self.assertEqual(jump_list, [500])
        self.assertEqual(silent_jump_count, 0)


class DrawWaveformTest(unittest.TestCase):
    def test_draw_waveform(self):
        figure = plt.figure()
        axes = figure.add_subplot()
        samples = np.array([0.0, 0.5, -0.5, 1.0])
        jump_indices = np.array([1])
        plot_wav_spectrum.draw_waveform(axes, samples, 4, jump_indices)
        lines = axes.get_lines()
        x_values = lines[0].get_xdata()
        jump_segments = axes.collections[0].get_segments()
        jump_x = jump_segments[0][0][0]
        self.assertAlmostEqual(x_values[3], 0.75)
        self.assertAlmostEqual(jump_x, 0.5)
        plt.close(figure)


class DrawNoteEventsTest(unittest.TestCase):
    def test_draw_note_events(self):
        figure = plt.figure()
        axes = figure.add_subplot()
        settings = create_settings()
        plot_wav_spectrum.draw_note_events(axes, settings)
        event_axis = axes.child_axes[0]
        tick_labels = event_axis.get_xticklabels()
        label_texts = []
        for text_artist in tick_labels:
            text = text_artist.get_text()
            label_texts.append(text)
        release_span_count = len(axes.patches)
        self.assertEqual(label_texts, ["69 on", "69 off / 72 on", "69 release ends"])
        self.assertEqual(release_span_count, 1)
        plt.close(figure)


class DrawSecondDifferenceTest(unittest.TestCase):
    def test_draw_second_difference(self):
        figure = plt.figure()
        axes = figure.add_subplot()
        second_difference = np.array([0.0, 0.0, 1.0, 0.0])
        jump_indices = np.array([2])
        plot_wav_spectrum.draw_second_difference(axes, second_difference, 4, jump_indices)
        lines = axes.get_lines()
        jump_x_values = lines[1].get_xdata()
        title = axes.get_title(loc="left")
        self.assertAlmostEqual(jump_x_values[0], 0.75)
        self.assertTrue(title.endswith("/ 1 clicks found"))
        plt.close(figure)


class DrawSpectrogramTest(unittest.TestCase):
    def test_draw_spectrogram(self):
        figure = plt.figure()
        axes = figure.add_subplot()
        sample_indices = np.arange(8000)
        sample_times = sample_indices / 8000
        phases = 2.0 * np.pi * 1000.0 * sample_times
        samples = np.sin(phases)
        plot_wav_spectrum.draw_spectrogram(axes, samples, 8000)
        image_count = len(axes.images)
        y_label = axes.get_ylabel()
        self.assertEqual(image_count, 1)
        self.assertEqual(y_label, "hertz")
        plt.close(figure)


class CreateSpectrumWindowTest(unittest.TestCase):
    def test_create_spectrum_window(self):
        settings = create_settings()
        window = plot_wav_spectrum.create_spectrum_window(settings, Path("notes.wav"), Path("notes.png"))
        self.assertEqual(window.midi_slider.val, 69)
        self.assertAlmostEqual(window.attack_slider.val, 0.05)
        self.assertAlmostEqual(window.release_slider.val, 0.2)
        self.assertEqual(window.voices_slider.val, 4)
        plt.close(window.figure)


class ReadSettingsFromSlidersTest(unittest.TestCase):
    def test_read_settings_from_sliders(self):
        settings = create_settings()
        window = plot_wav_spectrum.create_spectrum_window(settings, Path("notes.wav"), Path("notes.png"))
        window.attack_slider.set_val(1.5)
        window.voices_slider.set_val(7)
        slider_settings = plot_wav_spectrum.read_settings_from_sliders(window)
        self.assertAlmostEqual(slider_settings.attack_seconds, 1.5)
        self.assertEqual(slider_settings.voice_count, 7)
        self.assertEqual(slider_settings.second_midi_note, 72)
        plt.close(window.figure)


class RedrawSpectrumWindowTest(unittest.TestCase):
    @unittest.skipUnless(STANDALONE_EXISTS, "BUILD/RD_DSP_Standalone is not built")
    def test_redraw_spectrum_window(self):
        settings = create_settings()
        with tempfile.TemporaryDirectory() as temp_dir:
            wav_path = Path(temp_dir) / "notes.wav"
            png_path = Path(temp_dir) / "notes.png"
            window = plot_wav_spectrum.create_spectrum_window(settings, wav_path, png_path)
            plot_wav_spectrum.redraw_spectrum_window(window, 0.0)
            png_written = png_path.exists()
        jump_title = window.second_difference_axes.get_title(loc="left")
        self.assertTrue(png_written)
        self.assertTrue(jump_title.endswith("/ 0 clicks found"))
        plt.close(window.figure)
