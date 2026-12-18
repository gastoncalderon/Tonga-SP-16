#!/usr/bin/env python3
"""Convierte las imágenes generadas (fondo magenta) en los PNG con transparencia que se
incrustan en el plugin (carpeta Assets/). Uso: python3 Tools/process_assets.py <carpeta_con_imagenes>
Requiere: pillow, numpy."""
import os, sys
import numpy as np
from PIL import Image

SRC = sys.argv[1] if len(sys.argv) > 1 else "."
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets")
os.makedirs(OUT, exist_ok=True)

def load(name):
    return Image.open(os.path.join(SRC, name)).convert("RGB")

def key_magenta(im):
    a = np.asarray(im).astype(np.float32)
    R, G, B = a[..., 0], a[..., 1], a[..., 2]
    d = np.sqrt((255 - R) ** 2 + G ** 2 + (255 - B) ** 2)
    alpha = np.clip((d - 70.0) / (150.0 - 70.0), 0.0, 1.0)
    spill = np.maximum(0.0, np.minimum(R, B) - G)
    s = np.where(alpha < 0.999, 1.0, 0.0)
    R2, B2 = R - spill * s, B - spill * s
    out = np.stack([R2, G, B2, alpha * 255.0], axis=-1)
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA")

def crop_alpha(im, thr=40):
    a = np.asarray(im)[..., 3]
    ys, xs = np.where(a > thr)
    return im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))

def resize_w(im, w):
    return im.resize((w, max(1, round(im.height * w / im.width))), Image.LANCZOS)

def split_x(im, n, thr=40, min_gap=12):
    """Parte una imagen RGBA en n objetos separados horizontalmente (por huecos transparentes)."""
    a = np.asarray(im)[..., 3] > thr
    cols = a.any(axis=0)
    segs, start = [], None
    for x, v in enumerate(cols):
        if v and start is None: start = x
        if not v and start is not None:
            segs.append([start, x]); start = None
    if start is not None: segs.append([start, len(cols)])
    merged = []
    for s in segs:
        if merged and s[0] - merged[-1][1] < min_gap: merged[-1][1] = s[1]
        else: merged.append(s)
    merged = sorted(merged, key=lambda s: s[0] - s[1])[:n]
    merged = sorted(merged)
    return [crop_alpha(im.crop((s[0], 0, s[1], im.height))) for s in merged]

def save(im, name):
    p = os.path.join(OUT, name)
    im.save(p, optimize=True)
    print(f"{name:22s} {im.size}")

# Botones (reposo / presionado / encendido)
btns = split_x(key_magenta(load("Botones industriales sobre fondo magenta.png")), 3)
for nm, im in zip(["button_up", "button_down", "button_lit"], btns):
    save(resize_w(im, 384), nm + ".png")

# Pads
save(crop_alpha(key_magenta(load("Botón industrial negro sobre magenta.png"))).resize((192, 192), Image.LANCZOS), "pad_rest.png")
save(crop_alpha(key_magenta(load("Botón industrial de acero desgastado.png"))).resize((192, 192), Image.LANCZOS), "pad_active.png")
save(crop_alpha(key_magenta(load("Botón industrial metálico con brillo naranja.png"))).resize((192, 192), Image.LANCZOS), "pad_selected.png")

# Perilla y tornillo
save(crop_alpha(key_magenta(load("Perilla negra texturizada sobre fondo magenta.png"))).resize((256, 256), Image.LANCZOS), "knob.png")
save(crop_alpha(key_magenta(load("Cabeza de tornillo desgastada sobre magenta.png"))).resize((96, 96), Image.LANCZOS), "screw.png")

# Fader: tapa + ranura
parts = split_x(key_magenta(load("Fader metálico sobre fondo magenta.png")), 2)
thumb, slot = parts[0], parts[1]
save(resize_w(thumb, 192), "fader_thumb.png")
slot = slot.resize((64, 768), Image.LANCZOS)
save(slot, "fader_slot.png")

# Marco del LCD (el interior magenta queda transparente)
lcd = crop_alpha(key_magenta(load("Marco de pantalla magenta retro.png")))
lcd = resize_w(lcd, 1024)
save(lcd, "lcd_bezel.png")
a = np.asarray(lcd)[..., 3]
cy, cx = a.shape[0] // 2, a.shape[1] // 2
row, col = a[cy], a[:, cx]
def edges(line):
    solid = line > 128
    first = int(np.argmax(solid))                       # borde izquierdo del marco
    hole0 = first + int(np.argmax(~solid[first:]))      # empieza el hueco
    hole1 = hole0 + int(np.argmax(solid[hole0:]))       # termina el hueco
    return hole0, hole1
x0, x1 = edges(row); y0, y1 = edges(col)
print(f"LCD hole fractions: x {x0/lcd.width:.4f}-{x1/lcd.width:.4f}  y {y0/lcd.height:.4f}-{y1/lcd.height:.4f}  aspect {lcd.width/lcd.height:.3f}")

# Placas
save(resize_w(crop_alpha(key_magenta(load("Placa metálica desgastada sobre magenta.png"))), 512), "plate.png")
save(resize_w(crop_alpha(key_magenta(load("Placa metálica industrial desgastada.png"))), 1880), "logo_bar.png")

# Textura de fondo: se usa la original (ya es casi seamless; mezclarla con una copia desplazada
# le quita contraste y la deja borrosa). Cubre la ventana (960 x 640) sin necesidad de repetirse.
load("Textura de metal industrial envejecido.png").save(os.path.join(OUT, "metal_texture.jpg"), quality=90)
print("metal_texture.jpg")
