#!/usr/bin/env python3
"""Synthesizes the game's original sound effects and music.

Writes 8-bit mono WAV files (11025 Hz) into sound/. They are small on
purpose: the level file embeds them.

    python3 tools/gen_sounds.py
"""

import math
import os
import random
import wave

RATE = 11025
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sound")


def save(name, samples):
    data = bytes(max(0, min(255, int(128 + 127 * s))) for s in samples)
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(1)
        w.setframerate(RATE)
        w.writeframes(data)
    print("wrote", os.path.relpath(path), f"({len(data) / RATE:.2f} s)")


def env(i, n, attack=0.01, release=0.3):
    t = i / n
    a = min(1.0, t / attack) if attack > 0 else 1.0
    r = min(1.0, (1 - t) / release) if release > 0 else 1.0
    return a * r


def square(phase):
    return 1.0 if (phase % 1.0) < 0.5 else -1.0


def tone(dur, f0, f1, wave_fn=square, vol=0.6, attack=0.005, release=0.5):
    n = int(dur * RATE)
    out, phase = [], 0.0
    for i in range(n):
        f = f0 + (f1 - f0) * i / n
        phase += f / RATE
        out.append(vol * wave_fn(phase) * env(i, n, attack, release))
    return out


def noise(dur, vol=0.7, release=0.9, lowpass=0.0, seed=1):
    rnd = random.Random(seed)
    n = int(dur * RATE)
    out, last = [], 0.0
    for i in range(n):
        last = last * lowpass + rnd.uniform(-1, 1) * (1 - lowpass)
        out.append(vol * last * env(i, n, 0.002, release))
    return out


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def saw(phase):
    return 2 * (phase % 1.0) - 1


def tri(phase):
    p = phase % 1.0
    return 4 * p - 1 if p < 0.5 else 3 - 4 * p


def effects():
    save("shoot", mix(tone(0.18, 1400, 300, square, 0.35), noise(0.05, 0.25)))
    save("enemy_shoot", mix(tone(0.22, 420, 160, saw, 0.4), noise(0.08, 0.2, seed=2)))
    save("explosion", mix(noise(0.7, 0.9, 0.95, 0.75, 3), tone(0.5, 90, 40, tri, 0.5)))
    save("hit", noise(0.08, 0.5, 0.9, 0.3, 4))
    save("robot_hurt", mix(tone(0.15, 900, 600, square, 0.3), tone(0.15, 1350, 900, square, 0.2)))
    save("robot_death", mix(tone(0.6, 700, 80, saw, 0.4), noise(0.6, 0.4, 0.9, 0.6, 5)))
    save("pickup", tone(0.06, 660, 660, square, 0.35, release=0.2)
         + tone(0.06, 880, 880, square, 0.35, release=0.2)
         + tone(0.08, 1320, 1320, square, 0.35))
    save("door", mix(noise(0.55, 0.35, 0.3, 0.9, 6), tone(0.55, 70, 60, saw, 0.3, 0.05, 0.3)))
    save("button", tone(0.03, 300, 300, square, 0.4, release=0.1) + tone(0.09, 1200, 1200, tri, 0.4))
    save("hurt", mix(tone(0.2, 220, 110, saw, 0.45), noise(0.12, 0.3, seed=7)))
    save("secret", tone(0.1, 523, 523, tri, 0.4, release=0.3) + tone(0.1, 659, 659, tri, 0.4, release=0.3)
         + tone(0.1, 784, 784, tri, 0.4, release=0.3) + tone(0.3, 1046, 1046, tri, 0.4))
    save("empty", noise(0.04, 0.4, 0.8, 0.0, 8))


# --------------------------------------------------------------------------
# Music: an original 4-chord loop in A minor (bass, arpeggio, lead).

def note_freq(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def music():
    bpm = 120
    beat = 60 / bpm
    chords = [(57, [57, 60, 64]), (53, [53, 57, 60]), (48, [48, 52, 55]), (55, [55, 59, 62])]
    lead = [76, None, 74, 72, 71, None, 72, 74, 72, None, 69, None, 67, 69, 71, None,
            72, None, 71, 69, 67, None, 64, 67, 69, None, 71, 72, 74, None, 76, None]
    bars = 16
    n = int(bars * 4 * beat * RATE)
    out = [0.0] * n
    rnd = random.Random(42)
    for bar in range(bars):
        root, triad = chords[bar % 4]
        t0 = bar * 4 * beat
        for b in range(8):
            start = int((t0 + b * beat / 2) * RATE)
            f = note_freq(root - 12 + (12 if b % 4 == 3 else 0))
            seg = tone(beat / 2 * 0.95, f, f, tri, 0.22, 0.01, 0.4)
            for i, s in enumerate(seg):
                if start + i < n:
                    out[start + i] += s
        for s16 in range(16):
            start = int((t0 + s16 * beat / 4) * RATE)
            f = note_freq(triad[s16 % 3] + 12)
            seg = tone(beat / 4 * 0.8, f, f, square, 0.07, 0.005, 0.6)
            for i, s in enumerate(seg):
                if start + i < n:
                    out[start + i] += s
        if bar >= 4:
            for k in range(8):
                note = lead[((bar % 4) * 8 + k) % len(lead)]
                if note is None:
                    continue
                start = int((t0 + k * beat / 2) * RATE)
                f = note_freq(note)
                seg = tone(beat / 2 * 0.9, f, f * 1.002, square, 0.12, 0.01, 0.5)
                for i, s in enumerate(seg):
                    if start + i < n:
                        out[start + i] += s
        for b in range(4):
            start = int((t0 + b * beat) * RATE)
            seg = noise(0.05 if b % 2 else 0.09, 0.12 if b % 2 else 0.2, 0.9, 0.2 if b % 2 else 0.85,
                        seed=rnd.randint(0, 9999))
            for i, s in enumerate(seg):
                if start + i < n:
                    out[start + i] += s
    save("music", out)


def main():
    os.makedirs(OUT, exist_ok=True)
    effects()
    music()


if __name__ == "__main__":
    main()
