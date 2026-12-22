"""Generate the clock's original 5x7 bitmap fonts. No external packages required."""
from pathlib import Path

GLYPHS = {
    " ": [0]*7, "!": [4,4,4,4,4,0,4], '"': [10,10,10,0,0,0,0],
    "#": [10,31,10,10,31,10,0], "$": [4,15,20,14,5,30,4],
    "%": [24,25,2,4,8,19,3], "&": [12,18,20,8,21,18,13], "'": [4,4,8,0,0,0,0],
    "(": [2,4,8,8,8,4,2], ")": [8,4,2,2,2,4,8], "*": [0,21,14,31,14,21,0],
    "+": [0,4,4,31,4,4,0], ",": [0,0,0,0,0,4,8], "-": [0,0,0,31,0,0,0],
    ".": [0,0,0,0,0,0,4], "/": [1,1,2,4,8,16,16],
    "0": [14,17,17,17,17,17,14], "1": [4,12,4,4,4,4,14],
    "2": [14,17,1,2,4,8,31], "3": [30,1,1,14,1,1,30],
    "4": [2,6,10,18,31,2,2], "5": [31,16,16,30,1,1,30],
    "6": [14,16,16,30,17,17,14], "7": [31,1,2,4,8,8,8],
    "8": [14,17,17,14,17,17,14], "9": [14,17,17,15,1,1,14],
    ":": [0,4,4,0,4,4,0], ";": [0,4,4,0,4,4,8],
    "<": [2,4,8,16,8,4,2], "=": [0,0,31,0,31,0,0], ">": [8,4,2,1,2,4,8],
    "?": [14,17,1,2,4,0,4], "@": [14,17,23,21,23,16,14],
    "A": [14,17,17,31,17,17,17], "B": [30,17,17,30,17,17,30],
    "C": [14,17,16,16,16,17,14], "D": [30,17,17,17,17,17,30],
    "E": [31,16,16,30,16,16,31], "F": [31,16,16,30,16,16,16],
    "G": [14,17,16,23,17,17,15], "H": [17,17,17,31,17,17,17],
    "I": [14,4,4,4,4,4,14], "J": [7,2,2,2,2,18,12],
    "K": [17,18,20,24,20,18,17], "L": [16,16,16,16,16,16,31],
    "M": [17,27,21,21,17,17,17], "N": [17,25,21,19,17,17,17],
    "O": [14,17,17,17,17,17,14], "P": [30,17,17,30,16,16,16],
    "Q": [14,17,17,17,21,18,13], "R": [30,17,17,30,20,18,17],
    "S": [15,16,16,14,1,1,30], "T": [31,4,4,4,4,4,4],
    "U": [17,17,17,17,17,17,14], "V": [17,17,17,17,17,10,4],
    "W": [17,17,17,21,21,21,10], "X": [17,17,10,4,10,17,17],
    "Y": [17,17,10,4,4,4,4], "Z": [31,1,2,4,8,16,31],
    "[": [14,8,8,8,8,8,14], "\\": [16,16,8,4,2,1,1], "]": [14,2,2,2,2,2,14],
    "^": [4,10,17,0,0,0,0], "_": [0,0,0,0,0,0,31], "`": [8,4,2,0,0,0,0],
    "a": [0,0,14,1,15,17,15], "b": [16,16,30,17,17,17,30],
    "c": [0,0,14,16,16,17,14], "d": [1,1,15,17,17,17,15],
    "e": [0,0,14,17,31,16,14], "f": [6,9,8,28,8,8,8],
    "g": [0,15,17,17,15,1,14], "h": [16,16,30,17,17,17,17],
    "i": [4,0,12,4,4,4,14], "j": [2,0,6,2,2,18,12],
    "k": [16,16,18,20,24,20,18], "l": [12,4,4,4,4,4,14],
    "m": [0,0,26,21,21,17,17], "n": [0,0,30,17,17,17,17],
    "o": [0,0,14,17,17,17,14], "p": [0,0,30,17,30,16,16],
    "q": [0,0,15,17,15,1,1], "r": [0,0,22,25,16,16,16],
    "s": [0,0,15,16,14,1,30], "t": [8,8,28,8,8,9,6],
    "u": [0,0,17,17,17,19,13], "v": [0,0,17,17,17,10,4],
    "w": [0,0,17,17,21,21,10], "x": [0,0,17,10,4,10,17],
    "y": [0,0,17,17,15,1,14], "z": [0,0,31,2,4,8,31],
    "{": [2,4,4,8,4,4,2], "|": [4,4,4,4,4,4,4], "}": [8,4,4,2,4,4,8],
    "~": [0,0,9,22,0,0,0],
}


