#!/usr/bin/env python3
"""
Kachi Wars UE — Complete Audio Asset Pipeline (131 WAV files, 44.1 kHz 16-bit PCM)
  A. 21 Original Three.js SFX MP3s -> SourceArt/Audio/SFX/SW_Sfx_<id>.wav
  B. 23 Synthesized Three.js WebAudio Combat/UI Cues -> SourceArt/Audio/SFX/SW_Synth_<id>.wav
  C. 17 Original Three.js Announcer MP3s + 6 Filipino Arena Objective Callouts -> SourceArt/Audio/Announcer/SW_Ann_<id>.wav
  D. 4 Seamless Looping Cinematic Orchestral BGM Themes -> SourceArt/Audio/Music/SW_BGM_<Theme>.wav
  E. 60 Authentic Tagalog Character Voice Lines (10 distinct female Filipina Kachi personalities x 6 events)
     -> SourceArt/Audio/Voices/<classId>/SW_VO_<classId>_<event>.wav
"""
import asyncio
import math
import os
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import edge_tts
import numpy as np
import soundfile as sf

SR = 44100
THREE_AUDIO = Path(r"C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets\audio")
OUT_ROOT = Path(r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\Audio")
SFX_DIR = OUT_ROOT / "SFX"
ANN_DIR = OUT_ROOT / "Announcer"
BGM_DIR = OUT_ROOT / "Music"
VO_DIR = OUT_ROOT / "Voices"

for d in (SFX_DIR, ANN_DIR, BGM_DIR, VO_DIR):
    d.mkdir(parents=True, exist_ok=True)


def run_ffmpeg(args: list[str]) -> None:
    cmd = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"] + args
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"ffmpeg failed ({res.returncode}): {' '.join(cmd)}\n{res.stderr}")


def save_pcm16(path: Path, audio: np.ndarray, sr: int = SR, peak: float = 0.90) -> None:
    arr = np.asarray(audio, dtype=np.float64)
    arr = np.nan_to_num(arr, nan=0.0, posinf=0.0, neginf=0.0)
    mx = float(np.max(np.abs(arr))) if arr.size else 0.0
    if mx > 1e-8:
        arr = arr * (peak / mx)
    arr = np.clip(arr, -0.99, 0.99)
    sf.write(str(path), arr, sr, subtype="PCM_16")


# =============================================================================
# DSP HELPERS (PURE NUMPY — FAST & DETERMINISTIC)
# =============================================================================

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
    midi = (octv + 1) * 12 + semi
    return 440.0 * (2.0 ** ((midi - 69) / 12.0))


def env_ad(n: int, attack_s: float, release_s: float, sr: int = SR) -> np.ndarray:
    a = max(1, int(attack_s * sr))
    r = max(1, int(release_s * sr))
    e = np.ones(n, dtype=np.float64)
    a = min(a, n)
    e[:a] = np.linspace(0.0, 1.0, a, endpoint=False)
    r = min(r, n)
    e[-r:] *= np.linspace(1.0, 0.0, r)
    return e


def env_exp(n: int, attack_s: float, tau_s: float, sr: int = SR) -> np.ndarray:
    t = np.arange(n, dtype=np.float64) / sr
    e = np.exp(-t / max(0.005, tau_s))
    a = max(1, min(n, int(attack_s * sr)))
    e[:a] *= np.linspace(0.0, 1.0, a, endpoint=False)
    tail = min(max(16, int(0.015 * sr)), n)
    e[-tail:] *= np.linspace(1.0, 0.0, tail)
    return e


def one_pole_lp(x: np.ndarray, cutoff_hz: float, sr: int = SR) -> np.ndarray:
    # Fast vectorized approximation via FFT brickwall/smooth rolloff (zero Python sample loop!)
    n = x.shape[0]
    freqs = np.fft.rfftfreq(n, 1.0 / sr)
    spec = np.fft.rfft(x, axis=0)
    h = 1.0 / np.sqrt(1.0 + (freqs / max(20.0, cutoff_hz)) ** 4)
    if x.ndim == 2:
        h = h[:, None]
    return np.fft.irfft(spec * h, n=n, axis=0)


def bandpass(x: np.ndarray, lo_hz: float, hi_hz: float, sr: int = SR) -> np.ndarray:
    n = x.shape[0]
    freqs = np.fft.rfftfreq(n, 1.0 / sr)
    spec = np.fft.rfft(x, axis=0)
    lp = 1.0 / np.sqrt(1.0 + (freqs / max(40.0, hi_hz)) ** 4)
    hp = 1.0 / np.sqrt(1.0 + (max(20.0, lo_hz) / np.maximum(freqs, 1.0)) ** 4)
    h = lp * hp
    if x.ndim == 2:
        h = h[:, None]
    return np.fft.irfft(spec * h, n=n, axis=0)


def soft_clip(x: np.ndarray, drive: float = 2.0) -> np.ndarray:
    return np.tanh(x * drive) / math.tanh(drive)


def simple_reverb(sig: np.ndarray, wet: float = 0.28, decay: float = 0.45,
                  circular: bool = False, sr: int = SR) -> np.ndarray:
    """Multi-tap stereo cathedral reverb; circular=True wraps reverb tail seamlessly for BGM loops."""
    if sig.ndim == 1:
        st = np.stack([sig, sig], axis=1)
    else:
        st = sig.copy()
    n = st.shape[0]
    taps_l = [(0.029, 0.45), (0.047, 0.36), (0.073, 0.30), (0.113, 0.24),
              (0.167, 0.19), (0.241, 0.14), (0.337, 0.10), (0.461, 0.07)]
    taps_r = [(0.031, 0.45), (0.053, 0.36), (0.079, 0.30), (0.127, 0.24),
              (0.179, 0.19), (0.257, 0.14), (0.353, 0.10), (0.487, 0.07)]
    rev = np.zeros_like(st)
    for d_s, g in taps_l:
        d = int(d_s * sr)
        gain = g * decay
        if circular:
            rev[:, 0] += np.roll(st[:, 0], d) * gain
        elif d < n:
            rev[d:, 0] += st[:-d, 0] * gain
    for d_s, g in taps_r:
        d = int(d_s * sr)
        gain = g * decay
        if circular:
            rev[:, 1] += np.roll(st[:, 1], d) * gain
        elif d < n:
            rev[d:, 1] += st[:-d, 1] * gain
    rev = one_pole_lp(rev, 3800.0, sr)
    return st * (1.0 - wet * 0.35) + rev * wet


def place_add(buf: np.ndarray, start_s: float, clip: np.ndarray,
              gain: float = 1.0, pan: float = 0.0, circular: bool = False, sr: int = SR) -> None:
    """Mix mono or stereo clip into buf (mono or stereo) with optional circular wraparound."""
    idx = int(round(start_s * sr))
    m = clip.shape[0]
    n = buf.shape[0]
    if buf.ndim == 2:
        if clip.ndim == 1:
            gl = gain * math.cos((pan + 1.0) * math.pi * 0.25)
            gr = gain * math.sin((pan + 1.0) * math.pi * 0.25)
            c = np.stack([clip * gl, clip * gr], axis=1)
        else:
            c = clip * gain
    else:
        c = clip * gain if clip.ndim == 1 else np.mean(clip, axis=1) * gain

    if circular:
        pos = (idx + np.arange(m)) % n
        np.add.at(buf, pos, c)
    else:
        if idx >= n or idx + m <= 0:
            return
        s0 = max(0, idx)
        e0 = min(n, idx + m)
        c0 = s0 - idx
        buf[s0:e0] += c[c0:c0 + (e0 - s0)]


