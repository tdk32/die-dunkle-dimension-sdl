"""Vergleicht die Bildschirmfotos beider Fassungen; bei Abweichungen entsteht ein Bogen Godot | C++ | Unterschied."""
import glob
import os
import sys

from PIL import Image, ImageChops

base = sys.argv[1]
rows, equal, missing, names = [], 0, 0, sorted(os.path.basename(p) for p in glob.glob(base + "/godot/*.png"))
for name in names:
    a = Image.open(f"{base}/godot/{name}").convert("RGB")
    try:
        b = Image.open(f"{base}/cpp/{name}").convert("RGB")
    except OSError:
        missing += 1; continue
    if a.size != b.size:
        print(f"  {name}: Groesse {a.size} gegen {b.size}"); continue
    d = ImageChops.difference(a, b)
    mask = d.convert("L").point(lambda v: 255 if v else 0)
    n = mask.histogram()[255]
    if n == 0:
        equal += 1
    else:
        if len(rows) < 6:
            print(f"  {name}: {n} Punkte anders, Bereich {mask.getbbox()}, groesster Abstand {max(x[1] for x in d.getextrema())}")
        rows.append((a, b, mask.convert("RGB")))
for path in sorted(glob.glob(base + "/godot/*.json")):
    name = os.path.basename(path)
    with open(path, "rb") as f:
        a = f.read()
    b = open(f"{base}/cpp/{name}", "rb").read() if os.path.exists(f"{base}/cpp/{name}") else b""
    print(f"  Spielstand {name}: " + ("Byte fuer Byte gleich" if a == b else "VERSCHIEDEN"))
print(f"{os.path.basename(base)}: {equal} von {len(names)} Bildern gleich" + (f", {missing} fehlen in C++" if missing else ""))
if rows:
    sheet = Image.new("RGB", (3 * 324, 204 * len(rows)), (90, 0, 90))
    for y, row in enumerate(rows):
        for x, picture in enumerate(row):
            sheet.paste(picture, (x * 324, y * 204))
    sheet.save(base + "/abweichung.png")
