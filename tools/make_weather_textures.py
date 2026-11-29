# Genera las texturas de lluvia y nieve (sin recursos de terceros). Uso: python3 tools/make_weather_textures.py [carpeta]
from PIL import Image, ImageDraw, ImageFilter
import random, sys, os
out = sys.argv[1] if len(sys.argv) > 1 else "/Volumes/SSD/Weather-Setup"
os.makedirs(out, exist_ok=True)
random.seed(7)
W, H = 256, 512
# rayas finas que se afinan en la cola (cabeza brillante, estela suave), anchos y largos variados y algo de neblina de gotas lejanas
import math
im = Image.new('L', (W, H), 0); px = im.load()
def streak(x, y, L, a, w):
    for t in range(int(L)):
        f = t / L; v = a * (f ** 0.7) * (1 - f) ** 0.25 * (0.25 + 0.75 * f)   # cola tenue -> cabeza fuerte
        for dx in range(-int(w), int(w) + 1):
            k = max(0.0, 1 - abs(dx) / (w + 0.6))
            xx = (int(x) + dx) % W
            for yy in (int(y + t) % H,):
                px[xx, yy] = min(255, px[xx, yy] + int(v * k))
for i in range(170):
    streak(random.uniform(0, W), random.uniform(0, H), random.uniform(28, 120), random.randint(70, 230), random.choice([0.4, 0.5, 0.5, 0.8, 1.1]))
for i in range(260):
    streak(random.uniform(0, W), random.uniform(0, H), random.uniform(10, 40), random.randint(30, 90), 0.4)
im = im.filter(ImageFilter.GaussianBlur(0.5)).transpose(Image.FLIP_TOP_BOTTOM)   # la cabeza (abajo en el mundo) lleva el brillo
Image.merge('RGBA', (im, im, im, im)).save(os.path.join(out, 'T_Rain.png'))
S = 512
im = Image.new('L', (S, S), 0); d = ImageDraw.Draw(im)
for i in range(420):
    x = random.uniform(0, S); y = random.uniform(0, S); r = random.choice([1.2, 1.5, 2, 2, 2.5, 3, 4]); a = random.randint(120, 255)
    for ox in (-S, 0, S):
        for oy in (-S, 0, S):
            d.ellipse([x + ox - r, y + oy - r, x + ox + r, y + oy + r], fill=a)
im = im.filter(ImageFilter.GaussianBlur(1.1))
Image.merge('RGBA', (im, im, im, im)).save(os.path.join(out, 'T_Snow.png'))
Image.new('RGBA', (4, 4), (0, 0, 0, 0)).save(os.path.join(out, 'T_WeatherDefault.png'))
print("weather textures ->", out)
# partícula suave (salpicaduras, barro, nieve, polvo) y huella de neumático con tacos (rodadas)
P = 128
im = Image.new('L', (P, P), 0); d = ImageDraw.Draw(im)
for r in range(P // 2, 0, -1):
    v = int(255 * (1 - (r / (P / 2))) ** 1.6); d.ellipse([P / 2 - r, P / 2 - r, P / 2 + r, P / 2 + r], fill=v)
for i in range(30):   # algo de textura irregular
    x = random.uniform(30, 98); y = random.uniform(30, 98); rr = random.uniform(4, 12)
    d.ellipse([x - rr, y - rr, x + rr, y + rr], fill=random.randint(150, 255))
im = im.filter(ImageFilter.GaussianBlur(4))
Image.merge('RGBA', (im, im, im, im)).save(os.path.join(out, 'T_Puff.png'))
RW, RH = 128, 256
im = Image.new('L', (RW, RH), 0); d = ImageDraw.Draw(im)
for k in range(8):   # tacos en V cada 32 px
    y = k * 32
    d.polygon([(8, y + 4), (60, y + 16), (60, y + 26), (8, y + 14)], fill=255)
    d.polygon([(120, y + 4), (68, y + 16), (68, y + 26), (120, y + 14)], fill=255)
edge = Image.new('L', (RW, RH), 0); de = ImageDraw.Draw(edge)
for x in range(RW):
    t = min(x, RW - 1 - x) / 14.0
    de.line([(x, 0), (x, RH)], fill=int(255 * min(1.0, t)))
from PIL import ImageChops
base = Image.new('L', (RW, RH), 150)
im = ImageChops.multiply(ImageChops.lighter(base, im), edge).filter(ImageFilter.GaussianBlur(1.5))
Image.merge('RGBA', (im, im, im, im)).save(os.path.join(out, 'T_Rut.png'))
print("fx textures ->", out)