def sweep_sine(dur_s: float, f0: float, f1: float, sr: int = SR) -> np.ndarray:
    n = max(16, int(dur_s * sr))
    t = np.linspace(0.0, dur_s, n, endpoint=False)
    if abs(f1 - f0) < 1e-3 or f0 <= 0 or f1 <= 0:
        phase = 2.0 * math.pi * f0 * t
    else:
        k = (f1 / f0) ** (1.0 / max(1e-4, dur_s))
        phase = 2.0 * math.pi * f0 * (k ** t - 1.0) / math.log(k)
    return np.sin(phase)


def brass_note(hz: float, dur_s: float, bright: float = 1.0, sr: int = SR) -> np.ndarray:
    n = max(32, int(dur_s * sr))
    t = np.arange(n, dtype=np.float64) / sr
    vib = 1.0 + 0.004 * np.sin(2.0 * math.pi * 5.2 * t) * np.minimum(1.0, t / 0.35)
    ph = 2.0 * math.pi * np.cumsum(hz * vib) / sr
    sig = (0.55 * np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.24 * bright * np.sin(3 * ph)
           + 0.14 * bright * np.sin(4 * ph) + 0.08 * bright * np.sin(5 * ph)
           + 0.04 * bright * np.sin(6 * ph))
    env = env_ad(n, min(0.09, dur_s * 0.2), min(0.18, dur_s * 0.35), sr)
    return one_pole_lp(soft_clip(sig * env, 1.45), 2200.0 + 1800.0 * bright, sr)


def string_note(hz: float, dur_s: float, spiccato: bool = False, sr: int = SR) -> np.ndarray:
    n = max(32, int(dur_s * sr))
    t = np.arange(n, dtype=np.float64) / sr
    sig = np.zeros(n, dtype=np.float64)
    for detune in (-0.0045, 0.0, 0.0052):
        f = hz * (1.0 + detune)
        # band-limited sawtooth sum
        for h in range(1, 9):
            if f * h < 7000.0:
                sig += ((-1.0) ** (h + 1)) * (1.0 / h) * np.sin(2.0 * math.pi * f * h * t)
    sig /= 3.0
    if spiccato:
        env = env_exp(n, 0.008, dur_s * 0.42, sr)
        return one_pole_lp(sig * env, 2600.0, sr)
    env = env_ad(n, min(0.28, dur_s * 0.25), min(0.35, dur_s * 0.30), sr)
    return one_pole_lp(sig * env, 1800.0, sr)


def choir_pad(hz_list: list[float], dur_s: float, sr: int = SR) -> np.ndarray:
    n = max(64, int(dur_s * sr))
    t = np.arange(n, dtype=np.float64) / sr
    sig = np.zeros(n, dtype=np.float64)
    for hz in hz_list:
        for det in (-0.006, 0.006):
            vib = 1.0 + 0.003 * np.sin(2.0 * math.pi * 4.7 * t)
            ph = 2.0 * math.pi * np.cumsum(hz * (1.0 + det) * vib) / sr
            sig += (0.55 * np.sin(ph) + 0.25 * np.sin(2 * ph)
                    + 0.12 * np.sin(3 * ph) + 0.05 * np.sin(4 * ph))
    sig /= max(1, len(hz_list) * 2)
    # Warm vocal "Ah/Oo" formant coloration (450-1100 Hz)
    f1 = bandpass(sig, 260.0, 820.0, sr) * 0.85
    f2 = bandpass(sig, 850.0, 1750.0, sr) * 0.35
    env = env_ad(n, min(0.65, dur_s * 0.3), min(0.85, dur_s * 0.35), sr)
    return (f1 + f2) * env


def harp_note(hz: float, dur_s: float = 0.9, sr: int = SR) -> np.ndarray:
    n = max(32, int(dur_s * sr))
    t = np.arange(n, dtype=np.float64) / sr
    sig = (0.65 * np.sin(2 * math.pi * hz * t)
           + 0.25 * np.sin(4 * math.pi * hz * t) * np.exp(-t * 5.0)
           + 0.10 * np.sin(6 * math.pi * hz * t) * np.exp(-t * 9.0))
    return sig * env_exp(n, 0.003, dur_s * 0.36, sr)


def war_drum(rng: np.random.Generator, accent: float = 1.0, low_hz: float = 52.0, sr: int = SR) -> np.ndarray:
    dur_s = 0.42
    n = int(dur_s * sr)
    body = sweep_sine(dur_s, low_hz * 2.6, low_hz, sr) * env_exp(n, 0.002, 0.12, sr)
    slap = bandpass(rng.standard_normal(n), 180.0, 1400.0, sr) * env_exp(n, 0.001, 0.028, sr) * 0.45
    return soft_clip((body + slap) * accent, 1.8)


def cymbal_crash(rng: np.random.Generator, dur_s: float = 1.3, sr: int = SR) -> np.ndarray:
    n = int(dur_s * sr)
    noise = bandpass(rng.standard_normal(n), 3400.0, 13000.0, sr)
    return noise * env_exp(n, 0.005, dur_s * 0.35, sr)


# =============================================================================
# PART A: CONVERT 21 ORIGINAL THREE.JS SFX MP3s
# =============================================================================

ORIGINAL_SFX = [
    "assassin_skill", "attack_1", "energy_beam", "explosion_1", "ice_beam",
    "ice_cracking", "ice_freezing", "knife_blade_hit", "large_explosion",
    "laser_gun", "machine_gun", "magi_sound", "metal_hit", "punch_2",
    "punch_sound", "robot_sound", "shattering_ice", "slash_hit",
    "sword_clash", "sword_hit", "thud_impact",
]


def convert_original_sfx() -> int:
    count = 0
    for name in ORIGINAL_SFX:
        src = THREE_AUDIO / "sfx" / f"{name}.mp3"
        if not src.exists():
            raise FileNotFoundError(f"Missing Three.js SFX: {src}")
        dst = SFX_DIR / f"SW_Sfx_{name}.wav"
        run_ffmpeg([
            "-i", str(src),
            "-ar", str(SR), "-ac", "1", "-c:a", "pcm_s16le",
            "-af", "highpass=f=30,alimiter=limit=0.94",
            str(dst),
        ])
        count += 1
    print(f"[Part A] Converted {count} original Three.js SFX -> {SFX_DIR}")
    return count


# =============================================================================
# PART B: SYNTHESIZE 23 THREE.JS WEBAUDIO COMBAT & UI CUES
# =============================================================================

