"""Draws the demo video from the files make_demo.py wrote.

usage: make_demo_video.py <demo folder> <encode_video> <out.mp4> [still.png seconds]
"""
import subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parent.parent
DEMO, ENCODER, OUT = Path(sys.argv[1]), sys.argv[2], sys.argv[3]
W, H, FPS, SR = 1280, 720, 30, 48000
BG, PANEL, GRID, BONE, DIM, VIOLET, CITRON = (30, 31, 35), (12, 12, 16), (40, 41, 48), (232, 230, 224), (150, 149, 156), (155, 135, 255), (214, 236, 74)
font = lambda size, w="SemiBold": ImageFont.truetype(str(ROOT / f"Resources/Fonts/BarlowSemiCondensed-{w}.ttf"), size)
BIG, MID, SMALL, TINY = font(58), font(32), font(26, "Medium"), font(20, "Medium")
load = lambda n: wavfile.read(DEMO / f"{n}.wav")[1].astype(float) / 32768
PARTS = [("beat_without", "Full-range speakers", False), ("beat_with", "Full-range speakers", True), ("small_without", "Small speaker (simulated)", False), ("small_with", "Small speaker (simulated)", True)]
audio = [load(p[0]) for p in PARTS]; n = len(audio[0]); fade = int(SR * .008)
ramp = np.concatenate([np.linspace(0, 1, fade), np.ones(n - 2 * fade), np.linspace(1, 0, fade)])
track = np.concatenate([x * ramp for x in audio]); wavfile.write(DEMO / "demo.wav", SR, np.round(np.stack([track, track], 1) * 32767).astype("<i2"))

X0, X1, Y0, Y1, NB = 70, W - 70, 250, 590, 72
FFT, win = 8192, np.hanning(8192)
edges = np.geomspace(30, 2000, NB + 1); bins = np.fft.rfftfreq(FFT, 1 / SR)
xf = lambda f: X0 + 24 + (X1 - X0 - 48) * np.log(f / 30) / np.log(2000 / 30)
def spectrum(x, at):  # the window ends at the playhead
    seg = np.zeros(FFT); a = max(0, at - FFT // 2); s = x[a:a + FFT]; seg[:len(s)] = s
    m = np.abs(np.fft.rfft(seg * win)) * 4 / FFT
    return np.array([20 * np.log10(np.interp(np.geomspace(l, h, 6), bins, m).max() + 1e-6) for l, h in zip(edges, edges[1:])])
def tint(c, k): return tuple(int(PANEL[i] + (c[i] - PANEL[i]) * k) for i in range(3))

base = Image.new("RGB", (W, H), BG); d = ImageDraw.Draw(base)
d.rounded_rectangle((X0, Y0 - 30, X1, Y1 + 44), 14, PANEL)
for f in (50, 100, 200, 500, 1000): d.line((xf(f), Y0, xf(f), Y1), GRID); d.text((xf(f), Y1 + 10), f"{f} Hz" if f < 1000 else "1 kHz", DIM, TINY, "ma")
d.text((70, 52), "Hondo", BONE, BIG); d.text((W - 70, 76), "free and open source · VST3 / AU", DIM, SMALL, "ra")

levels = [None] * 2
def frame(i):
    t = int(i * SR / FPS); part = min(t // n, 3); at = t - part * n; name, where, on = PARTS[part]
    im = base.copy(); d = ImageDraw.Draw(im)
    now = spectrum(audio[part], at)
    if at < SR / FPS or levels[0] is None: levels[0] = now
    levels[0] = np.maximum(now, levels[0] - 2.2)
    for k, v in enumerate(levels[0]):
        top = Y1 - (Y1 - Y0) * np.clip((v + 66) / 60, 0, 1); a, b = xf(edges[k]) + 2, xf(edges[k + 1]) - 1
        d.rectangle((a, min(top, Y1 - 2), b, Y1), CITRON if on else VIOLET)
    # what is playing
    d.text((70, 150), where, BONE, MID)
    x = W - 70
    for label, sel, c in (("With Hondo", on, CITRON), ("Without", not on, VIOLET)):
        w = d.textlength(label, MID) + 44; d.rounded_rectangle((x - w, 142, x, 194), 10, c if sel else tint(DIM, .18)); d.text((x - w / 2, 168), label, (18, 18, 22) if sel else DIM, MID, "mm"); x -= w + 12
    for p in range(4):
        a, b = 70 + p * (W - 140 + 12) / 4, 70 + (p + 1) * (W - 140 + 12) / 4 - 12; c = CITRON if PARTS[p][2] else VIOLET
        d.rounded_rectangle((a, 668, b, 676), 4, tint(DIM, .25)); q = 1 if p < part else at / n if p == part else 0
        if q * (b - a) > 8: d.rounded_rectangle((a, 668, a + q * (b - a), 676), 4, c)
    d.text((70, 688), "Same mix level before and after. Hondo is only on the 808.", DIM, TINY)
    return im

frames = int(len(track) / SR * FPS)
if len(sys.argv) > 5:
    k = int(float(sys.argv[5]) * FPS)
    for i in range(max(0, k - 20), k): frame(i)
    frame(k).save(sys.argv[4]); sys.exit()
p = subprocess.Popen([ENCODER, str(DEMO / "demo.wav"), OUT, str(W), str(H), str(FPS)], stdin=subprocess.PIPE)
for i in range(frames):
    r, g, b = frame(i).split(); p.stdin.write(Image.merge("RGBX", (b, g, r, Image.new("L", (W, H), 255))).tobytes())
p.stdin.close(); sys.exit(p.wait())
