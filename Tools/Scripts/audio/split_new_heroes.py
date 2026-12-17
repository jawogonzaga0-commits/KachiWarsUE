"""Split one ElevenLabs take per new hero (8 lines, [long pause] between them) into its voice WAVs.

Usage: python split_new_heroes.py titan=<take.mp3> brutus=<take.mp3>
Lines, in VOICE_EVENTS order (voice: Camille - Warm & Conversational, Eleven v4, stability 50, similarity 75):
  titan : Titan, online! Sino'ng gustong mayanig? / Tabi! Dadaan ang makina. / Tikman mo ang kamao ko! / Yayanig ang lupa! /
          Overclock! Wasak kayong lahat! / Isa na namang sirang piyesa. / System failure, babalik ako. / Reboot complete! Round two na, mga bata!
  brutus: Brutus. Handa na ang palakol. / Naaamoy ko ang takot nila. / Tagain 'yan! / Walang tatakas sa talim ko! /
          Oras na ng hatol! Lumuhod kayo! / Tapos na ang hatol mo. / Hindi pa tapos ang galit ko. / Bumalik si Brutus! Sino'ng susunod?
"""
import shutil
import sys
from pathlib import Path

from split_elevenlabs_voices import AUDIO_ROOT, RAW_ARCHIVE, VOICE_EVENTS, decode_mp3_to_samples, find_exact_splits, write_wav_mono

for arg in sys.argv[1:]:
    hero, src = arg.split("=", 1)
    samples, sr = decode_mp3_to_samples(Path(src))
    segs, min_gap, gaps = find_exact_splits(samples, sr, len(VOICE_EVENTS))
    shutil.copy2(src, RAW_ARCHIVE / f"{hero}_camille_v4.mp3")
    for ev, seg in zip(VOICE_EVENTS, segs):
        write_wav_mono(AUDIO_ROOT / "Voices" / hero / f"SW_VO_{hero}_{ev}.wav", seg, sr)
    print(hero, f"gaps={gaps} min_gap={min_gap:.2f}", {e: round(len(s) / sr, 2) for e, s in zip(VOICE_EVENTS, segs)})
