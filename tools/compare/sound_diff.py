"""Vergleicht den mitgeschriebenen Ton beider Fassungen (siehe sound.sh): python tools/compare/sound_diff.py <Ordner> ..."""
import struct, sys
from pathlib import Path
import numpy as np
RATE, CHUNK = 44100, 4410


def godot_sound(path):
    data = path.read_bytes()
    at = data.index(b"strf", data.index(b"auds")) + 8
    _, channels, rate, _, _, bits = struct.unpack_from("<HHIIHH", data, at)
    at, parts = data.index(b"movi") + 4, []
    while at + 8 <= len(data):
        kind, size = data[at:at + 4], struct.unpack_from("<I", data, at + 4)[0]
        if kind == b"01wb": parts.append(data[at + 8:at + 8 + size])
        elif kind != b"00db" and kind != b"00dc": break
        at += 8 + size + (size & 1)
    raw = np.frombuffer(b"".join(parts), "<i2" if bits == 16 else "<i4")
    return raw.reshape(-1, channels)[:, :2] / 2.0 ** (bits - 1), rate


def shift_of(a, b, reach):
    """Um wie viele Abtastwerte b spaeter kommt als a."""
    size = 1 << (len(a) + len(b)).bit_length()
    c = np.fft.irfft(np.fft.rfft(b, size) * np.conj(np.fft.rfft(a, size)), size)
    order = np.r_[np.arange(-reach, 0), np.arange(0, reach + 1)]
    return int(order[np.argmax(c[order])])


for folder in map(Path, sys.argv[1:]):
    g, rate = godot_sound(folder / "film.avi")
    c = np.fromfile(folder / "ton.raw", "<f4").reshape(-1, 2).astype(float)
    print(f"{folder.name}: Godot {len(g) / rate:.2f} s bei {rate} Hz, C++ {len(c) / RATE:.2f} s; Spitze {abs(g).max():.3f} / {abs(c).max():.3f}")
    if rate != RATE: g = np.stack([np.interp(np.arange(int(len(g) * RATE / rate)) * rate / RATE, np.arange(len(g)), g[:, s]) for s in (0, 1)], 1)
    lag = shift_of(c[:, 0], g[:, 0], RATE // 2)
    print(f"  Versatz {lag} Abtastwerte ({lag / RATE * 60:.2f} Bilder)")
    row, quiet, bad = "", 0, []
    for at in range(CHUNK, min(len(c), len(g) - lag) - CHUNK, CHUNK):
        a = c[at:at + CHUNK, 0]
        # Jeder Klang beginnt in Godot an einer Puffergrenze: je Abschnitt darf die Lage um zwei Bilder schwanken
        window = g[max(at + lag - 1500, 0):at + lag + CHUNK + 1500, 0]
        if abs(a).max() < 1e-3 and abs(window[1500:-1500]).max() < 1e-3: quiet += 1; row += "_"; continue
        s = np.fft.irfft(np.fft.rfft(window, 16384) * np.conj(np.fft.rfft(a, 16384)), 16384)[:3001]
        best = window[int(np.argmax(s)):][:CHUNK]
        rest = np.sqrt(np.mean((a[:len(best)] - best) ** 2)) / max(np.sqrt(np.mean(best ** 2)), 1e-4)
        row += "=" if rest < 0.05 else "~" if rest < 0.35 else "X"
        if rest >= 0.35: bad.append(round(at / RATE, 1))
    print(f"  Zehntelsekunden: gleich {row.count('=')}, aehnlich {row.count('~')}, anders {len(bad)}, beide still {quiet}")
    if bad: print("  anders bei s:", bad[:40])
    Path(folder / "ton.txt").write_text(row)
