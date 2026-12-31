"""Runs the finished VST3 over the test material and measures what it does.

usage: measure_audio.py <hondo_host> <Hondo.vst3> <audio folder> [chart.png]

  loud    change in loudness (ITU-R BS.1770 weighting), dB
  small   change through a small speaker (24 dB/oct high-pass at 150 Hz), dB
  peak    output peak, dBFS
  crest   change in peak-to-loudness ratio, dB
"""
import re, subprocess, sys, tempfile, wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, lfilter, sosfilt, welch

HOST, PLUGIN, AUDIO = sys.argv[1], sys.argv[2], Path(sys.argv[3])
MATERIAL = {"Kick Body": "kick", "Kick No Sub": "kick", "808 On Phones": "sub808", "Synth Bass": "synth_bass", "Electric Bass": "acoustic_bass",
            "Upright Bass": "acoustic_bass", "Vocal Chest": "voice", "Mix Floor": "mix", "Thin Source": "thin", "Five-Inch Speaker": "mix"}
# The factory presets, read from the source so that this table cannot go stale.
SOURCE = (Path(__file__).resolve().parent.parent / "Source/Presets/PresetManager.cpp").read_text()
PRESETS = [("Default", "synth_bass", 80, -10, 0, "In")] + [
    (n, MATERIAL[n], float(f), float(i), float(o), "In" if b == "true" else "Out")
    for n, f, i, o, b in re.findall(r'\{ "([^"]+)",\s*\{\s*([-\d.]+)f,\s*([-\d.]+)f,\s*([-\d.]+)f,\s*(true|false)', SOURCE)]

def read(path):
    if str(path).endswith("out.wav"): sr, x = wavfile.read(path); return sr, np.atleast_2d(x.T.astype(float))
    with wave.open(str(path)) as w:
        raw = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3)
        v = (raw[:, 0].astype(int) | raw[:, 1].astype(int) << 8 | raw[:, 2].astype(np.int8).astype(int) << 16) / 2 ** 23
        return w.getframerate(), v.reshape(-1, w.getnchannels()).T

def loudness(x): # K-weighting coefficients are the ones BS.1770 gives for 48 kHz
    y = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x)
    y = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], y)
    p = np.array([np.mean(y[:, i:i + 19200] ** 2, axis=1).sum() for i in range(0, y.shape[1] - 19200, 4800)])
    p = p[p > 10 ** ((-70 + .691) / 10)]; p = p[p > p.mean() / 10]
    return -.691 + 10 * np.log10(p.mean())

small = lambda x: sosfilt(butter(4, 150, "high", fs=48000, output="sos"), x)
peak = lambda x: 20 * np.log10(np.abs(x).max())

def run(p):
    name, file, f, i, o, bass = p
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "out.wav"
        subprocess.run([HOST, "render", PLUGIN, str(AUDIO / f"{file}.wav"), str(out), f"Frequency={f}", f"Intensity={i}", f"Output={o}", f"Original_Bass={bass}"], check=True, capture_output=True)
        return read(AUDIO / f"{file}.wav")[1], read(out)[1]

with ThreadPoolExecutor(4) as pool: results = list(pool.map(run, PRESETS))
print(f"{'preset':18}{'material':15}{'loud':>7}{'small':>7}{'peak':>7}{'crest':>7}")
for p, (a, b) in zip(PRESETS, results):
    dl = loudness(b) - loudness(a)
    print(f"{p[0]:18}{p[1]:15}{dl:7.1f}{loudness(small(b)) - loudness(small(a)):7.1f}{peak(b):7.1f}{(peak(b) - peak(a)) - dl:7.1f}")

if len(sys.argv) > 4:
    import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
    fig, axes = plt.subplots(2, 2, figsize=(11, 6.4), constrained_layout=True)
    for ax, k in zip(axes.flat, (3, 1, 5, 10)):
        for x, c, l in ((results[k][0], "#8a7be0", "original"), (results[k][1], "#8fa310", "Hondo")):
            f, s = welch(x[0], 48000, nperseg=16384); ax.semilogx(f, 10 * np.log10(s + 1e-14), color=c, lw=1.5, label=l)
        ax.set(xlim=(25, 3000), ylim=(-95, -10), title=f"{PRESETS[k][0]} ({PRESETS[k][1]})", xlabel="Hz", ylabel="dB/Hz"); ax.grid(alpha=.25, which="both"); ax.legend(frameon=False)
    fig.savefig(sys.argv[4], dpi=130)
