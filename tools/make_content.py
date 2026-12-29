"""The ten factory sounds of Sample Mayhemz, made here from arithmetic alone (no recordings): 8 beats at 90 bpm each,
stereo 16 bit 44.1 kHz, into Content/Samples/.      python tools/make_content.py

Every sound loops: tails that run past the end are wrapped to the start.
"""
import pathlib
import wave

import numpy as np

SR = 44100
BEAT = SR * 60 // 90                       # 29400 samples
N = BEAT * 8
S16 = BEAT // 4
root = pathlib.Path(__file__).resolve().parents[1]
rng = np.random.default_rng(1229)


def t(n):
    return np.arange(n) / SR


def place(buf, at, sig, pan=0.0, g=1.0):
    idx = (int(at) + np.arange(len(sig))) % len(buf)
    np.add.at(buf[:, 0], idx, sig * g * min(1.0, 1 - pan))
    np.add.at(buf[:, 1], idx, sig * g * min(1.0, 1 + pan))


def fade(x, a=0.002, r=0.01):
    na, nr = int(a * SR), int(r * SR)
    x = x.copy()
    x[:na] *= np.linspace(0, 1, na)
    x[-nr:] *= np.linspace(1, 0, nr)
    return x


def filt(x, lo=0.0, hi=SR / 2, soft=0.15):
    """zero-phase band limit by FFT (circular, so loops stay loops)"""
    X = np.fft.rfft(x, axis=0)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    g = np.ones_like(f)
    if lo > 0:
        g *= 1 / (1 + (lo / np.maximum(f, 1e-3)) ** 4)
    if hi < SR / 2:
        g *= 1 / (1 + (f / hi) ** 4)
    return np.fft.irfft(X * (g[:, None] if x.ndim > 1 else g), len(x), axis=0)


def saw(freq, n, detune=0.0, phase=0.0, partials=40):
    out = np.zeros(n)
    f = freq * 2 ** (detune / 1200)
    for k in range(1, partials + 1):
        if f * k > 9000:
            break
        out += np.sin(2 * np.pi * (f * k * t(n) + phase * k)) / k
    return out * 0.6


def midi(n):
    return 440.0 * 2 ** ((n - 69) / 12)


def kick():
    n = int(0.3 * SR)
    f = 46 + 110 * np.exp(-t(n) * 30)
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t(n) * 11)
    x[:120] += rng.uniform(-0.4, 0.4, 120) * np.linspace(1, 0, 120)
    return fade(np.tanh(1.8 * x), 0.0005, 0.03)


def snare():
    n = int(0.24 * SR)
    noise = filt(rng.uniform(-1, 1, n), 900, 8000)
    body = np.sin(2 * np.pi * 190 * t(n)) * np.exp(-t(n) * 30)
    return fade(noise * np.exp(-t(n) * 19) * 1.3 + body * 0.7, 0.0005, 0.03)


def hat(open_=False):
    n = int((0.22 if open_ else 0.06) * SR)
    x = filt(rng.uniform(-1, 1, n), 6500, 14000)
    return fade(x * np.exp(-t(n) * (14 if open_ else 75)), 0.0005, 0.01)


