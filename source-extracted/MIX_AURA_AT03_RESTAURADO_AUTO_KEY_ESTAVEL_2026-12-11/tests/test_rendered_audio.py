import csv
import os
import struct
import wave
from pathlib import Path

import pytest


SOURCE = os.environ.get("MIXAURA_SOURCE_WAV")
OUTPUT_DIR = Path(os.environ.get("MIXAURA_OUTPUT_DIR", "test_audio/provided_voice"))


def read_pcm(path):
    with wave.open(str(path), "rb") as wav:
        assert wav.getcomptype() == "NONE"
        assert wav.getsampwidth() == 2
        channels = wav.getnchannels()
        frames = wav.getnframes()
        raw = wav.readframes(frames)
        values = struct.unpack("<" + "h" * (frames * channels), raw)
        return {
            "rate": wav.getframerate(),
            "channels": channels,
            "frames": frames,
            "samples": values,
        }


@pytest.fixture(scope="module")
def audio_triplet():
    if not SOURCE:
        pytest.skip("Set MIXAURA_SOURCE_WAV to the preserved original WAV.")
    original_path = Path(SOURCE)
    natural_path = OUTPUT_DIR / "correction_natural_chromatic.wav"
    aggressive_path = OUTPUT_DIR / "correction_aggressive_chromatic.wav"
    for path in (original_path, natural_path, aggressive_path):
        if not path.is_file():
            pytest.skip(f"Required audio file is not available: {path}")
    return read_pcm(original_path), read_pcm(natural_path), read_pcm(aggressive_path)


def test_outputs_keep_source_format_and_duration(audio_triplet):
    original, natural, aggressive = audio_triplet
    for output in (natural, aggressive):
        assert (output["rate"], output["channels"], output["frames"]) == (
            original["rate"],
            original["channels"],
            original["frames"],
        )


def test_outputs_are_finite_unclipped_and_non_silent(audio_triplet):
    _, natural, aggressive = audio_triplet
    for output in (natural, aggressive):
        samples = output["samples"]
        assert samples
        assert all(-32768 <= value <= 32767 for value in samples)
        assert max(abs(value) for value in samples) < 32767
        assert sum(value * value for value in samples) > 0


def test_both_correction_settings_change_the_audio(audio_triplet):
    original, natural, aggressive = audio_triplet
    source = original["samples"]
    for output in (natural, aggressive):
        difference_energy = sum((a - b) ** 2 for a, b in zip(source, output["samples"]))
        assert difference_energy > 0


def test_each_factory_preset_changes_the_processed_recording():
    if not SOURCE:
        pytest.skip("Set MIXAURA_SOURCE_WAV to the preserved original WAV.")
    metrics_path = OUTPUT_DIR / "preset_metrics.csv"
    if not metrics_path.is_file():
        pytest.skip(f"Preset render metrics are not available: {metrics_path}")
    with metrics_path.open(newline="", encoding="utf-8") as metrics_file:
        rows = list(csv.DictReader(metrics_file))
    assert len(rows) == 18
    assert len({row["preset"] for row in rows}) == 18
    assert all(float(row["difference_rms"]) > 1.0e-7 for row in rows)
    assert all(int(row["clipped_samples"]) == 0 for row in rows)

def _window_rms(audio, start_frame, end_frame):
    channels = audio["channels"]
    values = audio["samples"]
    total = 0.0
    count = (end_frame - start_frame) * channels
    for frame in range(start_frame, end_frame):
        base = frame * channels
        for channel in range(channels):
            sample = values[base + channel] / 32768.0
            total += sample * sample
    return (total / max(count, 1)) ** 0.5


def test_natural_real_vocal_has_no_sustained_note_dropouts(audio_triplet):
    original, natural, _ = audio_triplet
    rate = original["rate"]
    window = max(1, int(rate * 0.020))
    step = max(1, int(rate * 0.010))
    frame_count = original["frames"]
    input_levels = []
    output_levels = []
    starts = list(range(0, max(0, frame_count - window), step))
    for start in starts:
        end = min(frame_count, start + window)
        input_levels.append(_window_rms(original, start, end))
        output_levels.append(_window_rms(natural, start, end))

    if len(input_levels) < 5:
        pytest.skip("Voice clip is too short for dropout analysis.")

    active_floor = max(input_levels) * 0.12
    ratios = []
    for index in range(1, len(input_levels) - 1):
        # Only judge windows inside a continuous, clearly audible sung region.
        if (input_levels[index - 1] >= active_floor
                and input_levels[index] >= active_floor
                and input_levels[index + 1] >= active_floor):
            ratios.append(output_levels[index] / max(input_levels[index], 1e-9))

    assert len(ratios) >= 5, "The selected vocal fixture did not contain enough active voice."
    assert min(ratios) > 0.30, (
        f"Natural correction created a severe short-time level collapse: min ratio={min(ratios):.3f}"
    )
