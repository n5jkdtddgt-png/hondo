"""Builds the 808 demo: a synthesised beat with Hondo on the 808 only, before and after.

usage: make_demo.py <hondo_host> <Hondo.vst3> <output folder>

Both versions get exactly the same mix gain. "small" is the same mix through a
24 dB/oct high-pass at 250 Hz, a rough stand-in for a phone or laptop speaker.
"""
import re, subprocess, sys, tempfile, wave
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, lfilter, sosfilt

SR, BPM, BARS = 48000, 140, 4
HOST, PLUGIN, OUT = sys.argv[1], sys.argv[2], Path(sys.argv[3])
PRESET = "808 On Phones"
rng = np.random.default_rng(3)
beat = 60 / BPM; total = int(SR * beat * 4 * BARS)
tt = lambda s: np.arange(int(SR * s)) / SR
filt = lambda x, f, kind, n=2: sosfilt(butter(n, f, kind, fs=SR, output="sos"), x)

def place(events):
    out = np.zeros(total)
    for at, x in events:
        i = int(round(at * beat * SR)); n = min(len(x), total - i)
        if n > 0: out[i:i + n] += x[:n]
    return out

def sub(f, beats, to=None):  # a clean 808: sine, pitch drop at the start, optional glide
    t = tt(beats * beat); n = len(t); g = np.clip((np.arange(n) / n - .55) / .2, 0, 1)
    freq = f * ((to or f) / f) ** g * (1 + 1.6 * np.exp(-t / .012))
    return np.sin(2 * np.pi * np.cumsum(freq) / SR) * np.exp(-t / 1.2) * np.minimum(t / .003, 1) * np.minimum((t[-1] - t) / .015, 1)

def kick():
    t = tt(.3); return np.sin(2 * np.pi * np.cumsum(52 + 190 * np.exp(-t / .016)) / SR) * np.exp(-t / .07) + .3 * filt(rng.normal(size=len(t)), 2500, "high") * np.exp(-t / .004)

def clap():
    t = tt(.25); e = sum(np.exp(-np.maximum(t - d, 0) / .012) * (t >= d) for d in (0, .011, .022)) * .5 + np.exp(-t / .07) * .6
    return filt(rng.normal(size=len(t)), (900, 5500), "band") * e

def hat(v, d=.03):
    t = tt(.12); return filt(rng.normal(size=len(t)), 7500, "high") * np.exp(-t / d) * v

def bell(f):
    t = tt(1.2); return sum(a * np.sin(2 * np.pi * f * k * t) * np.exp(-t * r) for k, a, r in ((1, 1, 3), (2.01, .4, 5), (3.9, .2, 9)))

F1, Ab1, Eb1, C2, Bb1 = 43.65, 51.91, 38.89, 65.41, 58.27
part = [(0, sub(F1, 2.4)), (2.5, sub(F1, 1.4)), (4, sub(Ab1, 2.4, C2)), (6.5, sub(Ab1, 1.4)), (8, sub(Eb1, 2.4)), (10.5, sub(Eb1, 1.4, F1)), (12, sub(Bb1, 1.9)), (14, sub(Ab1, 1.9, F1))]
bass = place(part) * .55
drums = (place([(b + s, kick()) for b in (0, 4, 8, 12) for s in (0, 2.5)]) * .38 + place([(b + 2, clap()) for b in (0, 4, 8, 12)]) * .30
         + place([(i / 2, hat(.13 if i % 2 else .2)) for i in range(32)] + [(b + 3 + i / 6, hat(.12)) for b in (4, 12) for i in range(6)]))
tune = place([(b + s, bell(f)) for b, c in zip((0, 4, 8, 12), ((349.2, 415.3, 523.3), (415.3, 523.3, 622.3), (311.1, 392, 466.2), (466.2, 415.3, 349.2))) for s, f in zip((0, 1.5, 3), c)]) * .06

def save(path, x):
    x = np.atleast_2d(x).T; d = np.round(np.clip(x, -1, 1) * 32767).astype("<i2")
    wavfile.write(path, SR, d)

def loudness(x):
    y = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x)
    y = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], y)
    p = np.array([np.mean(y[i:i + 19200] ** 2) for i in range(0, len(y) - 19200, 4800)]); p = p[p > 1e-7]; p = p[p > p.mean() / 10]
    return -.691 + 10 * np.log10(p.mean())

source = (Path(__file__).resolve().parent.parent / "Source/Presets/PresetManager.cpp").read_text()
f, i, o, b = re.search(r'"' + PRESET + r'",\s*\{\s*([-\d.]+)f,\s*([-\d.]+)f,\s*([-\d.]+)f,\s*(true|false)', source).groups()
with tempfile.TemporaryDirectory() as d:
    a, c = Path(d) / "in.wav", Path(d) / "out.wav"
    pad = np.concatenate([bass, np.zeros(SR // 2)]); save(a, pad)
    subprocess.run([HOST, "render", PLUGIN, str(a), str(c), f"Frequency={f}", f"Intensity={i}", f"Output={o}", f"Original_Bass={'In' if b == 'true' else 'Out'}"], check=True, capture_output=True)
    y = wavfile.read(c)[1]; y = y.astype(float) / (32768 if y.dtype == np.int16 else 2147483648 if y.dtype == np.int32 else 1)
y = y if y.ndim == 1 else y[:, 0]
lag = min(range(0, 513), key=lambda k: np.sum((filt(y, 45, "low")[k:k + SR * 3] - filt(pad, 45, "low")[:SR * 3] * 10 ** (float(o) / 20)) ** 2))
wet = y[lag:lag + total]; wet = np.pad(wet, (0, total - len(wet)))

small = lambda x: sosfilt(butter(4, 250, "high", fs=SR, output="sos"), x)
mixes = {"808_without": bass, "808_with": wet, "beat_without": bass + drums + tune, "beat_with": wet + drums + tune}
gain = 10 ** (-1 / 20) / max(np.abs(x).max() for x in mixes.values())
mixes = {k: x * gain for k, x in mixes.items()}
OUT.mkdir(parents=True, exist_ok=True)
for k, x in mixes.items(): save(OUT / f"{k}.wav", x)
for k in ("beat_without", "beat_with"): save(OUT / f"{k.replace('beat', 'small')}.wav", small(mixes[k]))
print(f"preset {PRESET}: {f} Hz, {i} dB, {o} dB; host offset {lag} samples")
for k in ("808", "beat"):
    p, q = mixes[k + "_without"], mixes[k + "_with"]
    print(f"{k:5} loudness {loudness(q) - loudness(p):+.1f} dB  peaks {20*np.log10(np.abs(p).max()):.1f} / {20*np.log10(np.abs(q).max()):.1f} dBFS")
    for hz in (150, 250, 400):
        hp = lambda x: sosfilt(butter(4, hz, "high", fs=SR, output="sos"), x)
        print(f"      above {hz} Hz {loudness(hp(q)) - loudness(hp(p)):+.1f} dB")