def synth_cues() -> int:
    rng = np.random.default_rng(20260405)

    def write_cue(name: str, sig: np.ndarray, peak: float = 0.88):
        save_pcm16(SFX_DIR / f"SW_Synth_{name}.wav", sig, SR, peak=peak)

    # 1. ui_click — crisp metallic cyber tick
    n = int(0.065 * SR)
    s = sweep_sine(0.065, 1900, 920) * env_exp(n, 0.001, 0.016)
    s += bandpass(rng.standard_normal(n), 2200, 6500) * env_exp(n, 0.001, 0.008) * 0.35
    write_cue("ui_click", s, 0.72)

    # 2. ui_hover — delicate high-tech whisper tick
    n = int(0.045 * SR)
    s = sweep_sine(0.045, 2400, 2900) * env_exp(n, 0.001, 0.012)
    write_cue("ui_hover", s, 0.55)

    # 3. hero_lock_in — dramatic low brass hit + radiant crystal chime
    buf = np.zeros((int(1.25 * SR), 2))
    place_add(buf, 0.0, war_drum(rng, 1.1, 48.0), 0.9, 0.0)
    place_add(buf, 0.01, brass_note(note_hz("D3"), 0.75, 1.2), 0.55, -0.25)
    place_add(buf, 0.01, brass_note(note_hz("A3"), 0.75, 1.2), 0.50, 0.25)
    place_add(buf, 0.04, harp_note(note_hz("D5"), 0.9), 0.55, -0.3)
    place_add(buf, 0.10, harp_note(note_hz("A5"), 0.9), 0.60, 0.3)
    place_add(buf, 0.16, harp_note(note_hz("D6"), 0.95), 0.55, 0.0)
    write_cue("hero_lock_in", simple_reverb(buf, 0.32, 0.5), 0.90)

    # 4. lobby_join — warm inviting 2-note chime
    buf = np.zeros((int(0.65 * SR), 2))
    place_add(buf, 0.0, harp_note(note_hz("A4"), 0.45), 0.75, -0.2)
    place_add(buf, 0.09, harp_note(note_hz("D5"), 0.50), 0.85, 0.2)
    write_cue("lobby_join", simple_reverb(buf, 0.28, 0.45), 0.82)

    # 5. lobby_chat — subtle crisp notification pop
    buf = np.zeros(int(0.18 * SR))
    place_add(buf, 0.0, sweep_sine(0.06, 980, 1480) * env_exp(int(0.06 * SR), 0.002, 0.018), 0.7)
    place_add(buf, 0.05, sweep_sine(0.08, 1480, 1760) * env_exp(int(0.08 * SR), 0.002, 0.022), 0.55)
    write_cue("lobby_chat", buf, 0.72)

    # 6. shop_buy — crisp gold coin cascade + magical sparkle
    buf = np.zeros((int(0.65 * SR), 2))
    for i, hz in enumerate([2349.3, 2960.0, 3520.0, 4186.0]):
        place_add(buf, i * 0.045, harp_note(hz, 0.38), 0.65, (i - 1.5) * 0.25)
        n2 = int(0.09 * SR)
        t2 = np.arange(n2) / SR
        clink = np.sin(2 * math.pi * hz * t2 + 2.2 * np.sin(2 * math.pi * hz * 1.41 * t2)) * env_exp(n2, 0.001, 0.025)
        place_add(buf, i * 0.045, clink, 0.42, (i - 1.5) * 0.2)
    write_cue("shop_buy", simple_reverb(buf, 0.22, 0.35), 0.86)

    # 7. shop_sell — descending coin jingle
    buf = np.zeros((int(0.55 * SR), 2))
    for i, hz in enumerate([3136.0, 2349.3, 1760.0]):
        place_add(buf, i * 0.055, harp_note(hz, 0.35), 0.72, (1 - i) * 0.25)
    write_cue("shop_sell", simple_reverb(buf, 0.2, 0.35), 0.84)

    # 8. shop_forge — epic anvil strike + legendary harmonic chord
    buf = np.zeros((int(1.35 * SR), 2))
    n_anv = int(0.45 * SR)
    t_anv = np.arange(n_anv) / SR
    anvil = (np.sin(2 * math.pi * 880 * t_anv + 4.0 * np.sin(2 * math.pi * 1245 * t_anv))
             + 0.5 * np.sin(2 * math.pi * 2380 * t_anv)) * env_exp(n_anv, 0.001, 0.14)
    place_add(buf, 0.0, anvil, 0.85, 0.0)
    place_add(buf, 0.0, war_drum(rng, 1.0, 62.0), 0.75, 0.0)
    for i, nt in enumerate(["D4", "F#4", "A4", "D5", "A5"]):
        place_add(buf, 0.08 + i * 0.04, harp_note(note_hz(nt), 0.95), 0.55, (i - 2) * 0.25)
    write_cue("shop_forge", simple_reverb(buf, 0.38, 0.55), 0.92)

    # 9. gold_coin — bright single coin clink
    n = int(0.32 * SR)
    t = np.arange(n) / SR
    s = (np.sin(2 * math.pi * 2637 * t) + 0.45 * np.sin(2 * math.pi * 3951 * t)) * env_exp(n, 0.001, 0.085)
    write_cue("gold_coin", s, 0.80)

    # 10. item_use — arcane activation shimmer
    buf = np.zeros((int(0.60 * SR), 2))
    n_sw = int(0.40 * SR)
    place_add(buf, 0.0, sweep_sine(0.40, 420, 1480) * env_exp(n_sw, 0.015, 0.15), 0.65, 0.0)
    for i, nt in enumerate(["E5", "B5", "E6"]):
        place_add(buf, 0.03 + i * 0.04, harp_note(note_hz(nt), 0.40), 0.50, (i - 1) * 0.35)
    write_cue("item_use", simple_reverb(buf, 0.3, 0.45), 0.85)

    # 11. level_up — heroic ascending fanfare (D minor -> D major glory!)
    buf = np.zeros((int(1.65 * SR), 2))
    place_add(buf, 0.0, war_drum(rng, 0.85, 58.0), 0.65, 0.0)
    for i, nt in enumerate(["D4", "A4", "D5", "F#5", "A5", "D6"]):
        place_add(buf, i * 0.075, harp_note(note_hz(nt), 1.05), 0.58, (i - 2.5) * 0.22)
    place_add(buf, 0.24, brass_note(note_hz("D4"), 1.0, 1.15), 0.48, -0.3)
    place_add(buf, 0.24, brass_note(note_hz("A4"), 1.0, 1.15), 0.45, 0.3)
    write_cue("level_up", simple_reverb(buf, 0.36, 0.55), 0.90)

    # 12. rune_pickup — crystalline harmonic power-up swell
    buf = np.zeros((int(1.15 * SR), 2))
    for i, nt in enumerate(["A4", "E5", "A5", "C#6", "E6"]):
        place_add(buf, i * 0.05, harp_note(note_hz(nt), 0.85), 0.60, (i - 2) * 0.28)
    place_add(buf, 0.0, sweep_sine(0.55, 220, 880) * env_ad(int(0.55 * SR), 0.06, 0.35), 0.42, 0.0)
    write_cue("rune_pickup", simple_reverb(buf, 0.40, 0.58), 0.88)

    # 13. teleport_pad — sci-fi warp whoosh + harmonic lock
    buf = np.zeros((int(0.95 * SR), 2))
    n1 = int(0.55 * SR)
    w = sweep_sine(0.55, 180, 1760) * env_ad(n1, 0.03, 0.35)
    nz = bandpass(rng.standard_normal(n1), 600, 4200) * env_ad(n1, 0.04, 0.30) * 0.35
    place_add(buf, 0.0, w + nz, 0.72, -0.25)
    place_add(buf, 0.14, harp_note(note_hz("A5"), 0.70), 0.55, 0.3)
    place_add(buf, 0.20, harp_note(note_hz("E6"), 0.70), 0.48, -0.3)
    write_cue("teleport_pad", simple_reverb(buf, 0.35, 0.5), 0.88)

    # 14. flash_step — snappy high-velocity phase blink
    n = int(0.32 * SR)
    zip_w = sweep_sine(0.32, 1650, 240) * env_exp(n, 0.002, 0.065)
    air = bandpass(rng.standard_normal(n), 900, 6200) * env_exp(n, 0.002, 0.075) * 0.75
    sub = sweep_sine(0.18, 190, 48) * env_exp(int(0.18 * SR), 0.002, 0.055)
    buf = np.zeros(n)
    place_add(buf, 0.0, zip_w * 0.65 + air, 0.9)
    place_add(buf, 0.0, sub, 0.7)
    write_cue("flash_step", buf, 0.90)

    # 15. recall_cast — spiraling ethereal recall chime
    buf = np.zeros((int(1.45 * SR), 2))
    notes = ["D5", "F5", "A5", "D6", "A5", "F5", "D5", "A5"]
    for i, nt in enumerate(notes):
        place_add(buf, i * 0.11, harp_note(note_hz(nt), 0.65), 0.52, math.sin(i * 0.9) * 0.55)
    place_add(buf, 0.0, choir_pad([note_hz("D4"), note_hz("A4")], 1.35), 0.45, 0.0)
    write_cue("recall_cast", simple_reverb(buf, 0.45, 0.62), 0.85)

    # 16. respawn — triumphant warm rising arrival chord
    buf = np.zeros((int(1.35 * SR), 2))
    place_add(buf, 0.0, choir_pad([note_hz("D4"), note_hz("F#4"), note_hz("A4")], 1.25), 0.65, 0.0)
    for i, nt in enumerate(["D5", "F#5", "A5", "D6"]):
        place_add(buf, 0.06 + i * 0.07, harp_note(note_hz(nt), 0.95), 0.55, (i - 1.5) * 0.25)
    write_cue("respawn", simple_reverb(buf, 0.42, 0.6), 0.88)

    # 17. hero_death — deep dramatic sub-drop + dark metallic cathedral toll
    buf = np.zeros((int(1.35 * SR), 2))
    n_sub = int(0.65 * SR)
    sub = soft_clip(sweep_sine(0.65, 130, 28) * env_exp(n_sub, 0.004, 0.22), 2.2)
    n_bell = int(1.25 * SR)
    tb = np.arange(n_bell) / SR
    bell = (np.sin(2 * math.pi * 146.83 * tb) + 0.55 * np.sin(2 * math.pi * 220.0 * tb)
            + 0.3 * np.sin(2 * math.pi * 311.13 * tb)) * env_exp(n_bell, 0.004, 0.42)
    place_add(buf, 0.0, sub, 0.95, 0.0)
    place_add(buf, 0.02, bell, 0.65, 0.0)
    write_cue("hero_death", simple_reverb(buf, 0.42, 0.6), 0.90)

    # 18. crit_flash — sharp FM steel glint + punchy sub hit
    n = int(0.28 * SR)
    t = np.arange(n) / SR
    fm = np.sin(2 * math.pi * 1680 * t + 3.2 * np.exp(-t * 14) * np.sin(2 * math.pi * 2680 * t)) * env_exp(n, 0.001, 0.07)
    sub = sweep_sine(0.20, 160, 34) * env_exp(int(0.20 * SR), 0.002, 0.065)
    buf = np.zeros(n)
    place_add(buf, 0.0, fm, 0.68)
    place_add(buf, 0.0, soft_clip(sub, 2.4), 0.85)
    write_cue("crit_flash", buf, 0.90)

    # 19. dodge_whoosh — light airy evasion zip
    n = int(0.22 * SR)
    nz = bandpass(rng.standard_normal(n), 700, 3600) * env_ad(n, 0.02, 0.14)
    wh = sweep_sine(0.22, 620, 1280) * env_exp(n, 0.01, 0.06) * 0.25
    write_cue("dodge_whoosh", nz + wh, 0.76)

    # 20. match_start_horn — Frozen Throne low warhorn D2 + A2 + D3 + war drums
    buf = np.zeros((int(2.6 * SR), 2))
    place_add(buf, 0.0, war_drum(rng, 1.2, 46.0), 0.9, -0.15)
    place_add(buf, 0.22, war_drum(rng, 1.0, 50.0), 0.8, 0.15)
    place_add(buf, 0.06, brass_note(note_hz("D2"), 2.3, 1.1), 0.85, 0.0)
    place_add(buf, 0.08, brass_note(note_hz("A2"), 2.25, 1.2), 0.65, -0.3)
    place_add(buf, 0.10, brass_note(note_hz("D3"), 2.2, 1.35), 0.55, 0.3)
    place_add(buf, 0.08, cymbal_crash(rng, 1.8), 0.32, 0.0)
    write_cue("match_start_horn", simple_reverb(buf, 0.45, 0.65), 0.92)

    # 21. boss_roar — monstrous resonant sub-growl + distorted roar
    buf = np.zeros((int(2.1 * SR), 2))
    nr = int(1.9 * SR)
    tr = np.arange(nr) / SR
    f_roar = 92.0 - 44.0 * (tr / 1.9) + 12.0 * np.sin(2 * math.pi * 19.0 * tr)
    ph = 2 * math.pi * np.cumsum(f_roar) / SR
    growl = soft_clip(np.sin(ph) + 0.6 * np.sin(2 * ph) + 0.4 * np.sin(3 * ph), 4.0)
    grit = bandpass(rng.standard_normal(nr), 140, 1450) * 0.7
    env = env_ad(nr, 0.12, 0.95)
    place_add(buf, 0.0, (growl * 0.75 + grit * 0.45) * env, 0.95, 0.0)
    place_add(buf, 0.0, war_drum(rng, 1.3, 40.0), 0.85, 0.0)
    write_cue("boss_roar", simple_reverb(buf, 0.45, 0.65), 0.92)

    # 22. victory_fanfare — triumphant heroic D-major orchestral brass + cymbal + harp cadence
    buf = np.zeros((int(3.6 * SR), 2))
    # Pickup D4 -> A4 -> D5!
    prog = [(0.0, "D4", 0.30), (0.30, "F#4", 0.30), (0.60, "A4", 0.38), (0.98, "D5", 2.3)]
    for st, nt, dur in prog:
        place_add(buf, st, brass_note(note_hz(nt), dur, 1.35), 0.70, 0.0)
    place_add(buf, 0.98, brass_note(note_hz("D3"), 2.3, 1.1), 0.65, -0.35)
    place_add(buf, 0.98, brass_note(note_hz("A3"), 2.3, 1.15), 0.55, 0.35)
    place_add(buf, 0.98, brass_note(note_hz("F#4"), 2.3, 1.25), 0.50, -0.15)
    place_add(buf, 0.98, choir_pad([note_hz("D4"), note_hz("F#4"), note_hz("A4"), note_hz("D5")], 2.4), 0.55, 0.0)
    place_add(buf, 0.98, war_drum(rng, 1.2, 52.0), 0.85, 0.0)
    place_add(buf, 0.98, cymbal_crash(rng, 2.2), 0.38, 0.0)
    for i, nt in enumerate(["D5", "F#5", "A5", "D6"]):
        place_add(buf, 1.02 + i * 0.08, harp_note(note_hz(nt), 1.5), 0.48, (i - 1.5) * 0.3)
    write_cue("victory_fanfare", simple_reverb(buf, 0.45, 0.65), 0.92)

    # 23. defeat_stinger — somber descending D-minor low brass & dark bell
    buf = np.zeros((int(3.2 * SR), 2))
    for st, nt, dur in [(0.0, "A3", 0.55), (0.55, "F3", 0.55), (1.10, "E3", 0.55), (1.65, "D3", 1.45)]:
        place_add(buf, st, brass_note(note_hz(nt), dur, 0.72), 0.65, 0.0)
    place_add(buf, 1.65, brass_note(note_hz("D2"), 1.45, 0.65), 0.80, -0.2)
    place_add(buf, 1.65, string_note(note_hz("F3"), 1.45, False), 0.45, 0.25)
    place_add(buf, 0.0, war_drum(rng, 0.9, 44.0), 0.70, 0.0)
    place_add(buf, 1.65, war_drum(rng, 1.1, 40.0), 0.85, 0.0)
    write_cue("defeat_stinger", simple_reverb(buf, 0.48, 0.68), 0.90)

    print(f"[Part B] Synthesized 23 Three.js WebAudio cues -> {SFX_DIR}")
    return 23


