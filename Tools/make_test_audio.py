"""Synthesises the test material (48 kHz, 24-bit): nothing here is a recording.

usage: make_test_audio.py <folder>
"""
import sys, wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt

SR = 48000
rng = np.random.default_rng(11)
t_of = lambda s: np.arange(int(SR * s)) / SR
filt = lambda x, f, kind, n=2: sosfilt(butter(n, f, kind, fs=SR, output="sos"), x)
db = lambda v: 10 ** (v / 20)

def place(total, events):
    out = np.zeros(int(SR * total))
    for at, x in events:
        i = int(at * SR); n = min(len(x), len(out) - i); out[i:i + n] += x[:n]
    return out

def kick():
    t = t_of(.45); f = 48 + 170 * np.exp(-t / .018)
    body = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / .13)
    return body + .35 * filt(rng.normal(size=len(t)), 2500, "high") * np.exp(-t / .004)

def note(f, s, kind):
    t = t_of(s); env = np.minimum(t / .004, 1) * np.minimum((s - t) / .02, 1)
    if kind == "sub":      x = np.sin(2 * np.pi * f * t) * np.exp(-t / 1.1)
    elif kind == "synth":  x = filt(sum(np.sin(2 * np.pi * f * k * t) / k for k in range(1, 40)), 420, "low") * np.exp(-t / .6)
    else:                  x = sum(a * np.sin(2 * np.pi * f * k * np.sqrt(1 + 7e-5 * k * k) * t) * np.exp(-t * (1.6 + .9 * k)) for k, a in enumerate((1, .7, .45, .3, .18, .12, .08), 1))
    return x * env

def voice(total=8):
    """Glottal pulses through three moving formants, in phrases."""
    t = t_of(total); f0 = 112 * 2 ** ((np.sin(2 * np.pi * .31 * t) * 3 + .25 * np.sin(2 * np.pi * 5.3 * t)) / 12)
    ph = np.cumsum(f0) / SR; src = filt(2 * (ph % 1) - 1, 900, "low", 1)
    out = sum(g * filt(src, (c * .92, c * 1.08), "band", 1) for c, g in ((620, 1), (1180, .6), (2600, .35))) + .35 * filt(src, 260, "low")
    gate = np.clip(np.sin(2 * np.pi * .5 * t) * 6, 0, 1) * (.7 + .3 * np.sin(2 * np.pi * 3.1 * t))
    return out * gate

E1, A1, D2, G1 = 41.2, 55.0, 73.4, 49.0
line = [(0, E1), (.5, E1), (1, G1), (1.5, A1), (2, A1), (2.5, D2), (3, G1), (3.5, E1)]
bass = lambda kind: place(8, [(b * 4 + s, note(f, .48, kind)) for b in range(2) for s, f in line])
kicks = lambda: place(8, [(i * .5, kick()) for i in range(16)])
norm = lambda x, level: x / np.max(np.abs(x)) * db(level)

tracks = {
    "kick": norm(kicks(), -6), "sub808": norm(place(8, [(0, note(E1, 1.9, "sub")), (2, note(G1, 1.9, "sub")), (4, note(A1, 1.9, "sub")), (6, note(E1, 1.9, "sub"))]), -6),
    "synth_bass": norm(bass("synth"), -8), "acoustic_bass": norm(bass("string"), -8), "voice": norm(voice(), -8),
}
t = t_of(8)
hats = place(8, [(i * .25, .3 * filt(rng.normal(size=4000), 7000, "high") * np.exp(-np.arange(4000) / 700)) for i in range(32)])
pad = sum(np.sin(2 * np.pi * f * t + p) for f, p in ((220, 0), (277.2, 1), (329.6, 2), (440, 3))) * .06
left, right = (tracks["kick"] * .9 + tracks["synth_bass"] * .6 + tracks["voice"] * .5 + hats * a + pad * b for a, b in ((.5, 1), (.35, .8)))
tracks["mix"] = norm(np.stack([left, right]), -3)
tracks["thin"] = norm(filt(tracks["acoustic_bass"], 120, "high", 2), -10)

if __name__ == "__main__":
    folder = Path(sys.argv[1]); folder.mkdir(parents=True, exist_ok=True)
    for name, x in tracks.items():
        x = np.atleast_2d(x); data = np.round(np.clip(x.T, -1, 1) * (2 ** 23 - 1)).astype("<i4")
        with wave.open(str(folder / f"{name}.wav"), "wb") as w:
            w.setnchannels(x.shape[0]); w.setsampwidth(3); w.setframerate(SR)
            w.writeframes(data.reshape(-1, 1).view(np.uint8).reshape(-1, 4)[:, :3].tobytes())
        print(name, x.shape)
