# Makes the mod-site images from docs/screenshots: python tools/make_store_images.py <repo folder>
# docs/store/banner.png (1920x1080), icon.png (512x512), gallery-*.png (1280x720). Needs Pillow and Windows fonts.
import sys, math
from PIL import Image, ImageDraw, ImageFilter, ImageFont

root = sys.argv[1]
shots = root + '/docs/screenshots/'
out = root + '/docs/store/'
VIOLET, PURPLE, MAGENTA, CORAL, ORANGE, YELLOW = (0x3b, 0x14, 0x6b), (0x7b, 0x20, 0x8f), (0xc9, 0x34, 0x9b), (0xf3, 0x6a, 0x78), (0xff, 0x9b, 0x55), (0xff, 0xb4, 0x58)
PAGE = (0x12, 0x08, 0x1f)
BOLD, REG = 'C:/Windows/Fonts/segoeuib.ttf', 'C:/Windows/Fonts/segoeui.ttf'


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def gradient(w, h, stops, vertical=False):
    img = Image.new('RGB', (w, h))
    d = ImageDraw.Draw(img)
    n = h if vertical else w
    for i in range(n):
        t = i / max(1, n - 1) * (len(stops) - 1)
        k = min(int(t), len(stops) - 2)
        c = lerp(stops[k], stops[k + 1], t - k)
        d.line([(0, i), (w, i)] if vertical else [(i, 0), (i, h)], fill=c)
    return img


def backdrop(w, h):
    """dark violet page with soft magenta and orange glows, like the menu at night"""
    bg = gradient(w, h, [PAGE, (0x22, 0x0c, 0x3d)], vertical=True).convert('RGBA')
    glow = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    g = ImageDraw.Draw(glow)
    g.ellipse([w * 0.55, -h * 0.35, w * 1.25, h * 0.55], fill=MAGENTA + (110,))
    g.ellipse([w * 0.70, h * 0.45, w * 1.30, h * 1.30], fill=ORANGE + (80,))
    g.ellipse([-w * 0.25, h * 0.55, w * 0.35, h * 1.35], fill=PURPLE + (120,))
    glow = glow.filter(ImageFilter.GaussianBlur(min(w, h) * 0.18))
    return Image.alpha_composite(bg, glow)


def rounded(img, r):
    m = Image.new('L', img.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, img.size[0] - 1, img.size[1] - 1], radius=r, fill=255)
    out = img.convert('RGBA')
    out.putalpha(m)
    return out


def place(canvas, shot, box_w, x, y, r=14):
    s = shot.resize((box_w, round(shot.size[1] * box_w / shot.size[0])), Image.LANCZOS)
    shadow = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle([x + 6, y + 14, x + s.size[0] + 6, y + s.size[1] + 14], radius=r, fill=(0, 0, 0, 150))
    canvas = Image.alpha_composite(canvas, shadow.filter(ImageFilter.GaussianBlur(18)))
    canvas.alpha_composite(rounded(s, r), (x, y))
    ImageDraw.Draw(canvas).rounded_rectangle([x, y, x + s.size[0] - 1, y + s.size[1] - 1], radius=r, outline=(0x5a, 0x2d, 0x8a, 255), width=2)
    return canvas


def logo(size):
    s = 4
    w = size * s
    g = gradient(w, w, [PURPLE, MAGENTA, ORANGE])
    img = rounded(g, int(w * 0.27))
    d = ImageDraw.Draw(img)
    f = ImageFont.truetype(BOLD, int(w * 0.48))
    b = d.textbbox((0, 0), 'VI', font=f)
    d.text(((w - (b[2] - b[0])) / 2 - b[0], (w - (b[3] - b[1])) / 2 - b[1]), 'VI', font=f, fill='white')
    return img.resize((size, size), Image.LANCZOS)


def text_gradient(canvas, xy, text, font):
    """text filled with the sunset gradient"""
    d = ImageDraw.Draw(canvas)
    b = d.textbbox(xy, text, font=font)
    mask = Image.new('L', canvas.size, 0)
    ImageDraw.Draw(mask).text(xy, text, font=font, fill=255)
    fill = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    fill.paste(gradient(b[2] - b[0], b[3] - b[1], [MAGENTA, CORAL, ORANGE, YELLOW]).convert('RGBA'), (b[0], b[1]))
    canvas.paste(fill, (0, 0), Image.composite(mask, Image.new('L', canvas.size, 0), Image.new('L', canvas.size, 255)))


# icon
logo(512).save(out + 'icon.png')

# banner 1920x1080: name and tagline on the left, the menu on the right
W, H = 1920, 1080
c = backdrop(W, H)
c = place(c, Image.open(shots + 'player.png').convert('RGB'), 1000, 860, 245, 18)
c.alpha_composite(logo(132), (110, 250))
d = ImageDraw.Draw(c)
text_gradient(c, (104, 400), 'VI Trainer', ImageFont.truetype(BOLD, 120))
d.text((110, 580), 'Single-player trainer for GTA VI', font=ImageFont.truetype(BOLD, 40), fill=(0xff, 0xf4, 0xee))
small = ImageFont.truetype(REG, 30)
for i, line in enumerate(['God mode · Noclip · Gravity gun', '329 vehicles · 106 weapons · Teleports', 'Free and open source']):
    d.text((112, 660 + i * 50), line, font=small, fill=(0xc3, 0xab, 0xd8))
d.rectangle([0, H - 10, W, H], fill=None)
c.paste(gradient(W, 8, [VIOLET, PURPLE, MAGENTA, CORAL, ORANGE, YELLOW]), (0, H - 8))
c.convert('RGB').save(out + 'banner.png', optimize=True)

# gallery 1280x720: each page centred on the backdrop
order = ['player', 'player-progress', 'weapons', 'vehicles', 'vehicles-controls', 'spawner', 'world', 'teleport']
for n, name in enumerate(order, 1):
    g = backdrop(1280, 720)
    g = place(g, Image.open(shots + name + '.png').convert('RGB'), 1080, 100, 40, 14)
    g.convert('RGB').save(out + 'gallery-%d-%s.png' % (n, name), optimize=True)
print('ok')
