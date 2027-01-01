"""Chinese and Japanese letters of 10 pixels for the game, from the free font
Fusion Pixel (SIL Open Font License 1.1). Runs on GitHub Actions (letras.yml).

  python tools/letras.py FOLDER_OF_THE_FONT

Leaves media/idiomas/letras-zh.txt and letras-ja.txt: the letters that
textos.tsv uses and the most common ones, for what people write.
Each line: code, width, height, top, advance, rows of 16 dots in hexadecimal.
"""
import glob, sys
from PIL import Image, ImageDraw, ImageFont

def common(codec, first, last):
    out = set()
    for a in range(first, last + 1):
        for b in range(0xA1, 0xFF):
            try: out.add(bytes([a, b]).decode(codec))
            except UnicodeDecodeError: pass
    return out

rows = [l.rstrip("\r\n").split("\t") for l in open("media/idiomas/textos.tsv", encoding="utf-8") if l.strip() and not l.startswith("#")]
for code, column, names, extra in (("zh", 4, ("zh_hans", "zh-hans", "zh_cn"), common("gb2312", 0xA1, 0xA3) | common("gb2312", 0xB0, 0xD7)), ("ja", 5, ("ja",), common("euc_jp", 0xA1, 0xA5) | common("euc_jp", 0xB0, 0xCF))):
    files = [f for n in names for f in glob.glob(f"{sys.argv[1]}/**/*proportional-{n}.ttf", recursive=True)]
    font = ImageFont.truetype(files[0], 10); ascent, _ = font.getmetrics(); empty = font.getmask("\uFFFF", "1"); lost = []; lines = []
    used = {c for r in rows if len(r) > column for c in r[column]} | set("中文日本語")
    for c in sorted(used | extra):
        if ord(c) < 256 or ord(c) > 0xFFFF: continue
        box = font.getbbox(c, mode="1", anchor="ls"); wide = round(font.getlength(c, mode="1"))
        if box[2] <= box[0] or box[3] <= box[1]:
            if c == "\u3000": lines.append(f"{ord(c):x} 0 0 0 {wide}")
            elif c in used: lost.append(c)
            continue
        w, h = min(16, box[2] - box[0]), min(12, box[3] - box[1]); img = Image.new("1", (w, h)); ImageDraw.Draw(img).text((-box[0], -box[1]), c, fill=1, font=font, anchor="ls")
        dots = [sum(1 << (15 - x) for x in range(w) if img.getpixel((x, y))) for y in range(h)]
        if c not in used and font.getmask(c, "1").getbbox() == empty.getbbox() and bytes(font.getmask(c, "1")) == bytes(empty): continue
        if c in used and bytes(font.getmask(c, "1")) == bytes(empty): lost.append(c)
        lines.append(f"{ord(c):x} {w} {h} {9 + box[1]} {max(wide, w)} " + " ".join(f"{d:x}" for d in dots))
    open(f"media/idiomas/letras-{code}.txt", "w", encoding="ascii", newline="\n").write("\n".join(lines) + "\n")
    print(code, files[0], "ascent", ascent, "letters", len(lines), "used", len(used), "lost", "".join(lost))