# =============================================================================
# PART C: 17 ORIGINAL THREE.JS ANNOUNCER MP3s + 6 FILIPINO ARENA CALLOUTS
# =============================================================================

ORIGINAL_ANNOUNCER = [
    "beyond_godlike", "blood_lust", "dominating", "double_kill", "first_blood",
    "godlike", "killing_spree", "mega_kill", "monster_kill", "ownage",
    "quadra_kill", "rampage", "shutdown", "triple_kill", "ultra_kill",
    "unstoppable", "wicked_sick",
]

FILIPINO_ANNOUNCER_LINES = {
    "match_start": "PC Worth Kachi Wars! Magsimula na ang laban, mga bossing!",
    "boss_spawn": "Babala, bossing! Nagising na ang World Boss sa arena!",
    "boss_slain": "Sulit na sulit! Napatumba na ang World Boss!",
    "runes": "Flash sale sa arena! Lumitaw na ang Power Runes!",
    "victory": "Tagumpay! Panalo ang inyong koponan, GG mga bossing!",
    "defeat": "Ay, blue screen! Natalo ang koponan, bawi sa next game!",
}


def convert_original_announcer() -> int:
    count = 0
    for name in ORIGINAL_ANNOUNCER:
        src = THREE_AUDIO / "announcer" / f"{name}.mp3"
        if not src.exists():
            raise FileNotFoundError(f"Missing Three.js announcer: {src}")
        dst = ANN_DIR / f"SW_Ann_{name}.wav"
        run_ffmpeg([
            "-i", str(src),
            "-ar", str(SR), "-ac", "1", "-c:a", "pcm_s16le",
            "-af", "highpass=f=50,alimiter=limit=0.95",
            str(dst),
        ])
        count += 1
    print(f"[Part C1] Converted {count} original Three.js announcer clips -> {ANN_DIR}")
    return count


