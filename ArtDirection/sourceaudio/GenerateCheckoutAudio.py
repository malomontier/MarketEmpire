"""Rebuild the five original checkout effects as mono 48 kHz, signed 16-bit PCM."""
from array import array
import math
from pathlib import Path
import random
import sys
import wave

RATE = 48000
ROOT = Path(__file__).resolve().parent


def silent(duration):
    return [0.] * round(RATE * duration)


def strike(samples, start, modes, gain=1.):
    first = round(start * RATE)
    for i in range(first, len(samples)):
        t = (i - first) / RATE
        attack = min(1., t / .0008)
        samples[i] += gain * attack * sum(
            amp * math.sin(math.tau * hz * t) * math.exp(-t / decay)
            for hz, amp, decay in modes
        )


def texture(samples, rng, start, length, low_hz, high_hz, envelope):
    low = high = 0.
    low_mix = 1. - math.exp(-math.tau * low_hz / RATE)
    high_mix = 1. - math.exp(-math.tau * high_hz / RATE)
    first = round(start * RATE)
    for i in range(first, min(len(samples), first + round(length * RATE))):
        x = rng.uniform(-1., 1.)
        low += low_mix * (x - low)
        high += high_mix * (x - high)
        phase = (i - first) / (RATE * length)
        samples[i] += (high - low) * envelope(phase)


def drawer(closing):
    take = silent(.42 if closing else .46)
    rng = random.Random(631 if closing else 630)
    latch = [(375, .38, .022), (980, .19, .035), (1841, .12, .024), (2848, .10, .016)]
    stop = [(117, .55, .041), (271, .27, .036), (722, .07, .049)]
    if not closing:
        strike(take, .005, latch)
    travel = .246 if closing else .275
    motion = .003 if closing else .032
    texture(take, rng, motion, travel, 160, 2600,
            lambda t: (.27 + .06 * math.sin(50 * t)) * math.sin(math.pi * t) ** .65)
    for n in range(7):
        strike(take, motion + .013 + .029 * n + rng.uniform(-.002, .002),
               [(430 + 13 * n, .03, .007), (1189, .022, .012)])
    impact = motion + travel
    strike(take, impact, stop, 1. if closing else .63)
    texture(take, rng, impact, .026, 250, 5000, lambda t: .62 * math.exp(-11 * t))
    if closing:
        strike(take, impact + .021, latch, .55)
    return take


def banknote():
    take = silent(.29)
    rng = random.Random(571)
    for start, duration, level in [(.008, .076, .60), (.071, .109, .82), (.169, .082, .32)]:
        texture(take, rng, start, duration, 1150, 6700,
                lambda t: level * math.sin(math.pi * t) ** 1.8 * (1. + .2 * math.sin(51 * t)))
    for _ in range(17):
        texture(take, rng, rng.uniform(.020, .195), rng.uniform(.0025, .007), 1900, 7800,
                lambda t: .43 * (1. - t) ** 4)
    return take


def coin():
    take = silent(.43)
    rng = random.Random(1903)
    for start, level in [(.005, 1.), (.073, .49), (.108, .22)]:
        modes = [(1837, .32, .068), (3049, .38, .045), (4261, .14, .037), (6217, .08, .022)]
        strike(take, start, modes, level)
        texture(take, rng, start, .019, 850, 7600, lambda t: level * .72 * math.exp(-10 * t))
    return take


def refusal():
    take = silent(.31)
    for start, frequency in [(.004, 467), (.151, 392)]:
        first = round(RATE * start)
        for i in range(round(.116 * RATE)):
            t = i / RATE
            gain = min(1., t / .006, (.116 - t) / .025)
            phase = math.tau * frequency * t
            take[first + i] = gain * (.82 * math.sin(phase) + .16 * math.sin(3 * phase))
    return take


def write(name, samples, peak_db):
    fade = round(.012 * RATE)
    for i in range(fade):
        samples[-1 - i] *= i / fade
    scale = 10 ** (peak_db / 20) / max(map(abs, samples))
    pcm = array("h", (round(scale * sample * 32767) for sample in samples))
    if sys.byteorder != "little":
        pcm.byteswap()
    with wave.open(str(ROOT / f"{name}.wav"), "wb") as track:
        track.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        track.writeframes(pcm.tobytes())


if __name__ == "__main__":
    write("S_TiroirOuverture", drawer(False), -6)
    write("S_TiroirFermeture", drawer(True), -6)
    write("S_Billet", banknote(), -8)
    write("S_Piece", coin(), -7)
    write("S_Refus", refusal(), -9)
