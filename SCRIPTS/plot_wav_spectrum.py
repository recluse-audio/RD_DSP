#!/usr/bin/env python3
# Opens matplotlib window - waveform / slope change / spectrogram of Synth render
# SPECTRUM block in .cmd_project/CMD.org - runs it after print_wav_spectrum.py
# Slider change - render_synth_notes_to_wav() reruns BUILD/RD_DSP_Standalone
#    - figure saved to png_path field on every redraw
from __future__ import annotations

import argparse
import functools
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np
from matplotlib.axes import Axes
from matplotlib.figure import Figure
from matplotlib.widgets import Slider

from print_wav_spectrum import read_wav_samples

REPO_DIR = Path(__file__).resolve().parents[1]
STANDALONE_PATH = REPO_DIR / "BUILD" / "RD_DSP_Standalone"
# jump - second difference over JUMP_RATIO times its 99th percentile
JUMP_RATIO = 4.0
SPECTROGRAM_FFT_SIZE = 2048
SPECTROGRAM_OVERLAP = 1792


@dataclass
class RenderSettings:
    midi_note: int
    second_midi_note: int
    seconds: float
    note_off_seconds: float
    attack_seconds: float
    release_seconds: float
    voice_count: int


@dataclass
class SpectrumWindow:
    figure: Figure
    waveform_axes: Axes
    second_difference_axes: Axes
    spectrogram_axes: Axes
    midi_slider: Slider
    attack_slider: Slider
    release_slider: Slider
    voices_slider: Slider
    base_settings: RenderSettings
    wav_path: Path
    png_path: Path


def render_synth_notes_to_wav(settings: RenderSettings, wav_path: Path) -> None:
    command = [
        str(STANDALONE_PATH),
        "--midi", str(settings.midi_note),
        "--second-midi", str(settings.second_midi_note),
        "--seconds", str(settings.seconds),
        "--note-off", str(settings.note_off_seconds),
        "--attack", str(settings.attack_seconds),
        "--release", str(settings.release_seconds),
        "--voices", str(settings.voice_count),
        "--out", str(wav_path),
    ]
    subprocess.run(command, check=True, capture_output=True)


def compute_second_difference(samples: np.ndarray) -> np.ndarray:
    second_difference = np.diff(samples, n=2)
    magnitudes = np.abs(second_difference)
    return magnitudes


def find_sample_jumps(second_difference: np.ndarray) -> np.ndarray:
    reference = np.percentile(second_difference, 99.0)
    if reference <= 0.0:
        no_jumps = np.array([], dtype=int)
        return no_jumps
    threshold = JUMP_RATIO * reference
    above_threshold = second_difference > threshold
    jump_indices = np.flatnonzero(above_threshold)
    return jump_indices


def draw_waveform(axes: Axes, samples: np.ndarray, sample_rate: int, jump_indices: np.ndarray) -> None:
    sample_count = len(samples)
    sample_indices = np.arange(sample_count)
    sample_seconds = sample_indices / sample_rate
    # second difference index i - centered on sample i + 1
    jump_sample_indices = jump_indices + 1
    jump_seconds = jump_sample_indices / sample_rate
    axes.clear()
    axes.plot(sample_seconds, samples, linewidth=0.5)
    axes.vlines(jump_seconds, -1.0, 1.0, colors="red", linewidth=0.8)
    axes.set_ylim(-1.0, 1.0)
    axes.set_ylabel("amplitude")
    axes.set_title("Waveform / blue outline is loudness over time / red line is a click", fontsize=9, loc="left",
                   pad=20)


def draw_note_events(axes: Axes, settings: RenderSettings) -> None:
    release_end_seconds = settings.note_off_seconds + settings.release_seconds
    event_seconds = [0.0, settings.note_off_seconds, release_end_seconds]
    event_labels = [
        f"{settings.midi_note} on",
        f"{settings.midi_note} off / {settings.second_midi_note} on",
        f"{settings.midi_note} release ends",
    ]
    for seconds in event_seconds:
        axes.axvline(seconds, color="gray", linestyle="--", linewidth=0.8)
    axes.axvspan(settings.note_off_seconds, release_end_seconds, color="orange", alpha=0.15)
    event_axis = axes.secondary_xaxis("top")
    event_axis.set_xticks(event_seconds, labels=event_labels, fontsize=8)


def draw_second_difference(axes: Axes, second_difference: np.ndarray, sample_rate: int,
                           jump_indices: np.ndarray) -> None:
    difference_count = len(second_difference)
    difference_indices = np.arange(difference_count)
    center_indices = difference_indices + 1
    center_seconds = center_indices / sample_rate
    jump_sample_indices = jump_indices + 1
    jump_seconds = jump_sample_indices / sample_rate
    jump_values = second_difference[jump_indices]
    axes.clear()
    axes.plot(center_seconds, second_difference, linewidth=0.5)
    axes.plot(jump_seconds, jump_values, "x", color="red")
    axes.set_ylabel("slope change")
    jump_count = len(jump_indices)
    title = f"Click detector / slope change between adjacent samples / spike is a click / {jump_count} clicks found"
    axes.set_title(title, fontsize=9, loc="left")