# =============================================================================
# PART D: 4 SEAMLESS LOOPING CINEMATIC ORCHESTRAL BGM THEMES (cinematicMusic.js)
# =============================================================================

def render_bgm_themes() -> int:
    rng = np.random.default_rng(77742)

    # 1. SW_BGM_Menu — Citadel of the Frozen Crown (74 BPM, D Minor, 8 bars)
    bpm = 74.0
    beat = 60.0 / bpm
    bar = 4.0 * beat
    n_tot = int(round(8.0 * bar * SR))
    buf = np.zeros((n_tot, 2), dtype=np.float64)
    chords = [
        ("D2", ["D3", "A3", "F4"]), ("D2", ["D3", "A3", "E4"]),
        ("Bb1", ["Bb2", "F3", "D4"]), ("C2", ["C3", "G3", "E4"]),
        ("D2", ["D3", "A3", "F4"]), ("G2", ["G3", "D4", "Bb4"]),
        ("Bb1", ["Bb2", "F3", "D4"]), ("A1", ["A2", "E3", "C#4"]),
    ]
    horn_melody = [
        (0.0, "D4", 2.0), (2.0, "F4", 1.0), (3.0, "A4", 2.5), (6.0, "G4", 1.5),
        (8.0, "F4", 2.0), (10.0, "E4", 1.5), (12.0, "C4", 2.0), (14.0, "E4", 1.5),
        (16.0, "D4", 2.0), (18.0, "A4", 2.0), (20.0, "Bb4", 2.5), (23.0, "A4", 1.0),
        (24.0, "F4", 2.0), (26.0, "G4", 1.5), (28.0, "E4", 3.2),
    ]
    for b_idx, (bass, pad) in enumerate(chords):
        t0 = b_idx * bar
        place_add(buf, t0, string_note(note_hz(bass), bar * 1.05, False), 0.36, -0.15, circular=True)
        place_add(buf, t0, choir_pad([note_hz(x) for x in pad], bar * 1.08), 0.34, 0.1, circular=True)
        # Frost harp arpeggios
        arp = pad + [pad[0][:-1] + str(int(pad[0][-1]) + 1)]
        for s in range(8):
            place_add(buf, t0 + s * (beat * 0.5), harp_note(note_hz(arp[s % len(arp)]), 1.1),
                      0.14, -0.45 + 0.9 * (s / 7.0), circular=True)
        # Distant war-drum heartbeat
        place_add(buf, t0, war_drum(rng, 0.65, 44.0), 0.28, -0.2, circular=True)
        place_add(buf, t0 + beat * 0.75, war_drum(rng, 0.42, 48.0), 0.22, 0.2, circular=True)
    for bt, nt, blen in horn_melody:
        place_add(buf, bt * beat, brass_note(note_hz(nt), blen * beat, 0.92), 0.32, 0.08, circular=True)
    save_pcm16(BGM_DIR / "SW_BGM_Menu.wav", simple_reverb(buf, 0.44, 0.62, circular=True), SR, peak=0.78)

    # 2. SW_BGM_Day — March of the Coliseum (108 BPM, D Minor, 8 bars)
    bpm = 108.0
    beat = 60.0 / bpm
    bar = 4.0 * beat
    n_tot = int(round(8.0 * bar * SR))
    buf = np.zeros((n_tot, 2), dtype=np.float64)
    day_roots = ["D2", "D2", "Bb1", "C2", "D2", "F2", "G2", "A1"]
    ostinato = ["D3", "D3", "A3", "D3", "F3", "D3", "A3", "G3"]
    horn_call = [
        (0.0, "D4", 1.5), (1.5, "F4", 0.5), (2.0, "A4", 1.5), (3.5, "G4", 0.5),
        (4.0, "F4", 1.5), (5.5, "E4", 0.5), (6.0, "D4", 1.8),
        (8.0, "Bb4", 1.5), (9.5, "A4", 0.5), (10.0, "G4", 1.5), (11.5, "F4", 0.5),
        (12.0, "G4", 1.5), (13.5, "A4", 0.5), (14.0, "E4", 1.8),
        (16.0, "D4", 1.0), (17.0, "F4", 1.0), (18.0, "A4", 1.5), (19.5, "C5", 0.5),
        (20.0, "A4", 1.5), (21.5, "G4", 0.5), (22.0, "F4", 1.8),
        (24.0, "G4", 1.5), (25.5, "Bb4", 0.5), (26.0, "A4", 1.5), (27.5, "G4", 0.5),
        (28.0, "E4", 1.5), (29.5, "C#4", 0.5), (30.0, "A4", 1.8),
    ]
    for b_idx, root in enumerate(day_roots):
        t0 = b_idx * bar
        place_add(buf, t0, string_note(note_hz(root), bar * 1.04, False), 0.34, -0.25, circular=True)
        # Driving 1/8 spiccato cello ostinato
        for s in range(8):
            acc = 0.30 if s in (0, 3, 6) else 0.19
            place_add(buf, t0 + s * (beat * 0.5),
                      string_note(note_hz(ostinato[s]), beat * 0.44, spiccato=True),
                      acc, -0.35 if s % 2 == 0 else 0.35, circular=True)
        # Martial war drums & timpani
        for bt_i, acc in [(0.0, 1.0), (1.0, 0.55), (2.0, 0.85), (2.5, 0.5), (3.0, 0.72), (3.5, 0.65)]:
            place_add(buf, t0 + bt_i * beat, war_drum(rng, acc, 50.0 if bt_i in (0.0, 2.0) else 66.0),
                      0.34 * acc, -0.25 if bt_i < 2.0 else 0.25, circular=True)
        place_add(buf, t0, harp_note(note_hz(root[:-1] + "4"), 0.85), 0.16, 0.4, circular=True)
        if b_idx in (0, 4):
            place_add(buf, t0, cymbal_crash(rng, 1.2), 0.12, 0.0, circular=True)
    for bt, nt, blen in horn_call:
        place_add(buf, bt * beat, brass_note(note_hz(nt), blen * beat, 1.15), 0.32, 0.12, circular=True)
    save_pcm16(BGM_DIR / "SW_BGM_Day.wav", simple_reverb(buf, 0.34, 0.52, circular=True), SR, peak=0.80)

    # 3. SW_BGM_Night — Eclipse of the Frozen Wastes (98 BPM, C# Minor, 8 bars)
    bpm = 98.0
    beat = 60.0 / bpm
    bar = 4.0 * beat
    n_tot = int(round(8.0 * bar * SR))
    buf = np.zeros((n_tot, 2), dtype=np.float64)
    night_chords = [
        ("C#2", ["C#3", "G#3", "E4"]), ("C#2", ["C#3", "G3", "E4"]),
        ("A1", ["A2", "E3", "C#4"]), ("B1", ["B2", "F#3", "D#4"]),
        ("C#2", ["C#3", "G#3", "E4"]), ("F#2", ["F#3", "C#4", "A4"]),
        ("G#1", ["G#2", "D#3", "B3"]), ("G#1", ["G#2", "D#3", "C4"]),
    ]
    celesta = [
        (0.5, "G#5"), (1.5, "E5"), (2.5, "G5"), (3.5, "C#5"),
        (4.5, "G#5"), (5.5, "A5"), (6.5, "G#5"), (7.5, "E5"),
        (8.5, "E5"), (9.5, "C#5"), (10.5, "G5"), (11.5, "E5"),
        (12.5, "F#5"), (13.5, "D#5"), (14.5, "B4"), (15.5, "D#5"),
        (16.5, "G#5"), (17.5, "E5"), (18.5, "B5"), (19.5, "G#5"),
        (20.5, "A5"), (21.5, "F#5"), (22.5, "C#6"), (23.5, "A5"),
        (24.5, "G#5"), (25.5, "D#5"), (26.5, "G5"), (27.5, "D#5"),
        (28.5, "C5"), (29.5, "D#5"), (30.5, "G#5"),
    ]
    for b_idx, (bass, pad) in enumerate(night_chords):
        t0 = b_idx * bar
        place_add(buf, t0, string_note(note_hz(bass), bar * 1.06, False), 0.34, -0.2, circular=True)
        place_add(buf, t0, choir_pad([note_hz(x) for x in pad], bar * 1.12), 0.40, 0.15, circular=True)
        # Hushed tribal tom pulse
        for bt_i, acc in [(0.0, 0.72), (1.5, 0.45), (2.5, 0.55), (3.25, 0.42)]:
            place_add(buf, t0 + bt_i * beat, war_drum(rng, acc, 54.0), 0.24 * acc,
                      -0.3 if bt_i < 2.0 else 0.3, circular=True)
    for bt, nt in celesta:
        place_add(buf, bt * beat, harp_note(note_hz(nt), 1.05), 0.20, math.sin(bt) * 0.55, circular=True)
    save_pcm16(BGM_DIR / "SW_BGM_Night.wav", simple_reverb(buf, 0.48, 0.66, circular=True), SR, peak=0.76)

    # 4. SW_BGM_Intense — Clash of Legends (128 BPM, D Minor / Phrygian, 8 bars)
    bpm = 128.0
    beat = 60.0 / bpm
    bar = 4.0 * beat
    n_tot = int(round(8.0 * bar * SR))
    buf = np.zeros((n_tot, 2), dtype=np.float64)
    intense_roots = ["D2", "Eb2", "D2", "C2", "Bb1", "C2", "Eb2", "A1"]
    ost16 = ["D3", "D3", "A3", "D3", "Eb3", "D3", "F3", "D3"]
    for b_idx, root in enumerate(intense_roots):
        t0 = b_idx * bar
        # Urgent string ostinato
        for s in range(8):
            place_add(buf, t0 + s * (beat * 0.5),
                      string_note(note_hz(ost16[s]), beat * 0.42, spiccato=True),
                      0.26 if s % 2 == 0 else 0.18, -0.4 if s % 2 == 0 else 0.4, circular=True)
        # Double-time taiko / war drums
        for s in range(8):
            acc = 1.0 if s in (0, 4) else (0.78 if s in (2, 6) else 0.52)
            place_add(buf, t0 + s * (beat * 0.5),
                      war_drum(rng, acc, 44.0 if s in (0, 4) else 72.0),
                      0.34 * acc, -0.3 if s % 2 == 0 else 0.3, circular=True)
        # Aggressive brass power-chord hits
        r_hz = note_hz(root)
        place_add(buf, t0, brass_note(r_hz * 2.0, beat * 1.4, 1.35), 0.34, -0.28, circular=True)
        place_add(buf, t0, brass_note(r_hz * 3.0, beat * 1.4, 1.35), 0.28, 0.28, circular=True)
        place_add(buf, t0 + beat * 2.0, brass_note(r_hz * 2.0, beat * 0.9, 1.3), 0.28, 0.25, circular=True)
        place_add(buf, t0 + beat * 3.0, brass_note(r_hz * 3.0, beat * 0.85, 1.35), 0.26, -0.25, circular=True)
        if b_idx in (0, 2, 4, 6):
            place_add(buf, t0, cymbal_crash(rng, 1.1), 0.16, 0.0, circular=True)
        place_add(buf, t0, choir_pad([r_hz * 2.0, r_hz * 3.0, r_hz * 4.0], bar * 1.04), 0.24, 0.0, circular=True)
    save_pcm16(BGM_DIR / "SW_BGM_Intense.wav", simple_reverb(buf, 0.32, 0.50, circular=True), SR, peak=0.82)

    print(f"[Part D] Rendered 4 seamless looping BGM themes -> {BGM_DIR}")
    return 4


