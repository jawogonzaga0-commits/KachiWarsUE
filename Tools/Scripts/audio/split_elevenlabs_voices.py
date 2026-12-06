#!/usr/bin/env python3
"""
Split & master all 12 ElevenLabs v4 Filipino master MP3 recordings into the exact 103 WAV files
expected by KachiWarsUE:
  - 80 Kachi character voice lines (10 classes x 8 events, Camille - Warm & Conversational, distinct emotions)
  - 23 Filipino Kill & Match Announcer callouts (Luigi - Conversational & Expressive)

Archives raw MP3s into SourceArt/Audio/ElevenLabsRaw/ and writes clean 44.1 kHz 16-bit mono WAVs
into SourceArt/Audio/Voices/<hero>/SW_VO_<hero>_<event>.wav and SourceArt/Audio/Announcer/SW_Ann_<clip>.wav.
"""
import math
import os
import shutil
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

DL_DIR = Path(r"C:\Users\My PC\.gemini\antigravity\brain\100855bc-0653-4ab2-8498-4a7ff0344578\browser_sandbox\downloads")
AUDIO_ROOT = Path(r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\Audio")
RAW_ARCHIVE = AUDIO_ROOT / "ElevenLabsRaw"
RAW_ARCHIVE.mkdir(parents=True, exist_ok=True)

FFMPEG = shutil.which("ffmpeg")
assert FFMPEG, "ffmpeg not found on PATH"

VOICE_EVENTS = ["select", "move", "attack", "skill", "ult", "kill", "death", "respawn"]

HERO_MP3S = [
    ("kachi",     "ElevenLabs_2026-12-05T16_56_33_Camille_-_Warm_Conversational_pvc_s40_sim75_v4.mp3"),
    ("ryuji",     "ElevenLabs_2026-12-05T16_59_09_Camille_-_Warm_Conversational_pvc_s45_sim75_v4.mp3"),
    ("aegis",     "ElevenLabs_2026-12-05T17_02_34_Camille_-_Warm_Conversational_pvc_s55_sim75_v4.mp3"),
    ("seraphina", "ElevenLabs_2026-12-05T17_03_54_Camille_-_Warm_Conversational_pvc_s60_sim75_v4.mp3"),
    ("vex",       "ElevenLabs_2026-12-05T17_05_24_Camille_-_Warm_Conversational_pvc_s38_sim75_v4.mp3"),
    ("nova",      "ElevenLabs_2026-12-05T17_07_44_Camille_-_Warm_Conversational_pvc_s65_sim75_v4.mp3"),
    ("kage",      "ElevenLabs_2026-12-05T17_09_25_Camille_-_Warm_Conversational_pvc_s35_sim75_v4.mp3"),
    ("freya",     "ElevenLabs_2026-12-05T17_11_01_Camille_-_Warm_Conversational_pvc_s58_sim75_v4.mp3"),
    ("ignis",     "ElevenLabs_2026-12-05T17_12_13_Camille_-_Warm_Conversational_pvc_s35_sim75_v4.mp3"),
    ("volt",      "ElevenLabs_2026-12-05T17_13_21_Camille_-_Warm_Conversational_pvc_s32_sim75_v4.mp3"),
]

ANN_BATCH_A = [
    "first_blood", "double_kill", "triple_kill", "quadra_kill", "rampage", "killing_spree",
    "dominating", "mega_kill", "unstoppable", "wicked_sick", "monster_kill", "godlike",
]
ANN_BATCH_B = [
    "beyond_godlike", "ultra_kill", "ownage", "blood_lust", "shutdown",
    "match_start", "boss_spawn", "boss_slain", "runes", "victory", "defeat",
]
ANN_MP3S = [
    ("ann_batch_a", "ElevenLabs_2026-12-05T17_15_31_Luigi_-_Conversational_Expressive_pvc_s38_sim75_v4.mp3", ANN_BATCH_A),
    ("ann_batch_b", "ElevenLabs_2026-12-05T17_16_14_Luigi_-_Conversational_Expressive_pvc_s38_sim75_v4.mp3", ANN_BATCH_B),
]


def decode_mp3_to_samples(mp3_path: Path):
    with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as tf:
        tmp_wav = tf.name
    try:
        subprocess.run(
            [FFMPEG, "-y", "-i", str(mp3_path), "-ac", "1", "-ar", "44100", "-sample_fmt", "s16", tmp_wav],
            check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
        with wave.open(tmp_wav, "rb") as w:
            sr = w.getframerate()
            n = w.getnframes()
            raw = w.readframes(n)
        samples = [s / 32768.0 for s in struct.unpack(f"<{n}h", raw)]
        return samples, sr
    finally:
        if os.path.exists(tmp_wav):
            os.remove(tmp_wav)


def find_exact_splits(samples, sr, expected_count):
    """Find the exact (expected_count - 1) longest internal silence gaps separating utterances."""
    total_sec = len(samples) / sr
    win_sec = 0.02
    win = int(sr * win_sec)
    rms = []
    for i in range(0, len(samples) - win, win):
        chunk = samples[i:i + win]
        rms.append(math.sqrt(sum(x * x for x in chunk) / win))

    # Try silence threshold starting at 0.012, relaxing slightly if needed for noisy breaths
    gaps = []
    for thresh in (0.012, 0.018, 0.025, 0.035):
        cand = []
        st = None
        for idx, r in enumerate(rms):
            if r < thresh:
                if st is None:
                    st = idx
            else:
                if st is not None:
                    t0 = st * win_sec
                    t1 = idx * win_sec
                    dur = t1 - t0
                    if dur >= 0.30 and t0 > 0.35 and t1 < total_sec - 0.35:
                        cand.append((t0, t1, dur))
                    st = None
        if len(cand) >= expected_count - 1:
            gaps = cand
            break

    assert len(gaps) >= expected_count - 1, (
        f"Expected at least {expected_count - 1} internal silence gaps, found only {len(gaps)}: {gaps}"
    )

    # Pick the (expected_count - 1) longest silence gaps, then sort chronologically!
    chosen = sorted(sorted(gaps, key=lambda g: -g[2])[:expected_count - 1], key=lambda g: g[0])
    min_gap = min(g[2] for g in chosen)

    bounds = [0.0] + [(a + b) * 0.5 for a, b, _ in chosen] + [total_sec]
    segments = []
    for i in range(expected_count):
        i0 = int(bounds[i] * sr)
        i1 = int(bounds[i + 1] * sr)
        seg = trim_and_master(samples[i0:i1], sr)
        segments.append(seg)
    return segments, min_gap, len(gaps)


def trim_and_master(seg, sr, target_peak=0.89, target_rms=0.18):
    """Trim leading/trailing silence cleanly, apply gentle broadcast leveling & smooth fade-in/out."""
    win = int(sr * 0.01)
    # Find active speech bounds
    first_act = 0
    last_act = len(seg)
    for i in range(0, len(seg) - win, win):
        r = math.sqrt(sum(x * x for x in seg[i:i + win]) / win)
        if r > 0.010:
            first_act = max(0, i - int(sr * 0.035))
            break
    for i in range(len(seg) - win, 0, -win):
        r = math.sqrt(sum(x * x for x in seg[i:i + win]) / win)
        if r > 0.010:
            last_act = min(len(seg), i + win + int(sr * 0.065))
            break
    if last_act <= first_act + int(sr * 0.15):
        trimmed = list(seg)
    else:
        trimmed = list(seg[first_act:last_act])

    # Soft normalize to broadcast presence (avoid clipping)
    peak = max(abs(x) for x in trimmed) if trimmed else 1e-6
    rms = math.sqrt(sum(x * x for x in trimmed) / max(1, len(trimmed)))
    gain = min(target_peak / max(peak, 1e-5), target_rms / max(rms, 1e-5))
    gain = max(0.75, min(gain, 2.2))

    out = [math.tanh(x * gain * 1.05) / math.tanh(1.05) * 0.94 for x in trimmed]

    # Smooth 12ms fade-in & 24ms fade-out
    fi = min(int(sr * 0.012), len(out) // 4)
    fo = min(int(sr * 0.024), len(out) // 4)
    for i in range(fi):
        out[i] *= 0.5 * (1.0 - math.cos(math.pi * i / max(1, fi)))
    for i in range(fo):
        out[-(i + 1)] *= 0.5 * (1.0 - math.cos(math.pi * i / max(1, fo)))
    return out


def write_wav_mono(path: Path, samples, sr=44100):
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = struct.pack(f"<{len(samples)}h", *[max(-32767, min(32767, int(round(x * 32767.0)))) for x in samples])
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(pcm)


def main():
    total_written = 0
    warnings = 0

    print("=== SPLITTING 10 CAMILLE KACHI CHARACTER EMOTION PACKS (80 LINES) ===")
    for hero, mp3_name in HERO_MP3S:
        src = DL_DIR / mp3_name
        assert src.is_file(), f"Missing ElevenLabs MP3: {src}"
        shutil.copy2(src, RAW_ARCHIVE / f"{hero}_camille_v4.mp3")
        samples, sr = decode_mp3_to_samples(src)
        segs, min_gap, total_gaps = find_exact_splits(samples, sr, len(VOICE_EVENTS))
        durs = [round(len(s) / sr, 2) for s in segs]
        for ev, seg in zip(VOICE_EVENTS, segs):
            out_wav = AUDIO_ROOT / "Voices" / hero / f"SW_VO_{hero}_{ev}.wav"
            write_wav_mono(out_wav, seg, sr)
            total_written += 1
            if len(seg) / sr < 0.65 or len(seg) / sr > 6.5:
                print(f"  WARN {hero}_{ev}: unusual dur={len(seg)/sr:.2f}s")
                warnings += 1
        print(f"  [OK] {hero:9s}: {len(segs)} lines | gaps={total_gaps} (min_gap={min_gap:.2f}s) | durs={durs}")

    print("\n=== SPLITTING 2 LUIGI FILIPINO ANNOUNCER PACKS (23 CALLOUTS) ===")
    for batch_id, mp3_name, clip_names in ANN_MP3S:
        src = DL_DIR / mp3_name
        assert src.is_file(), f"Missing ElevenLabs MP3: {src}"
        shutil.copy2(src, RAW_ARCHIVE / f"{batch_id}_luigi_v4.mp3")
        samples, sr = decode_mp3_to_samples(src)
        segs, min_gap, total_gaps = find_exact_splits(samples, sr, len(clip_names))
        durs = [round(len(s) / sr, 2) for s in segs]
        for clip, seg in zip(clip_names, segs):
            out_wav = AUDIO_ROOT / "Announcer" / f"SW_Ann_{clip}.wav"
            write_wav_mono(out_wav, seg, sr)
            total_written += 1
            if len(seg) / sr < 0.65 or len(seg) / sr > 6.5:
                print(f"  WARN ann_{clip}: unusual dur={len(seg)/sr:.2f}s")
                warnings += 1
        print(f"  [OK] {batch_id:11s}: {len(segs)} callouts | gaps={total_gaps} (min_gap={min_gap:.2f}s) | durs={durs}")

    print(f"\nELEVENLABS_SPLIT_DONE written={total_written} warnings={warnings}")


if __name__ == "__main__":
    main()
