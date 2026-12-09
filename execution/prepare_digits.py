"""Rasterize the bundled OFL font to tightly packed, fixed-height digit masks."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 40, 64

def main():
    font = ImageFont.truetype(str(ROOT / "assets/fonts/BebasNeue-Regular.ttf"), 96)
    rows = []
    for digit in "0123456789":
        left, top, right, bottom = font.getbbox(digit)
        glyph = Image.new("L", (right-left, bottom-top))
        ImageDraw.Draw(glyph).text((-left,-top), digit, fill=255, font=font)
        glyph = glyph.crop(glyph.getbbox())
        width = round(glyph.width * HEIGHT / glyph.height)
        glyph = glyph.resize((width,HEIGHT), Image.Resampling.LANCZOS)
        assert width <= WIDTH
        cell = Image.new("L", (WIDTH,HEIGHT))
        cell.paste(glyph, ((WIDTH-width)//2,0))
        rows.append(cell.point(lambda p:255 if p>=128 else 0, mode="1").tobytes())
    source = ["#pragma once", "#include <stdint.h>", f"enum {{ GLYPH_WIDTH = {WIDTH}, GLYPH_HEIGHT = {HEIGHT} }};",
              f"static const uint8_t DIGITS[10][{WIDTH*HEIGHT//8}] = {{"]
    for digit in rows:
        source.append(" {")
        for i in range(0,len(digit),16):
            source.append("  " + ", ".join(f"0x{b:02x}" for b in digit[i:i+16]) + ",")
        source.append(" },")
    source.append("};")
    (ROOT / "watchface/src/c/digits.h").write_text("\n".join(source)+"\n")

if __name__ == "__main__":
    main()