def draw_spectrogram(axes: Axes, samples: np.ndarray, sample_rate: int) -> None:
    axes.clear()
    axes.specgram(samples, NFFT=SPECTROGRAM_FFT_SIZE, Fs=sample_rate, noverlap=SPECTROGRAM_OVERLAP,
                  scale="dB", cmap="magma")
    axes.set_yscale("symlog", linthresh=100.0)
    axes.set_xlabel("seconds")
    axes.set_ylabel("hertz")
    axes.set_title("Spectrogram / brighter is louder / full-height stripe is a click", fontsize=9, loc="left")


def read_settings_from_sliders(window: SpectrumWindow) -> RenderSettings:
    base = window.base_settings
    midi_note = int(window.midi_slider.val)
    voice_count = int(window.voices_slider.val)
    attack_seconds = float(window.attack_slider.val)
    release_seconds = float(window.release_slider.val)
    settings = RenderSettings(midi_note, base.second_midi_note, base.seconds, base.note_off_seconds,
                              attack_seconds, release_seconds, voice_count)
    return settings


def redraw_spectrum_window(window: SpectrumWindow, slider_value: float) -> None:
    settings = read_settings_from_sliders(window)
    render_synth_notes_to_wav(settings, window.wav_path)
    samples, sample_rate = read_wav_samples(window.wav_path)
    second_difference = compute_second_difference(samples)
    jump_indices = find_sample_jumps(second_difference)
    draw_waveform(window.waveform_axes, samples, sample_rate, jump_indices)
    draw_note_events(window.waveform_axes, settings)
    draw_second_difference(window.second_difference_axes, second_difference, sample_rate, jump_indices)
    draw_spectrogram(window.spectrogram_axes, samples, sample_rate)
    title = (f"MIDI {settings.midi_note} then {settings.second_midi_note} at {settings.note_off_seconds} s"
             f" / attack {settings.attack_seconds:.2f} s / release {settings.release_seconds:.2f} s"
             f" / {settings.voice_count} voices")
    window.figure.suptitle(title)
    window.figure.savefig(window.png_path)
    window.figure.canvas.draw_idle()


def create_spectrum_window(base_settings: RenderSettings, wav_path: Path, png_path: Path) -> SpectrumWindow:
    figure = plt.figure(figsize=(14, 10))
    waveform_axes = figure.add_axes((0.08, 0.74, 0.88, 0.19))
    second_difference_axes = figure.add_axes((0.08, 0.51, 0.88, 0.19), sharex=waveform_axes)
    spectrogram_axes = figure.add_axes((0.08, 0.24, 0.88, 0.23), sharex=waveform_axes)
    midi_axes = figure.add_axes((0.12, 0.14, 0.80, 0.025))
    attack_axes = figure.add_axes((0.12, 0.10, 0.80, 0.025))
    release_axes = figure.add_axes((0.12, 0.06, 0.80, 0.025))
    voices_axes = figure.add_axes((0.12, 0.02, 0.80, 0.025))
    midi_slider = Slider(midi_axes, "MIDI", 0, 127, valinit=base_settings.midi_note, valstep=1)
    attack_slider = Slider(attack_axes, "attack s", 0.0, 2.0, valinit=base_settings.attack_seconds)
    release_slider = Slider(release_axes, "release s", 0.0, 3.0, valinit=base_settings.release_seconds)
    voices_slider = Slider(voices_axes, "voices", 1, 10, valinit=base_settings.voice_count, valstep=1)
    window = SpectrumWindow(figure, waveform_axes, second_difference_axes, spectrogram_axes,
                            midi_slider, attack_slider, release_slider, voices_slider,
                            base_settings, wav_path, png_path)
    return window


def main() -> int:
    parser = argparse.ArgumentParser(description="Plot a Synth render to find clicks and pops")
    parser.add_argument("wav_path", type=Path)
    parser.add_argument("--midi", type=int, default=69)
    parser.add_argument("--second-midi", type=int, default=72)
    parser.add_argument("--seconds", type=float, default=3.0)
    parser.add_argument("--note-off", type=float, default=0.8)
    parser.add_argument("--attack", type=float, default=0.5)
    parser.add_argument("--release", type=float, default=1.0)
    parser.add_argument("--voices", type=int, default=4)
    parser.add_argument("--save", type=Path, default=Path("BUILD/Synth_Spectrum.png"))
    args = parser.parse_args()

    base_settings = RenderSettings(args.midi, args.second_midi, args.seconds, args.note_off,
                                   args.attack, args.release, args.voices)
    window = create_spectrum_window(base_settings, args.wav_path, args.save)
    redraw = functools.partial(redraw_spectrum_window, window)
    redraw(0.0)
    window.midi_slider.on_changed(redraw)
    window.attack_slider.on_changed(redraw)
    window.release_slider.on_changed(redraw)
    window.voices_slider.on_changed(redraw)
    plt.show()
    return 0


if __name__ == "__main__":
    exit_code = main()
    sys.exit(exit_code)