# =============================================================================
# PART E: 60 TAGALOG FEMALE FILIPINA CHARACTER VOICES + 6 ARENA CALLOUTS
# =============================================================================

# Every single Kachi form is female Filipina (fil-PH-BlessicaNeural), with base
# Kachi super jolly & bubbly, and ALL 10 forms having wildly distinct Pinay
# personalities inspired by PC Worth Kachi Arena's Taglish/Gilmore gamer charm!
CHARACTER_VOICES = {
    "kachi": {
        # Jolly, Bubbly, Hyper Pinay Protagonist! ("Bossing!" energy!)
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "+7Hz",
        "rate": "+9%",
        "eq": "highpass=f=90,equalizer=f=3200:t=q:w=1.2:g=3.2,equalizer=f=220:t=q:w=1.2:g=1.5",
        "lines": {
            "select":  "Yey! Kachi Blaze is here, bossing! Tara na, masaya itong laban na ito!",
            "move":    "Tara na bossing! Bilisan natin, excited na ako!",
            "attack":  "Heto na ako! Tikman mo ang sulit na suntok ko!",
            "skill":   "Hiyaa! Walang throttle, buhos na!",
            "ult":     "Wohoo! Full power, Apoy ng Kachi! Meteor Strike!",
            "kill":    "Ayos! Below Gilmore price iyang galawan mo! Sino pa next?",
            "death":   "Aray ko naman! Ay, low battery na ako bossing, babawi ako agad!",
            "respawn": "Full charge ulit, bossing! Game na game na ako!",
        },
    },
    "ryuji": {
        # Cool, Poised, Slightly Tsundere Pinay Swordswoman
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "-4Hz",
        "rate": "+2%",
        "eq": "highpass=f=85,equalizer=f=2400:t=q:w=1.4:g=2.5,equalizer=f=4500:t=q:w=1.5:g=1.6",
        "lines": {
            "select":  "Hmph, akala mo madali lang, bossing? Isang hiwa ko lang, tapos ka na.",
            "move":    "Tahimik lang... pero mas mabilis pa ako sa hangin.",
            "attack":  "Subukan mo. Bantayan mo ang katana ko!",
            "skill":   "Hiwa! Gising na ang espada ko!",
            "ult":     "Hatiin ang dimensyon! Dimension Cutter!",
            "kill":    "Ang bagal mo naman, bossing. Practice ka pa muna!",
            "death":   "Tch... tsamba lang iyon! Hindi na mauulit!",
            "respawn": "Nahahasa na ulit ang talim ko. Mag-ingat ka na.",
        },
    },
    "aegis": {
        # Big-Hearted, Protective, Maalagang Ate Vanguard
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "-7Hz",
        "rate": "-2%",
        "eq": "highpass=f=75,equalizer=f=200:t=q:w=1.1:g=3.2,equalizer=f=1800:t=q:w=1.4:g=1.5",
        "lines": {
            "select":  "Huwag kayong mag-alala, nandito na si Ate Aegis! Full warranty proteksyon ninyo!",
            "move":    "Sa likod ko lang kayo, susulong na tayo mga bossing!",
            "attack":  "Subukan mong basagin ang firewall kalasag ko, sige nga!",
            "skill":   "Blocked! Walang makakapasok dito!",
            "ult":     "Kapit kayo! Yayanigin ko ang arena! Planet Crash!",
            "kill":    "Ayan, sabi ko sa iyo huwag mong galawin mga kakampi ko!",
            "death":   "Kaya ko pa... ingatan ninyo ang sarili ninyo ha...",
            "respawn": "Nakatayo na ulit si Ate! Tara, balik sa unahan!",
        },
    },
    "seraphina": {
        # Sweet, Malambing, Angelic Pinay Healer
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "+8Hz",
        "rate": "-6%",
        "eq": "highpass=f=100,equalizer=f=5500:t=q:w=1.2:g=3.0,aecho=0.8:0.75:38|76:0.18|0.10",
        "lines": {
            "select":  "Huwag kang matakot, bossing. Narito ako para alagaan at pagalingin ka.",
            "move":    "Papunta na ako, kapit lang ha, malapit na!",
            "attack":  "Pasensya na, pero kailangan kang turuan ng liwanag!",
            "skill":   "Heal muna! Alagang sulit para sa kakampi!",
            "ult":     "Liwanag ng langit! Yakapin at pagalingin silang lahat!",
            "kill":    "Naku, sorry ha! Sana ay matuto ka na sa susunod.",
            "death":   "Ay... pahinga muna ako sandali, babalik din ako...",
            "respawn": "Nandito na ulit ako, kumusta kayo mga kakampi?",
        },
    },
    "vex": {
        # Cheeky, Mysterious, Playfully Teasing Time-Witch (Ctrl+Z humor!)
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "-2Hz",
        "rate": "-3%",
        "eq": "highpass=f=85,equalizer=f=1200:t=q:w=1.2:g=2.0,aecho=0.8:0.7:55|110:0.22|0.12",
        "lines": {
            "select":  "Alam ko na ang mangyayari, bossing... panalo na tayo bago pa magsimula!",
            "move":    "Tawirin natin ang oras, huwag kang mahuli!",
            "attack":  "Uy, nakita ko na galaw mo kanina pa!",
            "skill":   "Control Z! Balik ka sa pwesto mo!",
            "ult":     "Oras na para mawala! Black Hole!",
            "kill":    "Tapos na ang oras mo! Sabi ko sa iyo eh, clip that!",
            "death":   "Teka, wala ito sa timeline! I-rewind natin iyan!",
            "respawn": "Na-undo ko na ang pagkatalo ko. Round two tayo!",
        },
    },
    "nova": {
        # Sassy, Confident, Kikay Sharpshooter
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "+4Hz",
        "rate": "+6%",
        "eq": "highpass=f=120,equalizer=f=2800:t=q:w=1.2:g=3.5,equalizer=f=800:t=q:w=1.5:g=-1.5",
        "lines": {
            "select":  "Target locked, ganda ng porma! Isang putok lang, sapol agad bossing!",
            "move":    "Lipat tayo ng magandang puwesto, hanap ng best angle!",
            "attack":  "Smile ka muna bago kita tamaan!",
            "skill":   "Locked on! High refresh rate, walang mintis!",
            "ult":     "Tumingala ka! Regalo mula sa kalawakan! Orbital Beam!",
            "kill":    "Bullseye! Ang linis naman ng tira ko, pang-highlight!",
            "death":   "Hala, ang daya! Sinira mo ang puwesto ko!",
            "respawn": "Back in position! Mas matalas na ang asinta ko ngayon!",
        },
    },
    "kage": {
        # Mischievous, Sly, Teasing Shadow Prankster ("Bulaga!")
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "-5Hz",
        "rate": "+4%",
        "eq": "highpass=f=85,equalizer=f=300:t=q:w=1.2:g=2.0,equalizer=f=4800:t=q:w=1.3:g=2.2,aecho=0.8:0.75:32|64:0.16|0.09",
        "lines": {
            "select":  "Bulaga! Nasa likod mo lang ako... hindi mo ako mahahanap!",
            "move":    "Shhh... tahimik lang tayo, parang incognito mode!",
            "attack":  "Huli ka! Hindi mo inasahan iyon no?",
            "skill":   "Wala ako... biglang nasa likod mo!",
            "ult":     "Wala ka nang takas sa dilim! Death Wave!",
            "kill":    "Ay, nag-RMA agad? Hindi man lang lumingon!",
            "death":   "Oops, nahuli ako! Magtatago muna ako sa anino!",
            "respawn": "Hehe, balik sa dilim. Sino kaya ang gugulatin ko?",
        },
    },
    "freya": {
        # Classy, Elegant, Regal Sosy Ice Queen (Liquid-cooling jokes!)
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "+5Hz",
        "rate": "-4%",
        "eq": "highpass=f=100,equalizer=f=6000:t=q:w=1.2:g=3.5,aecho=0.8:0.75:42|84:0.19|0.11",
        "lines": {
            "select":  "Palamigin muna natin ang ulo mo, bossing. Sub-zero liquid cooling, elegante.",
            "move":    "Dahan-dahan at sosyal, sumabay sa malamig na hangin.",
            "attack":  "Mabasag ka na parang mamahaling kristal!",
            "skill":   "Freeze! Walang overheat dito!",
            "ult":     "Damhin ang hagupit ng taglamig! Purifier Water!",
            "kill":    "Ang lamig naman ng kinahinatnan mo, nakakaawa.",
            "death":   "Naku, natunaw ang yelo ko... babalik ako mas malamig pa!",
            "respawn": "Malamig na muli ang arena. Handa na ako.",
        },
    },
    "ignis": {
        # Fiery, Fierce, Palaban Firecracker (Overheat/No-throttle attitude!)
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "-3Hz",
        "rate": "+9%",
        "eq": "highpass=f=80,equalizer=f=260:t=q:w=1.1:g=2.8,equalizer=f=2600:t=q:w=1.2:g=3.0",
        "lines": {
            "select":  "Tara na! Sunugin natin itong buong arena! Palaban si Ignis, walang preno!",
            "move":    "Tabi diyan! Nag-ooverheat na ako sa gigil!",
            "attack":  "Mainit ito! Umatras ka kung ayaw mong matusta!",
            "skill":   "Apoy pa! Todo max temps na ito!",
            "ult":     "Liliyab kayong lahat! Flame Tsunami!",
            "kill":    "Haha! Abo ka na! Sino pa matapang diyan, bossing?",
            "death":   "Grr! Hindi pa tapos ito, mas lalong magliliyab ang galit ko!",
            "respawn": "Nag-aapoy na ulit ako! Humanda kayo sa bawi ko!",
        },
    },
    "volt": {
        # Hyper, Geeky, Gen-Z PC-Worth Streamer/Gamer Tech Genius!
        "voice": "fil-PH-BlessicaNeural",
        "pitch": "+10Hz",
        "rate": "+11%",
        "eq": "highpass=f=110,equalizer=f=3800:t=q:w=1.2:g=3.5,equalizer=f=6800:t=q:w=1.5:g=2.2",
        "lines": {
            "select":  "Full RGB, full charge ang rig ko! Kachi Volt online, let's go chat!",
            "move":    "Zoom-zoom! Mas mabilis pa sa fiber internet, zero ping!",
            "attack":  "Zap! Circuit bolt, makuryente ka sa boltahe!",
            "skill":   "Overclock mode! Walang bottleneck dito!",
            "ult":     "Max wattage, full brightness! Satellite Cannon!",
            "kill":    "GG ez chat! Na-blue screen ka na, bossing!",
            "death":   "Ay, lag! Blue screen of death, reboot muna ako!",
            "respawn": "Fresh reboot, SSD speed! Let's go ulit!",
        },
    },
}


