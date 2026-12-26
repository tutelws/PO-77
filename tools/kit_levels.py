#!/usr/bin/env python3
"""The factory kits (app/sound/kits.h) measured in the simulator: every instrument of every kit played alone, its loudness,
peak, brightness and length; then the beat. The loudness is K-weighted, the loudest 100 ms (a drum's punch).
  tools/kit_levels.py            the table
  tools/kit_levels.py --set      also writes each LEVEL so the instrument sits at its place in TARGET
Needs the host build (./build.sh --host)."""
import re, subprocess, sys, tempfile, wave
from pathlib import Path
import numpy as np
from scipy.signal import lfilter

ROOT = Path(__file__).resolve().parent.parent
HOST = ROOT / "app/build/host/po-77_host"
SRC = ROOT / "app/sound/kits.h"
#        1 kick 808   tom  clap  snare c.hat o.hat cym  lo-fi riser bass   (dB against CLASSIC's kick)
TARGET = [0.5, 0.0, -1.5, -5.5, -3.0, -11.0, -6.0, -6.0, -6.5, -5.0, -3.0]
GAP = 5.0                              # s a hit


def kweight(x):
    a = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x)
    return lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], a)


def run(script, name, d):
    (d / "s.txt").write_text(script)
    subprocess.run([HOST, d / "s.txt", d], check=True, stdout=subprocess.DEVNULL)
    with wave.open(str(d / name)) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()) / 32768.0
        return x, w.getframerate()


def solo(pos, d):
    t = "wait 700\n" + (f"turn PRESET {pos}\nwait 50\ntap HOME\nwait 50\n" if pos else "") + "wav k.wav\n"
    for i in range(11):
        t += f"key b{i} down\nwait 400\nkey b{i} up\nwait {int(GAP * 1000) - 400}\n"
    x, sr = run(t + "wavstop\n", "k.wav", d)
    out, n = [], int(GAP * sr)
    for i in range(11):
        s = x[i * n:(i + 1) * n]
        m = s.mean(1)
        k = (kweight(s[:, 0]) ** 2 + kweight(s[:, 1]) ** 2) / 2
        w = int(0.1 * sr)
        c = np.concatenate([[0], np.cumsum(k)])
        loud = 10 * np.log10(max((c[w:] - c[:-w]).max() / w, 1e-12))
        f = np.abs(np.fft.rfft(m)) ** 2
        fr = np.fft.rfftfreq(len(m), 1 / sr)
        cen = (f * fr).sum() / max(f.sum(), 1e-12)
        e = np.sqrt(np.convolve(m ** 2, np.ones(441) / 441, "same"))
        a = np.nonzero(e > e.max() * 0.01)[0]
        out.append((loud, np.abs(s).max(), cen, (a[-1] - a[0]) / sr if len(a) else 0))
    return out


def main():
    src = SRC.read_text()
    names = re.findall(r'^    \{"([A-Z ]+)", \{', src, re.M)
    rows = re.findall(r"\{TY_\w+, *\{[^}]*\}, *\d+, *(\d+),", src)
    with tempfile.TemporaryDirectory() as t:
        d = Path(t)
        ref = solo(0, d)
        zero = ref[0][0]
        lv = [int(r) for r in rows]
        print("CLASSIC      " + " ".join(f"{r[0] - zero:6.1f}" for r in ref))
        for k, name in enumerate(names):
            r = solo(k + 1, d)
            print(f"{name:12s} " + " ".join(f"{a[0] - zero:6.1f}" for a in r))
            print("   peak      " + " ".join(f"{a[1]:6.2f}" for a in r))
            print("   centre Hz " + " ".join(f"{a[2]:6.0f}" for a in r))
            print("   length s  " + " ".join(f"{a[3]:6.2f}" for a in r))
            print("   LEVEL     " + " ".join(f"{v:6d}" for v in lv[k * 11:k * 11 + 11]))
            for i in range(11):
                g = 10 ** ((TARGET[i] - (r[i][0] - zero)) / 20)
                v = round(lv[k * 11 + i] * g)
                if v > 127:
                    print(f"   ! slot {i + 1} wants LEVEL {v}")
                lv[k * 11 + i] = max(8, min(127, v))
    if "--set" in sys.argv:            # (the master COMP is in the way: run it two or three times)
        it = iter(lv)
        src = re.sub(r"(\{TY_\w+, *\{[^}]*\}, *\d+, *)\d+,", lambda m: f"{m[1]}{next(it):3d},", src)
        SRC.write_text(src)


main()