def dust_beat():
    b = np.zeros((N, 2))
    for s in (0, 7, 10, 16, 23, 26):
        place(b, s * S16, kick(), 0, 0.95)
    for s in (4, 12, 20, 28):
        place(b, s * S16, snare(), 0.05, 0.6)
    for s in range(0, 32, 2):
        place(b, s * S16 + (S16 // 5 if s % 4 else 0), hat(s == 30), 0.3, 0.3 if s % 4 else 0.45)
    b += filt(rng.normal(0, 0.006, (N, 2)), 300, 5000)
    return b


def sub_walk():
    b = np.zeros((N, 2))
    notes = [(0, 33, 3), (3, 33, 2), (6, 36, 2), (8, 38, 4), (12, 40, 3), (16, 31, 3), (19, 31, 2), (22, 35, 2), (24, 36, 4), (28, 40, 2), (30, 38, 2)]
    for s, m, ln in notes:
        n = int(ln * S16 * 0.92)
        f = midi(m)
        x = np.sin(2 * np.pi * f * t(n)) + 0.35 * np.sin(2 * np.pi * 2 * f * t(n)) * np.exp(-t(n) * 5) + 0.15 * saw(f, n) * np.exp(-t(n) * 8)
        place(b, s * S16, fade(np.tanh(1.4 * x) * np.exp(-t(n) * 1.2), 0.004, 0.02), 0, 0.8)
    return b


def warm_chords():
    b = np.zeros((N, 2))
    for k, chord in enumerate([(57, 60, 64, 67, 71), (55, 59, 62, 65, 69), (53, 57, 60, 64, 67), (52, 56, 59, 62, 67)]):
        n = 2 * BEAT + 3000
        for side, d in ((-1, -7), (1, 7)):
            x = sum(saw(midi(m), n, d * (1 + 0.1 * i), rng.random()) for i, m in enumerate(chord)) / len(chord)
            place(b, k * 2 * BEAT, fade(filt(x, 120, 2200), 0.05, 3000 / SR), side * 0.7, 0.9)
    return b


def voice(note, n, v0, v1):
    """a sung vowel by adding harmonics under three formants that glide from one vowel to another"""
    VOW = {"a": (730, 1090, 2440), "o": (570, 840, 2410), "e": (530, 1840, 2480), "i": (270, 2290, 3010), "u": (300, 870, 2240)}
    tt = t(n)
    f0 = midi(note) * (1 + 0.012 * np.sin(2 * np.pi * 5.3 * tt) * np.clip(tt * 3, 0, 1))
    ph = 2 * np.pi * np.cumsum(f0) / SR
    mix = np.clip(tt / tt[-1] * 1.6 - 0.3, 0, 1)
    forms = [VOW[v0][i] + (VOW[v1][i] - VOW[v0][i]) * mix for i in range(3)]
    out = np.zeros(n)
    for k in range(1, 34):
        fk = f0 * k
        if midi(note) * k > 7000:
            break
        amp = sum(g / (1 + ((fk - f) / bw) ** 2) for f, g, bw in zip(forms, (1.0, 0.6, 0.35), (90, 120, 180)))
        out += amp * np.sin(ph * k) / np.sqrt(k)
    out += filt(rng.normal(0, 0.03, n), 1500, 5000)
    return out * 0.4


def ah_oh_voice():
    b = np.zeros((N, 2))
    for s, m, ln, a, c in [(0, 57, 5, "a", "o"), (6, 60, 2, "o", "o"), (8, 64, 6, "e", "a"), (16, 62, 3, "o", "a"), (19, 60, 3, "i", "e"), (22, 57, 2, "u", "o"), (24, 55, 7, "a", "u")]:
        n = int(ln * S16 * 0.96)
        place(b, s * S16, fade(voice(m, n, a, c), 0.03, 0.08), 0.0, 0.9)
    b += np.roll(b, int(0.013 * SR), axis=0)[:, ::-1] * 0.25
    return b


def old_groove():
    b = np.zeros((N, 2))
    for s in range(0, 32, 8):
        place(b, s * S16, filt(np.concatenate([kick(), np.zeros(100)]), 40, 1500), -0.1, 0.7)
        place(b, (s + 4) * S16, filt(np.concatenate([snare(), np.zeros(100)]), 300, 3000), 0.1, 0.5)
    for k, chord in enumerate([(62, 65, 69, 72), (60, 64, 67, 71), (58, 62, 65, 69), (57, 61, 64, 67)]):
        for hit, ln in ((2, 3), (7, 1)):
            n = int(ln * S16)
            x = sum(np.sin(2 * np.pi * midi(m) * t(n) + 2.0 * np.exp(-t(n) * 6) * np.sin(2 * np.pi * midi(m) * t(n))) for m in chord) / 4
            place(b, (k * 8 + hit) * S16, fade(x * np.exp(-t(n) * 3), 0.003, 0.03), 0.35 if k % 2 else -0.35, 0.8)
    crackle = np.zeros((N, 2))
    at = rng.integers(0, N - 40, 420)
    for a in at:
        crackle[a:a + 3] += rng.uniform(-1, 1) * rng.random() ** 4 * 0.5
    wow = np.arange(N) + 90 * np.sin(2 * np.pi * np.arange(N) / N * 3)
    b = np.stack([np.interp(wow % N, np.arange(N), b[:, c]) for c in (0, 1)], 1)
    return filt(b, 180, 4800) + crackle + filt(rng.normal(0, 0.008, (N, 2)), 500, 6000)


def glass_bells():
    b = np.zeros((N, 2))
    for i, (s, m) in enumerate([(0, 81), (3, 88), (6, 84), (9, 79), (12, 86), (16, 83), (19, 91), (22, 86), (26, 84), (29, 88)]):
        n = int(2.2 * SR)
        f = midi(m)
        x = sum(g * np.sin(2 * np.pi * f * r * t(n)) * np.exp(-t(n) * d) for r, g, d in ((1, 1, 2.2), (2.76, 0.45, 4.5), (5.4, 0.2, 8), (0.5, 0.15, 1.6)))
        place(b, s * S16, fade(x, 0.001, 0.2), 0.7 * np.sin(i * 2.1), 0.5)
    return b


def noise_rise():
    n = N
    x = rng.normal(0, 1, (n, 2))
    f = 200 * 2 ** (np.linspace(0, 5.6, n))
    out = np.zeros((n, 2))
    lo = np.zeros(2)
    band = np.zeros(2)
    for i in range(n):                       # a resonant band pass that climbs
        g = 2 * np.sin(np.pi * min(f[i], 9800) / SR)
        lo += g * band
        hi = x[i] - lo - 0.18 * band
        band += g * hi
        out[i] = band
    env = np.linspace(0.12, 1.0, n) ** 1.6
    out *= env[:, None]
    tone = np.sin(2 * np.pi * np.cumsum(f * 0.5) / SR)
    out += (tone * env * 2.5)[:, None]
    out[-600:] *= np.linspace(1, 0, 600)[:, None]
    out[:200] *= np.linspace(0, 1, 200)[:, None]
    return out


def perc_loop():
    b = np.zeros((N, 2))

    def drum(f, d, n=int(0.2 * SR)):
        x = np.sin(2 * np.pi * np.cumsum(f * (1 + 0.5 * np.exp(-t(n) * 60))) / SR) * np.exp(-t(n) * d)
        return fade(x, 0.0008, 0.02)

    def block(f, n=int(0.05 * SR)):
        return fade((np.sin(2 * np.pi * f * t(n)) + 0.5 * np.sin(2 * np.pi * f * 2.41 * t(n))) * np.exp(-t(n) * 90), 0.0003, 0.005)

    for s in (0, 3, 6, 10, 12, 16, 19, 22, 27, 30):
        place(b, s * S16, drum(196 if s % 3 else 147, 16), -0.4, 0.8)
    for s in (2, 7, 11, 15, 18, 23, 26, 31):
        place(b, s * S16, drum(294, 24), 0.4, 0.55)
    for s in (5, 13, 21, 29):
        place(b, s * S16, block(1050), 0.15, 0.6)
    for s in range(32):
        n = int(0.05 * SR)
        x = filt(rng.uniform(-1, 1, n), 4000, 11000) * np.sin(np.pi * np.arange(n) / n) ** 2
        place(b, s * S16, x, -0.2 if s % 2 else 0.25, 0.35 if s % 4 == 2 else 0.18)
    return b


def saw_stab():
    b = np.zeros((N, 2))
    for s, root_, ln in [(0, 57, 3), (6, 57, 1), (8, 60, 2), (12, 55, 3), (16, 57, 3), (22, 57, 1), (24, 62, 2), (27, 60, 4)]:
        n = int(ln * S16 * 0.9)
        for side, d in ((-1, -11), (1, 11)):
            x = sum(saw(midi(root_ + i), n, d, rng.random()) for i in (0, 7, 12, 16)) / 4
            cut = np.exp(-t(n) * 7)
            x = filt(x, 100, 5000) * cut + filt(x, 100, 900) * (1 - cut)
            place(b, s * S16, fade(x, 0.002, 0.02), side * 0.8, 1.0)
    return b


def deep_drone():
    tt = t(N)
    b = np.zeros((N, 2))
    loop = N / SR
    for m, g in ((33, 0.6), (45, 0.4), (52, 0.3), (57, 0.22), (64, 0.12), (69, 0.08)):
        for c, d in ((0, -1), (1, 1)):
            f = round(midi(m) * loop + d) / loop                # whole cycles in the loop: no seam
            b[:, c] += g * np.sin(2 * np.pi * f * tt + rng.random() * 6) * (0.75 + 0.25 * np.sin(2 * np.pi * (1 + m % 3) * tt / loop + c))
    return b + filt(rng.normal(0, 0.05, (N, 2)), 150, 900)


SOUNDS = {"Dust Beat": dust_beat, "Sub Walk": sub_walk, "Warm Chords": warm_chords, "Ah Oh Voice": ah_oh_voice,
          "Old Groove": old_groove, "Glass Bells": glass_bells, "Noise Rise": noise_rise, "Perc Loop": perc_loop,
          "Saw Stab": saw_stab, "Deep Drone": deep_drone}


def main():
    out = root / "Content/Samples"
    out.mkdir(parents=True, exist_ok=True)
    for name, fn in SOUNDS.items():
        x = fn()
        assert len(x) == N
        x -= x.mean(0)
        x *= 0.8 / np.abs(x).max()
        with wave.open(str(out / (name + " 90bpm.wav")), "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(SR)
            w.writeframes((x * 32767).astype("<i2").tobytes())
        print("%-12s peak %.2f rms %.3f" % (name, np.abs(x).max(), np.sqrt((x ** 2).mean())))


if __name__ == "__main__":
    main()