async def synth_one_tts(sem: asyncio.Semaphore, text: str, voice: str,
                        rate: str, pitch: str, eq_filter: str, dst: Path) -> None:
    async with sem:
        last_err = None
        for attempt in range(1, 4):
            tmp_mp3 = None
            try:
                with tempfile.NamedTemporaryFile(suffix=".mp3", delete=False) as tf:
                    tmp_mp3 = Path(tf.name)
                comm = edge_tts.Communicate(text=text, voice=voice, rate=rate, pitch=pitch)
                await comm.save(str(tmp_mp3))
                if not tmp_mp3.exists() or tmp_mp3.stat().st_size < 500:
                    raise RuntimeError("Empty TTS output")
                af = (
                    f"{eq_filter},"
                    "silenceremove=start_periods=1:start_silence=0.015:start_threshold=-42dB,"
                    "areverse,silenceremove=start_periods=1:start_silence=0.03:start_threshold=-42dB,areverse,"
                    "loudnorm=I=-15:TP=-1.5:LRA=9,alimiter=limit=0.92"
                )
                run_ffmpeg([
                    "-i", str(tmp_mp3),
                    "-ar", str(SR), "-ac", "1", "-c:a", "pcm_s16le",
                    "-af", af,
                    str(dst),
                ])
                return
            except Exception as exc:
                last_err = exc
                await asyncio.sleep(0.8 * attempt)
            finally:
                if tmp_mp3 and tmp_mp3.exists():
                    try:
                        tmp_mp3.unlink()
                    except OSError:
                        pass
        raise RuntimeError(f"TTS failed for {dst.name} after 3 tries: {last_err}")


