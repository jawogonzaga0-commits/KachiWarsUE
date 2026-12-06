#!/usr/bin/env python3
"""
PC Worth Rock Battle Anthem — "Medyo Number 1 na PC Store!"
132 BPM, Key of E Minor / G Major, 16 bars (~29.0909s) seamless circular loop.
Features:
  - Double-tracked stereo distorted electric rhythm guitars (palm-muted chugs + open E5/G5/D5/C5 power chords)
  - Driving electric rock bass locked to the kick drum
  - Live-style rock drum kit (punchy kick, cracking snare, 8th-note hi-hats, crash cymbals, tom fills)
  - Soaring overdriven lead guitar stadium hook
  - Energetic double-tracked Filipino rock stadium chant ("PC Worth! Medyo number one na PC Store!")
Output: SourceArt/Audio/Music/SW_BGM_PCWorthRock.wav (44.1 kHz, 16-bit stereo PCM)
"""
import asyncio
import math
import subprocess
import tempfile
from pathlib import Path

import edge_tts
import numpy as np
import soundfile as sf

SR = 44100
OUT_WAV = Path(r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\Audio\Music\SW_BGM_PCWorthRock.wav")
OUT_WAV.parent.mkdir(parents=True, exist_ok=True)


def note_hz(name: str) -> float:
    table = {"C": 0, "C#": 1, "Db": 1, "D": 2, "D#": 3, "Eb": 3, "E": 4,
             "F": 5, "F#": 6, "Gb": 6, "G": 7, "G#": 8, "Ab": 8, "A": 9,
             "A#": 10, "Bb": 10, "B": 11}
    if len(name) >= 3 and name[1] in "#b":
        semi = table[name[:2]]
        octv = int(name[2:])
    else:
        semi = table[name[0]]
        octv = int(name[1:])
    return 440.0 * (2.0 ** (((octv + 1) * 12 + semi - 69) / 12.0))


def fft_filter(x: np.ndarray, lo_hz: float = 0.0, hi_hz: float = 20000.0, sr: int = SR) -> np.ndarray:
    n = x.shape[0]
    freqs = np.fft.rfftfreq(n, 1.0 / sr)
    spec = np.fft.rfft(x, axis=0)
    h = np.ones_like(freqs)
    if hi_hz < sr * 0.48:
        h /= np.sqrt(1.0 + (freqs / max(40.0, hi_hz)) ** 4)
    if lo_hz > 10.0:
        h /= np.sqrt(1.0 + (lo_hz / np.maximum(freqs, 1.0)) ** 4)
    if x.ndim == 2:
        h = h[:, None]
    return np.fft.irfft(spec * h, n=n, axis=0)


def env_exp(n: int, attack_s: float, tau_s: float) -> np.ndarray:
    t = np.arange(n, dtype=np.float64) / SR
    e = np.exp(-t / max(0.004, tau_s))
    a = max(1, min(n, int(attack_s * SR)))
    e[:a] *= np.linspace(0.0, 1.0, a, endpoint=False)
    tail = min(max(16, int(0.012 * SR)), n)
    e[-tail:] *= np.linspace(1.0, 0.0, tail)
    return e


def env_ad(n: int, attack_s: float, release_s: float) -> np.ndarray:
    e = np.ones(n, dtype=np.float64)
    a = max(1, min(n, int(attack_s * SR)))
    r = max(1, min(n, int(release_s * SR)))
    e[:a] = np.linspace(0.0, 1.0, a, endpoint=False)
    e[-r:] *= np.linspace(1.0, 0.0, r)
    return e


def place_add(buf: np.ndarray, start_s: float, clip: np.ndarray, gain: float = 1.0, pan: float = 0.0) -> None:
    idx = int(round(start_s * SR))
    m = clip.shape[0]
    n = buf.shape[0]
    if clip.ndim == 1:
        gl = gain * math.cos((pan + 1.0) * math.pi * 0.25)
        gr = gain * math.sin((pan + 1.0) * math.pi * 0.25)
        c = np.stack([clip * gl, clip * gr], axis=1)
    else:
        c = clip * gain
    pos = (idx + np.arange(m)) % n
    np.add.at(buf, pos, c)


def tube_amp(x: np.ndarray, drive: float = 5.5) -> np.ndarray:
    # Asymmetric tube overdrive + 4x12 guitar cab EQ (85 Hz - 4.4 kHz + 2.4 kHz presence)
    d = x * drive
    sat = np.tanh(d + 0.18 * d * d) / math.tanh(drive)
    cab = fft_filter(sat, 90.0, 4200.0)
    pres = fft_filter(sat, 1600.0, 3600.0) * 0.35
    return cab + pres


def power_chord(root_name: str, dur_s: float, palm_mute: bool = False, detune: float = 0.0) -> np.ndarray:
    n = max(64, int(dur_s * SR))
    t = np.arange(n, dtype=np.float64) / SR
    r = note_hz(root_name) * (1.0 + detune)
    freqs = [r, r * 1.4983, r * 2.0]  # root + fifth + octave
    sig = np.zeros(n, dtype=np.float64)
    for fi, f in enumerate(freqs):
        amp = 0.55 if fi == 0 else (0.42 if fi == 1 else 0.32)
        for h in range(1, 10):
            if f * h < 7500.0:
                sig += amp * (1.0 / (h ** 0.9)) * np.sin(2.0 * math.pi * f * h * t + fi * 0.7)
    if palm_mute:
        e = env_exp(n, 0.002, min(0.085, dur_s * 0.45))
        return fft_filter(tube_amp(sig * e, 4.8), 85.0, 2100.0)
    e = env_ad(n, 0.004, min(0.09, dur_s * 0.25)) * np.exp(-t * 1.15)
    return tube_amp(sig * e, 6.2)


def lead_guitar(note_name: str, dur_s: float) -> np.ndarray:
    n = max(64, int(dur_s * SR))
    t = np.arange(n, dtype=np.float64) / SR
    hz = note_hz(note_name)
    vib = 1.0 + 0.006 * np.sin(2.0 * math.pi * 5.8 * t) * np.minimum(1.0, t / 0.14)
    ph = 2.0 * math.pi * np.cumsum(hz * vib) / SR
    sig = sum((1.0 / (h ** 0.85)) * np.sin(h * ph) for h in range(1, 8))
    e = env_ad(n, 0.008, min(0.10, dur_s * 0.30)) * np.exp(-t * 1.4)
    return fft_filter(tube_amp(sig * e, 5.2), 280.0, 5200.0)


def rock_bass(note_name: str, dur_s: float) -> np.ndarray:
    n = max(64, int(dur_s * SR))
    t = np.arange(n, dtype=np.float64) / SR
    hz = note_hz(note_name)
    sig = (0.72 * np.sin(2 * math.pi * hz * t)
           + 0.36 * np.sin(4 * math.pi * hz * t)
           + 0.16 * np.sin(6 * math.pi * hz * t))
    e = env_exp(n, 0.004, min(0.28, dur_s * 0.85))
    return fft_filter(np.tanh(sig * 1.8) * e, 38.0, 950.0)


def rock_kick(rng: np.random.Generator) -> np.ndarray:
    dur = 0.24
    n = int(dur * SR)
    t = np.arange(n) / SR
    f = 48.0 + 135.0 * np.exp(-t * 36.0)
    ph = 2 * math.pi * np.cumsum(f) / SR
    body = np.sin(ph) * env_exp(n, 0.001, 0.075)
    click = fft_filter(rng.standard_normal(n), 1800.0, 6200.0) * env_exp(n, 0.0005, 0.008) * 0.45
    return np.tanh((body + click) * 1.9)


def rock_snare(rng: np.random.Generator) -> np.ndarray:
    dur = 0.24
    n = int(dur * SR)
    t = np.arange(n) / SR
    tone = np.sin(2 * math.pi * (195.0 - 45.0 * t) * t) * env_exp(n, 0.001, 0.045)
    wires = fft_filter(rng.standard_normal(n), 1100.0, 9800.0) * env_exp(n, 0.001, 0.075)
    return np.tanh((tone * 0.72 + wires * 0.88) * 1.6)


def rock_hat(rng: np.random.Generator, open_hat: bool = False) -> np.ndarray:
    dur = 0.26 if open_hat else 0.07
    n = int(dur * SR)
    nz = fft_filter(rng.standard_normal(n), 5800.0, 14500.0)
    return nz * env_exp(n, 0.001, 0.095 if open_hat else 0.022)


def rock_crash(rng: np.random.Generator) -> np.ndarray:
    dur = 1.45
    n = int(dur * SR)
    nz = fft_filter(rng.standard_normal(n), 3200.0, 13800.0)
    return nz * env_exp(n, 0.004, 0.48)


def rock_tom(hz: float) -> np.ndarray:
    dur = 0.28
    n = int(dur * SR)
    t = np.arange(n) / SR
    f = hz * (1.0 + 0.65 * np.exp(-t * 24.0))
    ph = 2 * math.pi * np.cumsum(f) / SR
    return np.tanh(np.sin(ph) * env_exp(n, 0.002, 0.095) * 1.6)


def circular_reverb(st: np.ndarray, wet: float = 0.20) -> np.ndarray:
    taps = [(0.023, 0.42), (0.041, 0.34), (0.067, 0.26), (0.109, 0.20), (0.173, 0.14)]
    rev = np.zeros_like(st)
    for d_s, g in taps:
        dl = int(d_s * SR)
        dr = int((d_s + 0.005) * SR)
        rev[:, 0] += np.roll(st[:, 0], dl) * g
        rev[:, 1] += np.roll(st[:, 1], dr) * g
    rev = fft_filter(rev, 180.0, 5200.0)
    return st * (1.0 - wet * 0.25) + rev * wet


async def synth_chant(text: str, voice: str, rate: str, pitch: str) -> np.ndarray:
    tmp_mp3 = None
    tmp_wav = None
    try:
        with tempfile.NamedTemporaryFile(suffix=".mp3", delete=False) as f1:
            tmp_mp3 = Path(f1.name)
        with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as f2:
            tmp_wav = Path(f2.name)
        await edge_tts.Communicate(text=text, voice=voice, rate=rate, pitch=pitch).save(str(tmp_mp3))
        af = (
            "highpass=f=120,equalizer=f=2800:t=q:w=1.2:g=4.5,equalizer=f=5200:t=q:w=1.3:g=2.5,"
            "silenceremove=start_periods=1:start_silence=0.01:start_threshold=-40dB,"
            "areverse,silenceremove=start_periods=1:start_silence=0.02:start_threshold=-40dB,areverse,"
            "aecho=0.8:0.75:35|70:0.25|0.14,alimiter=limit=0.92"
        )
        subprocess.run([
            "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
            "-i", str(tmp_mp3), "-ar", str(SR), "-ac", "1", "-c:a", "pcm_s16le",
            "-af", af, str(tmp_wav)
        ], check=True)
        data, _ = sf.read(str(tmp_wav), dtype="float64")
        return data
    finally:
        for p in (tmp_mp3, tmp_wav):
            if p and p.exists():
                try:
                    p.unlink()
                except OSError:
                    pass


async def build_rock_track() -> None:
    rng = np.random.default_rng(13201)
    bpm = 132.0
    beat = 60.0 / bpm
    bar = 4.0 * beat
    bars = 16
    n_tot = int(round(bars * bar * SR))
    buf = np.zeros((n_tot, 2), dtype=np.float64)

    # 16-bar structure:
    # Bars 0-7: Driving Punk/Alt-Rock Verse-Riff (E5 -> G5 -> D5 -> C5 x2)
    # Bars 8-15: Anthemic Stadium Chorus ("PC Worth! Medyo number 1 na PC Store!") (E5 -> C5 -> G5 -> D5 x2)
    chords = [
        ("E2", "E1"), ("G2", "G1"), ("D2", "D1"), ("C2", "C1"),
        ("E2", "E1"), ("G2", "G1"), ("D2", "D1"), ("B1", "B1"),
        ("E2", "E1"), ("C2", "C1"), ("G2", "G1"), ("D2", "D1"),
        ("E2", "E1"), ("C2", "C1"), ("G2", "G1"), ("D2", "D1"),
    ]

    kick = rock_kick(rng)
    snare = rock_snare(rng)
    hat_c = rock_hat(rng, False)
    hat_o = rock_hat(rng, True)
    crash = rock_crash(rng)

    for b_idx, (gtr_root, bass_root) in enumerate(chords):
        t0 = b_idx * bar
        is_chorus = b_idx >= 8

        # ---- DOUBLE-TRACKED STEREO RHYTHM GUITARS ----
        if not is_chorus:
            # Driving 8th-note rock chug pattern: OPEN-mute-mute-OPEN-mute-OPEN-mute-mute
            pattern = [False, True, True, False, True, False, True, True]
            for s, pm in enumerate(pattern):
                st = t0 + s * (beat * 0.5)
                dur = beat * (0.48 if pm else 0.72)
                place_add(buf, st, power_chord(gtr_root, dur, pm, -0.0025), 0.34, -0.78)
                place_add(buf, st + 0.006, power_chord(gtr_root, dur, pm, +0.0028), 0.34, +0.78)
        else:
            # Massive anthemic open stadium chorus chords (beat 0, 1.5, 2.5, 3.5)
            for bt_off, dur_b in [(0.0, 1.45), (1.5, 0.95), (2.5, 0.95), (3.5, 0.52)]:
                st = t0 + bt_off * beat
                place_add(buf, st, power_chord(gtr_root, dur_b * beat, False, -0.003), 0.40, -0.82)
                place_add(buf, st + 0.007, power_chord(gtr_root, dur_b * beat, False, +0.0032), 0.40, +0.82)

        # ---- DRIVING ELECTRIC BASS ----
        for s in range(8):
            acc = 0.52 if s in (0, 3, 6) else 0.36
            place_add(buf, t0 + s * (beat * 0.5), rock_bass(bass_root, beat * 0.48), acc, 0.0)

        # ---- ROCK DRUM KIT ----
        for s in range(8):
            st = t0 + s * (beat * 0.5)
            place_add(buf, st, hat_o if (is_chorus and s % 2 == 0) else hat_c, 0.22 if is_chorus else 0.16, 0.28)
        # Kick on 0, 0.5(chorus), 1.5, 2.5, 3.5(alt)
        kicks = [0.0, 1.5, 2.5] if not is_chorus else [0.0, 0.5, 1.5, 2.5, 3.5]
        for k in kicks:
            place_add(buf, t0 + k * beat, kick, 0.62, 0.0)
        # Cracking snare on beats 1 and 3
        place_add(buf, t0 + 1.0 * beat, snare, 0.58, -0.06)
        place_add(buf, t0 + 3.0 * beat, snare, 0.62, -0.06)
        if b_idx in (0, 4, 8, 12):
            place_add(buf, t0, crash, 0.28, -0.45)
            place_add(buf, t0, crash, 0.24, 0.45)
        # Energetic tom fill at end of bar 7 & bar 15
        if b_idx in (7, 15):
            for ti, (to, thz) in enumerate([(2.75, 155), (3.0, 130), (3.25, 110), (3.5, 92), (3.75, 78)]):
                place_add(buf, t0 + to * beat, rock_tom(thz), 0.50, -0.45 + ti * 0.22)

    # ---- SOARING LEAD GUITAR ANTHEM HOOK ----
    lead_notes = [
        # Bars 0-3 (verse riff hook)
        (0.0, "E5", 0.75), (0.75, "G5", 0.75), (1.5, "A5", 0.5), (2.0, "B5", 1.5),
        (4.0, "G5", 0.75), (4.75, "F#5", 0.75), (5.5, "E5", 0.5), (6.0, "D5", 1.5),
        (8.0, "D5", 0.75), (8.75, "E5", 0.75), (9.5, "F#5", 0.5), (10.0, "A5", 1.5),
        (12.0, "G5", 1.0), (13.0, "F#5", 1.0), (14.0, "E5", 1.8),
        # Bars 8-15 (stadium chorus soaring melody!)
        (32.0, "E5", 1.0), (33.0, "G5", 1.0), (34.0, "B5", 1.5), (35.5, "A5", 0.5),
        (36.0, "G5", 1.5), (37.5, "E5", 0.5), (38.0, "G5", 1.8),
        (40.0, "D5", 1.0), (41.0, "G5", 1.0), (42.0, "B5", 1.5), (43.5, "A5", 0.5),
        (44.0, "A5", 1.5), (45.5, "F#5", 0.5), (46.0, "D5", 1.8),
        (48.0, "E5", 1.0), (49.0, "B5", 1.0), (50.0, "D6", 1.5), (51.5, "B5", 0.5),
        (52.0, "C6", 1.5), (53.5, "B5", 0.5), (54.0, "G5", 1.8),
        (56.0, "B5", 1.0), (57.0, "A5", 1.0), (58.0, "G5", 1.0), (59.0, "F#5", 1.0),
        (60.0, "E5", 3.4),
    ]
    for bt, nt, blen in lead_notes:
        place_add(buf, bt * beat, lead_guitar(nt, blen * beat), 0.30, 0.14)

    # ---- FILIPINO STADIUM ROCK VOCAL CHANTS ("PC Worth! Medyo Number 1 na PC Store!") ----
    c1_f, c1_m, c2_f, c2_m, c3_f = await asyncio.gather(
        synth_chant("PC Worth! Medyo number one na PC Store!", "fil-PH-BlessicaNeural", "+12%", "+8Hz"),
        synth_chant("PC Worth! Medyo number one na PC Store!", "fil-PH-AngeloNeural", "+12%", "-2Hz"),
        synth_chant("Sulit na sulit! Tara na sa laban!", "fil-PH-BlessicaNeural", "+14%", "+10Hz"),
        synth_chant("Rock on, mga bossing!", "fil-PH-AngeloNeural", "+10%", "+0Hz"),
        synth_chant("PC Worth! Medyo number one na PC Store! Let's go!", "fil-PH-BlessicaNeural", "+12%", "+10Hz"),
    )

    # Place energetic stadium chants in Verse 2 (bar 4) & Big Chorus (bars 8, 10, 12, 14)!
    place_add(buf, 4.0 * bar, c1_f, 0.72, -0.18)
    place_add(buf, 4.0 * bar + 0.018, c1_m, 0.56, +0.18)
    place_add(buf, 6.2 * bar, c2_m, 0.58, 0.0)

    place_add(buf, 8.0 * bar, c1_f, 0.80, -0.22)
    place_add(buf, 8.0 * bar + 0.016, c1_m, 0.64, +0.22)
    place_add(buf, 10.25 * bar, c2_f, 0.74, 0.15)
    place_add(buf, 12.0 * bar, c3_f, 0.82, -0.16)
    place_add(buf, 12.0 * bar + 0.018, c1_m, 0.58, +0.20)
    place_add(buf, 14.5 * bar, c2_m, 0.62, 0.0)

    # Master stereo mix + circular arena reverb + warm limiter
    mix = circular_reverb(buf, wet=0.18)
    mix = np.tanh(mix * 1.15)
    mx = float(np.max(np.abs(mix)))
    if mx > 1e-8:
        mix = mix * (0.86 / mx)
    sf.write(str(OUT_WAV), np.clip(mix, -0.99, 0.99), SR, subtype="PCM_16")
    print(f"PCWORTH_ROCK_OK path={OUT_WAV} dur={n_tot/SR:.2f}s peak={np.max(np.abs(mix)):.3f}")


if __name__ == "__main__":
    asyncio.run(build_rock_track())