def generate(name, pitch, gap, scale, first=32, last=126, fallback="lv_font_montserrat_24"):
    data = bytearray()
    descriptors = ["    {0},"]
    for code in range(first, last + 1):
        char = chr(code)
        rows = GLYPHS[char]
        columns = [col for col in range(5) if any(row & (1 << (4-col)) for row in rows)]
        left, right = (min(columns), max(columns)) if columns else (0, 2)
        # Fixed-width digits keep the clock steady as seconds change.
        if char.isdigit() or (name == "clock_pixel_time" and char == "-"):
            left, right = 0, 4
        width = (right-left+1)*scale*pitch-gap
        height = 7*scale*pitch-gap
        advance = (right-left+2)*scale*pitch
        if char == " ":
            descriptors.append(f"    {{.adv_w = {3*pitch*scale*16}}},")
            continue
        pixels = [0] * (width * height)
        for y in range(height):
            for x in range(width):
                bit_x = x // (pitch*scale) + left
                bit_y = y // (pitch*scale)
                if rows[bit_y] & (1 << (4-bit_x)) and x % pitch < pitch-gap and y % pitch < pitch-gap:
                    pixels[y*width+x] = 1
        offset = len(data)
        for start in range(0, len(pixels), 8):
            value = 0
            for bit, enabled in enumerate(pixels[start:start+8]):
                value |= enabled << (7-bit)
            data.append(value)
        descriptors.append(f"    {{.bitmap_index = {offset}, .adv_w = {advance*16}, .box_w = {width}, .box_h = {height}}},")
    lines = [f"static const uint8_t {name}_bitmap[] = {{"]
    for i in range(0, len(data), 20):
        lines.append("    " + ", ".join(f"0x{value:02x}" for value in data[i:i+20]) + ",")
    lines += ["};", f"static const lv_font_fmt_txt_glyph_dsc_t {name}_glyphs[] = {{", *descriptors, "};"]
    lines += [f"static const lv_font_fmt_txt_cmap_t {name}_cmap[] = {{{{",
              f"    .range_start = {first}, .range_length = {last-first+1}, .glyph_id_start = 1,",
              "    .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY,", "}};",
              f"static const lv_font_fmt_txt_dsc_t {name}_data = {{",
              f"    .glyph_bitmap = {name}_bitmap, .glyph_dsc = {name}_glyphs, .cmaps = {name}_cmap,",
              "    .cmap_num = 1, .bpp = 1, .bitmap_format = LV_FONT_FMT_TXT_PLAIN,", "};",
              f"const lv_font_t {name} = {{",
              "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,",
              f"    .line_height = {7*scale*pitch-gap}, .base_line = 0, .dsc = &{name}_data,",
              f"    .fallback = &{fallback},", "};", ""]
    return "\n".join(lines)


if __name__ == "__main__":
    output = Path(__file__).resolve().parents[1] / "main" / "clock_pixel_fonts.c"
    text = '// Generated by scripts/generate-pixel-fonts.py; original 5x7 glyphs.\n#include "clock_pixel_ui.h"\n\n'
    text += generate("clock_pixel_small", 3, 1, 1)
    text += generate("clock_pixel_title", 6, 2, 1)
    text += generate("clock_pixel_time", 9, 2, 4, 45, 58, "clock_pixel_small")
    output.write_text(text, encoding="utf-8", newline="\n")
    print(f"Generated {output.name}: {output.stat().st_size:,} bytes")