async def generate_all_tts() -> tuple[int, int]:
    sem = asyncio.Semaphore(4)
    tasks = []

    # 6 Filipino arena announcer objective callouts
    ann_eq = "highpass=f=65,equalizer=f=140:t=q:w=1.0:g=4.0,equalizer=f=2400:t=q:w=1.2:g=2.5,aecho=0.8:0.7:45|90:0.26|0.15"
    for cid, line in FILIPINO_ANNOUNCER_LINES.items():
        dst = ANN_DIR / f"SW_Ann_{cid}.wav"
        tasks.append(synth_one_tts(sem, line, "fil-PH-AngeloNeural", "-8%", "-10Hz", ann_eq, dst))

    # 60 Kachi Tagalog character voice lines
    vo_count = 0
    for cls_id, cfg in CHARACTER_VOICES.items():
        cdir = VO_DIR / cls_id
        cdir.mkdir(parents=True, exist_ok=True)
        for ev, line in cfg["lines"].items():
            dst = cdir / f"SW_VO_{cls_id}_{ev}.wav"
            tasks.append(synth_one_tts(sem, line, cfg["voice"], cfg["rate"], cfg["pitch"], cfg["eq"], dst))
            vo_count += 1

    await asyncio.gather(*tasks)
    print(f"[Part C2+E] Synthesized {len(FILIPINO_ANNOUNCER_LINES)} Filipino announcer clips + {vo_count} Tagalog Kachi voices!")
    return len(FILIPINO_ANNOUNCER_LINES), vo_count


# =============================================================================
# VERIFICATION
# =============================================================================

def verify_all_wavs() -> int:
    wavs = sorted(OUT_ROOT.rglob("*.wav"))
    bad = []
    for p in wavs:
        try:
            with wave.open(str(p), "rb") as wf:
                sr = wf.getframerate()
                sw = wf.getsampwidth()
                nf = wf.getnframes()
                dur = nf / float(sr) if sr else 0.0
            data, _ = sf.read(str(p), dtype="float32")
            rms = float(np.sqrt(np.mean(data ** 2))) if data.size else 0.0
            if sr != SR or sw != 2 or dur < 0.03 or rms < 1e-4:
                bad.append((p.name, f"sr={sr} sw={sw} dur={dur:.3f}s rms={rms:.5f}"))
        except Exception as e:
            bad.append((p.name, str(e)))
    if bad:
        for name, reason in bad:
            print(f"INVALID WAV: {name} ({reason})", file=sys.stderr)
        raise RuntimeError(f"{len(bad)} invalid WAV files")
    print(f"BUILD_AUDIO_OK total={len(wavs)}")
    return len(wavs)


def main() -> None:
    n_sfx = convert_original_sfx()
    n_syn = synth_cues()
    n_ann1 = convert_original_announcer()
    n_bgm = render_bgm_themes()
    n_ann2, n_vo = asyncio.run(generate_all_tts())
    total = verify_all_wavs()
    expected = n_sfx + n_syn + n_ann1 + n_ann2 + n_bgm + n_vo
    if total != expected or total != 151:
        raise RuntimeError(f"Expected 151 WAVs, got total={total} (built {expected})")
    print(f"SUMMARY: sfx={n_sfx} synth={n_syn} ann={n_ann1+n_ann2} bgm={n_bgm} voices={n_vo} total={total}")


if __name__ == "__main__":
    main()
