"""Split one ElevenLabs take per new hero (8 lines, [long pause] between them) into its voice WAVs.

Usage: python split_new_heroes.py titan=<take.mp3> brutus=<take.mp3> reaper=<take.mp3> ...
CUTS overrides the automatic split where a pause inside a line is as long as one between lines.
Lines, in VOICE_EVENTS order (voice: Camille - Warm & Conversational, Eleven v4, stability 50, similarity 75):
  titan : Titan, online! Sino'ng gustong mayanig? / Tabi! Dadaan ang makina. / Tikman mo ang kamao ko! / Yayanig ang lupa! /
          Overclock! Wasak kayong lahat! / Isa na namang sirang piyesa. / System failure, babalik ako. / Reboot complete! Round two na, mga bata!
  brutus: Brutus. Handa na ang palakol. / Naaamoy ko ang takot nila. / Tagain 'yan! / Walang tatakas sa talim ko! /
          Oras na ng hatol! Lumuhod kayo! / Tapos na ang hatol mo. / Hindi pa tapos ang galit ko. / Bumalik si Brutus! Sino'ng susunod?
  The 15 heroes added in v1.3.25 (reaper ... raven) use the same voice and settings; their lines live in
  SourceArt/Audio/ElevenLabsRaw/new_heroes_lines.txt.
"""
import shutil
import sys
from pathlib import Path

from split_elevenlabs_voices import AUDIO_ROOT, RAW_ARCHIVE, VOICE_EVENTS, decode_mp3_to_samples, find_exact_splits, trim_and_master, write_wav_mono

CUTS = {"brutus": [3.6, 7.0, 8.4, 10.6, 13.35, 16.9, 19.7],        # seconds, take of 2026-12-17
        "havoc": [2.9, 5.4, 6.6, 7.95, 10.4, 11.85, 13.8]}         # take of 2026-12-18

for arg in sys.argv[1:]:
    hero, src = arg.split("=", 1)
    samples, sr = decode_mp3_to_samples(Path(src))
    if hero in CUTS:
        edges = [0.0] + CUTS[hero] + [len(samples) / sr]
        segs, min_gap, gaps = [trim_and_master(samples[int(a * sr):int(b * sr)], sr) for a, b in zip(edges, edges[1:])], 0.0, 0
    else:
        segs, min_gap, gaps = find_exact_splits(samples, sr, len(VOICE_EVENTS))
    shutil.copy2(src, RAW_ARCHIVE / f"{hero}_camille_v4.mp3")
    for ev, seg in zip(VOICE_EVENTS, segs):
        write_wav_mono(AUDIO_ROOT / "Voices" / hero / f"SW_VO_{hero}_{ev}.wav", seg, sr)
    print(hero, f"gaps={gaps} min_gap={min_gap:.2f}", {e: round(len(s) / sr, 2) for e, s in zip(VOICE_EVENTS, segs)})
