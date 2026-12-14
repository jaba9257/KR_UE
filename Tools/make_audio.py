"""Synthesize original ambience and spell/gameplay cues as mono PCM."""

import math
import random
import struct
import sys
import wave
from pathlib import Path

RATE = 24000
DEST = Path(sys.argv[1])
DEST.mkdir(parents=True, exist_ok=True)


def tone(frequency, t):
    return math.sin(math.tau * frequency * t)


def render(name, length, sound):
    rng = random.Random(name)
    low = 0.0
    result = bytearray()
    for index in range(round(RATE * length)):
        t = index / RATE
        noise = rng.uniform(-1, 1)
        low = 0.94 * low + 0.06 * noise
        taper = min(1.0, t * 140, (length - t) * 15)
        sample = max(-1, min(1, sound(t, noise, low) * taper))
        result.extend(struct.pack("<h", round(sample * 32767)))
    with wave.open(str(DEST / (name + ".wav")), "wb") as output:
        output.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        output.writeframes(result)


render("Wind", 16, lambda t, n, low: .18 * low * (1.4 + tone(.31, t))
       + .10 * tone(48, t) * (.62 + .38 * tone(.125, t))
       + .045 * tone(72, t) + .036 * tone(96, t) * tone(.25, t))
render("Fire", .64, lambda t, n, low: math.exp(-5*t) *
       (.58*low + .15*n + .31*tone(110/(1+8*t), t)))
render("Impact", .81, lambda t, n, low: math.exp(-7*t) *
       (.47*tone(58, t) + .98*low + .15*n))
render("Singularity", 1.45, lambda t, n, low: math.sin(math.pi*t/1.45)**.85 *
       (.33*tone(43+12*t, t) + .15*tone(78-17*t, t) + .20*low
        + .08*tone(169+11*tone(4,t), t)))
render("Strike", .48, lambda t, n, low: math.exp(-9*t) *
       (.57*tone(85, t) + .36*low + .2*n))
render("Roar", 1.3, lambda t, n, low: math.sin(math.pi*t/1.3) *
       (.24*tone(58 + 5*tone(3, t), t) + .15*tone(111 + 10*tone(5, t), t) + .78*low))
render("Defeat", 2.1, lambda t, n, low: math.exp(-1.2*t) *
       (.24*tone(65.4, t) + .15*tone(73.4, t) + .09*tone(98, t)))
