"""libpng 1.2.15 (screenshots, custom map pictures): src/external/libpng-1.2.15"""
import random
import struct
import zlib

from libfixtures import CRT, Scene, cases, file

rng = random.Random(1215)
GRAY, RGB, PALETTE, GRAY_ALPHA, RGBA = 0, 2, 3, 4, 6
CHANNELS = {GRAY: 1, RGB: 3, PALETTE: 1, GRAY_ALPHA: 2, RGBA: 4}
# png_struct's members that the scenes set because the game's libpng hasn't got the function for it, and png_info's
MODE, FLAGS, TRANSFORMATIONS, FILLER_VALUE, BACKGROUND_TYPE, BACKGROUND_GAMMA, BACKGROUND_COLOR, GAMMA_SHIFT = \
    332, 336, 340, 606, 608, 612, 616, 656
GAMMA_VALUE, SCREEN_GAMMA, SIG_BIT, SHIFT_BITS, CHUNK_COUNT, CHUNK_LIST, TO_GRAY, MNG = \
    660, 664, 720, 725, 1016, 1024, 1034, 1040
DITHER_LOOKUP, DITHER_INDEX = 912, 920
BGR, INTERLACE, PACK, SHIFT, SWAP_BYTES, INVERT_MONO, DITHER, BACKGROUND, BACKGROUND_EXPAND = \
    1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100
STRIP_16, TO_RGBA, EXPAND, GAMMA, TO_RGB, FILLER, PACKSWAP, SWAP_ALPHA, STRIP_ALPHA, INVERT_ALPHA = \
    0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000, 0x10000, 0x20000, 0x40000, 0x80000
RGB_TO_GRAY, RGB_TO_GRAY_WARN, RGB_TO_GRAY_ERROR, EXPAND_TRNS = 0x600000, 0x400000, 0x200000, 0x2000000
FILLER_AFTER = 0x80


# --- pictures
def chunk(name, data=b"", crc=None):
    crc = zlib.crc32(name + data) if crc is None else crc
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", crc)


def row_bytes(width, bits):
    return (width * bits + 7) // 8


def filtered(rows, bpp, filters):
    out, before = b"", bytes(len(rows[0]))
    for y, row in enumerate(rows):
        f = filters[y % len(filters)]
        line = bytearray()
        for i, v in enumerate(row):
            a, b, c = row[i - bpp] if i >= bpp else 0, before[i], before[i - bpp] if i >= bpp else 0
            p = a + b - c
            paeth = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            line.append((v - (0, a, b, (a + b) // 2, paeth, 0)[f]) & 0xFF)
        out, before = out + bytes([f]) + bytes(line), row
    return out


def pixels(width, height, bits, gray=False):
    """Rows with runs, slopes and noise; `gray`: with equal colours in places."""
    rows = []
    for y in range(height):
        n = row_bytes(width, bits)
        k = (y // 2) % 3
        rows.append(bytes([y * 17 & 0xFF]) * n if k == 0 else bytes((y * 9 + x * 5) & 0xFF for x in range(n)) if k == 1
                    else bytes(rng.getrandbits(8) for _ in range(n)))
    return rows


ADAM7 = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))


def png(color, depth, width=13, height=9, interlace=0, before=(), middle=(), after=(), filters=(0, 1, 2, 3, 4),
        header=None, data=None, colors=None, split=70, end=True):
    bits, body = CHANNELS[color] * depth, b""
    for x0, y0, dx, dy in ADAM7 if interlace else ((0, 0, 1, 1),):
        w, h = (width - x0 + dx - 1) // dx, (height - y0 + dy - 1) // dy
        if w and h:
            body += filtered(pixels(w, h, bits), max(1, bits // 8), filters)
    body = zlib.compress(body) if data is None else data
    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header or struct.pack(">IIBBBBB", width, height, depth, color, 0, 0, interlace))
    out += b"".join(before)
    if color == PALETTE or colors:
        out += chunk(b"PLTE", bytes((i * k) & 0xFF for i in range(colors or 1 << depth) for k in (3, 7, 11)))
    out += b"".join(middle)
    out += b"".join(chunk(b"IDAT", body[i:i + split]) for i in range(0, len(body), split))
    return out + b"".join(after) + (chunk(b"IEND") if end else b"")


CHRM = struct.pack(">8I", 31270, 32900, 64000, 33000, 30000, 60000, 15000, 6000)
TEXT = [chunk(b"tEXt", b"Title\0A picture"), chunk(b"tEXt", b"Empty\0"), chunk(b"tEXt", b"NoEnd"),
        chunk(b"zTXt", b"Comment\0\0" + zlib.compress(b"many words, " * 30)), chunk(b"zTXt", b"Odd\0\x07abc"),
        chunk(b"zTXt", b"Broken\0\0" + b"\x78\x9c\xff\xff\xff\xff"), chunk(b"zTXt", b"NoEnd")]
PCAL = b"depth\0" + struct.pack(">iiBB", -5, 70000, 1, 3) + b"m\0" + b"1.5\0" + b"2e3\0" + b"-7"
SPLT = b"few\0\x08" + b"".join(struct.pack(">4BH", i, 2 * i, 3 * i, 255 - i, i * 100) for i in range(5))
SPLT16 = b"few16\0\x10" + b"".join(struct.pack(">5H", i, 200 * i, 3 * i, 65535 - i, i * 100) for i in range(4))
PROFILE = struct.pack(">I", 132) + bytes(range(128))
ICCP = b"profile\0\0" + zlib.compress(PROFILE)
TIME = struct.pack(">HBBBBB", 2014, 11, 18, 12, 34, 56)
EARLY = [chunk(b"gAMA", struct.pack(">I", 45455)), chunk(b"cHRM", CHRM), chunk(b"sBIT", b"\5\6\5\4"[:3])]
LATE = [chunk(b"bKGD", struct.pack(">3H", 10, 20, 30)), chunk(b"pHYs", struct.pack(">IIB", 2835, 2836, 1)),
        chunk(b"oFFs", struct.pack(">iiB", -4, 90, 0)), chunk(b"sCAL", b"\1" + b"2.5\0" + b"0.125"),
        chunk(b"tIME", TIME), chunk(b"pCAL", PCAL), chunk(b"sPLT", SPLT), chunk(b"sPLT", SPLT16),
        chunk(b"teSt", b"unknown to it"), *TEXT]


def poke(w, p, offset, form, *values):
    w.write(p + offset, struct.pack("<" + form, *values))


def reading(data, transformations=0, flags=0, set_up=None, image=False, display=False, setters=(), rows=None, sig=0,
            version="1.2.15", finish=True):
    """Read a picture as the game does, with the transformations asked for."""
    def play(w, call):
        p = call("png_create_read_struct", [w.cstr(version), 0, 0, 0])
        w.m.jumps = {}  # that function has returned: an error from here on ends the scene
        if not p:
            return
        info = call("png_create_info_struct", [p])
        call("png_set_read_fn", [p, file(w, data[sig:]), 0])
        if sig:
            call("png_set_sig_bytes", [p, sig])
        if set_up == "keep":
            names = w.alloc(b"teSt\3" + b"sPLT\1" + b"npTc\2")
            poke(w, p, CHUNK_COUNT, "i", 3)
            poke(w, p, CHUNK_LIST, "Q", names)
            poke(w, p, FLAGS, "I", w.m.u64(p + FLAGS) & 0xFFFFFFFF | 0x8000)
        if set_up == "forgiving":
            poke(w, p, FLAGS, "I", w.m.u64(p + FLAGS) & 0xFFFFFFFF | flags)
        if set_up == "mng":
            poke(w, p, MNG, "I", 5)
        call("png_read_info", [p, info])
        for get in ("png_get_image_width", "png_get_image_height", "png_get_bit_depth", "png_get_color_type",
                    "png_get_channels"):
            call(get, [p, info])
        call("png_get_text", [p, info, w.alloc(8), w.alloc(8)])
        for name, *args in setters:
            call(name, [p, *args])
        now = w.m.u64(p + TRANSFORMATIONS) & 0xFFFFFFFF
        poke(w, p, TRANSFORMATIONS, "I", now | transformations)
        if set_up not in ("keep", "forgiving"):
            poke(w, p, FLAGS, "I", w.m.u64(p + FLAGS) & 0xFFFFFFFF | flags)
        if callable(set_up):
            set_up(w, p)
        height = struct.unpack("<I", w.read(info + 4, 4))[0]
        if image:
            lines = [w.alloc(0x400) for _ in range(height)]
            call("png_read_image", [p, w.alloc(struct.pack(f"<{height}Q", *lines))])
        else:
            line, shown = w.alloc(0x400), w.alloc(0x400) if display else 0
            passes = call("png_set_interlace_handling", [p], "u32") if set_up != "raw" else 1
            for _ in range(rows if rows is not None else passes * height):
                call("png_read_row", [p, line, shown])
        if finish:
            box = w.alloc(struct.pack("<QQ", p, info))
            call("png_destroy_read_struct", [box, box + 8, 0])
    return Scene(play)


def background(kind, depth, color=(3, 40, 90, 150, 99), file_gamma=0.45, screen=2.2, own=0.7):
    def set_up(w, p):
        poke(w, p, BACKGROUND_TYPE, "B", kind)
        poke(w, p, BACKGROUND_GAMMA, "f", own)
        poke(w, p, BACKGROUND_COLOR, "BxHHHH", color[0], *(v & (1 << depth) - 1 for v in color[1:]))
        poke(w, p, GAMMA_VALUE, "ff", file_gamma, screen)
        poke(w, p, SIG_BIT, "5B", 7, 6, 5, 7, 7)
    return set_up


def gammas(file_gamma, screen, significant=(7, 7, 7, 7, 7)):  # few significant bits: small tables for 16-bit pictures
    def set_up(w, p):
        poke(w, p, GAMMA_VALUE, "ff", file_gamma, screen)
        poke(w, p, TO_GRAY, "HHH", 6968, 23434, 2366)
        poke(w, p, SIG_BIT, "5B", *significant)
    return set_up


def dithering(w, p):
    poke(w, p, DITHER_LOOKUP, "QQ", w.alloc(bytes(rng2.getrandbits(5) for _ in range(1 << 15))),
         w.alloc(bytes(255 - i for i in range(256))))


rng2 = random.Random(5)
KINDS = [(GRAY, 1), (GRAY, 2), (GRAY, 4), (GRAY, 8), (GRAY, 16), (RGB, 8), (RGB, 16), (PALETTE, 1), (PALETTE, 2),
         (PALETTE, 4), (PALETTE, 8), (GRAY_ALPHA, 8), (GRAY_ALPHA, 16), (RGBA, 8), (RGBA, 16)]
LETTER = {GRAY: "gray", RGB: "rgb", PALETTE: "pal", GRAY_ALPHA: "ga", RGBA: "rgba"}


def trns(color):
    data = {GRAY: b"\0\1", RGB: struct.pack(">3H", 17, 17, 17), PALETTE: b"\0\x80\xFF\x40"}.get(color)
    return [chunk(b"tRNS", data[:2] if data and color == PALETTE else data)] if data else []


def read_scenes():
    s = {}
    for color, depth in KINDS:
        k, t = f"{LETTER[color]}{depth}", trns(color)
        plain, laced = png(color, depth, middle=t), png(color, depth, width=21, interlace=1, middle=t)
        s[k] = reading(plain)
        s[k + "_laced"] = reading(laced, display=True)
        s[k + "_expand"] = reading(plain, EXPAND | STRIP_16 | TO_RGB)
        s[k + "_expandlaced"] = reading(laced, EXPAND | EXPAND_TRNS | FILLER, FILLER_AFTER)
        s[k + "_unpack"] = reading(plain, PACK | INVERT_MONO | SWAP_ALPHA | INVERT_ALPHA | BGR | SWAP_BYTES)
        s[k + "_swap"] = reading(laced, PACKSWAP | SHIFT | STRIP_ALPHA, 0x400000, gammas(0, 0, (3, 4, 5, 3, 2)), image=True)
        s[k + "_gamma"] = reading(plain, GAMMA | EXPAND, set_up=gammas(0.45, 2.2 if depth < 16 else 1.1, (7, 7, 9, 10, 7)))
        s[k + "_gammalow"] = reading(plain, GAMMA | STRIP_16, set_up=gammas(0.45, 1.6, (5, 6, 5, 4, 3)))
        s[k + "_togray"] = reading(plain, RGB_TO_GRAY_WARN | EXPAND, set_up=gammas(0.45, 1.1))
        s[k + "_tograyflat"] = reading(plain, RGB_TO_GRAY_WARN | FILLER, set_up=gammas(0, 0),
                                       setters=[("png_set_filler", 0x1234, depth & 1)])
        s[k + "_back"] = reading(plain, BACKGROUND, set_up=background(1, depth))
        for n in (0, 1, 2, 3):
            s[f"{k}_back{n}"] = reading(plain, BACKGROUND | GAMMA | (EXPAND | BACKGROUND_EXPAND) * (n & 1) | TO_RGB * (n == 2),
                                        set_up=background(n, depth, (1, 1, 1, 1, 1) if n == 0 else (1, 40, 90, 150, 99)))
    s["gray8_bit_trans"] = reading(png(GRAY, 1, middle=trns(GRAY)), EXPAND | BACKGROUND | BACKGROUND_EXPAND, set_up=background(1, 1))
    s["rgb8_dither"] = reading(png(RGB, 8), DITHER, set_up=dithering)
    s["rgba8_dither"] = reading(png(RGBA, 8), DITHER, set_up=dithering)
    s["pal8_dither"] = reading(png(PALETTE, 8), DITHER, set_up=dithering)
    s["rgb8_strict"] = reading(png(RGB, 8), RGB_TO_GRAY_ERROR, set_up=gammas(0, 0))
    s["setters"] = reading(png(RGB, 16), 0, setters=[("png_set_bgr",), ("png_set_swap",), ("png_set_strip_alpha",),
                                                      ("png_set_filler", 0xAABB, 1)])
    s["setters2"] = reading(png(GRAY, 8), 0, setters=[("png_set_filler", 0xAABB, 0)])
    for k, color, depth in (("mng", RGB, 8), ("mng16", RGB, 16), ("mnga", RGBA, 8), ("mnga16", RGBA, 16)):
        s[k] = reading(png(color, depth, header=struct.pack(">IIBBBBB", 13, 9, depth, color, 0, 64, 0)), set_up="mng", sig=8)
    s["chunks"] = reading(png(RGB, 8, before=EARLY, middle=LATE))
    s["chunks_kept"] = reading(png(RGB, 8, before=EARLY, middle=LATE + [chunk(b"npTc", b"x" * 9)]), set_up="keep")
    s["chunks_twice"] = reading(png(RGB, 8, before=EARLY * 2, middle=LATE * 2))
    s["chunks_late"] = reading(png(RGB, 8, middle=[chunk(b"PLTE", b"abcdef")] + EARLY + [chunk(b"hIST", b"\0\1\0\2")] + LATE))
    s["srgb"] = reading(png(RGB, 8, before=[chunk(b"sRGB", b"\1"), *EARLY, chunk(b"iCCP", ICCP), chunk(b"sRGB", b"\1")]))
    s["srgb_after"] = reading(png(RGB, 8, before=[chunk(b"gAMA", struct.pack(">I", 99000)), chunk(
        b"cHRM", struct.pack(">8I", *(5000 * i for i in range(1, 9)))), chunk(b"sRGB", b"\2")]))
    s["iccp"] = reading(png(RGBA, 8, before=[chunk(b"iCCP", ICCP)]))
    s["odd_iccp"] = reading(png(RGBA, 8, before=[
        chunk(b"iCCP", b"name\0\5" + zlib.compress(PROFILE)), chunk(b"iCCP", b"n\0\0" + zlib.compress(b"ab")),
        chunk(b"iCCP", b"n\0\0" + zlib.compress(b"\0\0\xFF\xFF" + PROFILE[4:])), chunk(b"iCCP", b"noend"),
        chunk(b"iCCP", b"n\0\0" + zlib.compress(struct.pack(">I", 90) + PROFILE[4:]))]))
    s["pal_chunks"] = reading(png(PALETTE, 4, before=EARLY, middle=[
        chunk(b"hIST", struct.pack(">16H", *range(16))), chunk(b"tRNS", b"\1\2\3"), chunk(b"bKGD", b"\3")] + LATE))
    s["pal_odd"] = reading(png(PALETTE, 4, before=[chunk(b"tRNS", b"\1"), chunk(b"hIST", b"\1"), chunk(b"bKGD", b"\1")], middle=[
        chunk(b"tRNS", bytes(40)), chunk(b"hIST", b"\1\2"), chunk(b"bKGD", b"\x7F"), chunk(b"bKGD", b"")]))
    s["gray_chunks"] = reading(png(GRAY, 8, before=[chunk(b"sBIT", b"\5")], middle=[
        chunk(b"bKGD", b"\0\x44"), chunk(b"tRNS", b"\0\7"), chunk(b"tRNS", b"\0\7"), chunk(b"PLTE", b"abc")]))
    s["ga_chunks"] = reading(png(GRAY_ALPHA, 8, before=[chunk(b"sBIT", b"\5\3")], middle=[chunk(b"tRNS", b"\0\7")]))
    s["rgba_chunks"] = reading(png(RGBA, 8, before=[chunk(b"sBIT", b"\5\3\4\6")], middle=[chunk(b"PLTE", b"abc")]))
    s["rgb_odd"] = reading(png(RGB, 8, before=[
        chunk(b"gAMA", b"\0\0\0\0"), chunk(b"gAMA", b"\0"), chunk(b"cHRM", b"abc"), chunk(b"sBIT", b"\1"), chunk(b"sRGB", b"\1\2"),
        chunk(b"sRGB", b"\x09")], middle=[
        chunk(b"tRNS", b"\1"), chunk(b"PLTE", b"ab"), chunk(b"PLTE", b"abc"), chunk(b"PLTE", b"abc" * 300), chunk(b"bKGD", b"\1"),
        chunk(b"pHYs", b"\1"), chunk(b"oFFs", b"\1"), chunk(b"tIME", b"\1"), chunk(b"sCAL", b"\1abc\0" + b"1"),
        chunk(b"sCAL", b"\1" + b"1\0x"), chunk(b"sCAL", b"\1" + b"1"), chunk(b"sCAL", b"\1-1\0" + b"2"),
        chunk(b"pCAL", b"p\0abc"), chunk(b"pCAL", b"p\0" + struct.pack(">iiBB", 1, 2, 0, 3) + b"u\0"),
        chunk(b"pCAL", b"p\0" + struct.pack(">iiBB", 1, 2, 9, 2) + b"u\0" + b"1\0" + b"2"),
        chunk(b"pCAL", b"p\0" + struct.pack(">iiBB", 1, 2, 2, 4) + b"u\0" + b"1\0" + b"2"),
        chunk(b"sPLT", b"noend"), chunk(b"sPLT", b"n\0\x08abc")]))
    for i, n in enumerate((b"gAMA", b"cHRM", b"sRGB", b"iCCP", b"sBIT", b"PLTE", b"tRNS", b"bKGD", b"hIST", b"pHYs", b"oFFs",
                           b"pCAL", b"sCAL", b"tIME", b"tEXt", b"zTXt", b"sPLT", b"teSt")):
        bad = chunk(n, {b"PLTE": b"abc", b"gAMA": b"\0\0\1\1", b"cHRM": CHRM, b"tIME": TIME}.get(n, b"\1\2\3\4\5\6\7\0\0"), 5)
        s[f"crc_{n.decode()}"] = reading(png(RGB, 8, before=[bad]))
        s[f"first_{n.decode()}"] = reading(b"\x89PNG\r\n\x1a\n" + bad)
        color = RGB if i % 2 else PALETTE
        s[f"behind_{n.decode()}"] = reading(png(color, 8, middle=[chunk(b"IDAT", b""), bad]))
    s["header_crc"] = reading(png(RGB, 8)[:29] + b"abcd" + png(RGB, 8)[33:])
    s["crc_data"] = reading(png(RGB, 8, split=30)[:-16] + b"\1" + png(RGB, 8)[-15:])
    s["forgiving"] = reading(png(RGB, 8, middle=[chunk(b"tEXt", b"a\0b", 1), chunk(b"PLTE", b"abc", 1)]), 0, 0xF00, "forgiving")
    s["warning"] = reading(png(RGB, 8, middle=[chunk(b"tEXt", b"a\0b", 1), chunk(b"PLTE", b"abc", 1)]), 0, 0x500, "forgiving")
    for k, head in {"no_size": (0, 9, 8, 2, 0, 0, 0), "big": (0x7FFFFFFF, 9, 8, 2, 0, 0, 0), "depth": (5, 5, 3, 0, 0, 0, 0),
                    "color": (5, 5, 8, 5, 0, 0, 0), "mix": (5, 5, 4, 2, 0, 0, 0), "lace": (5, 5, 8, 2, 0, 0, 2),
                    "method": (5, 5, 8, 2, 1, 0, 0), "filter": (5, 5, 8, 2, 0, 3, 0), "huge": (1000001, 5, 8, 2, 0, 0, 0),
                    "negative": (0x80000001, 5, 8, 2, 0, 0, 0)}.items():
        s["head_" + k] = reading(png(RGB, 8, header=struct.pack(">IIBBBBB", *head)))
    s["no_data"] = reading(png(RGB, 8, before=[chunk(b"IEND")]))
    s["head_short"] = reading(png(RGB, 8, header=b"abc"))
    s["head_twice"] = reading(png(RGB, 8, before=[chunk(b"IHDR", bytes(13))]))
    s["not_png"] = reading(b"GIF89a" + bytes(40))
    s["not_binary"] = reading(b"\x89PNG\n\x1a\n\0" + bytes(40))
    s["sig"] = reading(png(RGB, 8), sig=4)
    s["sig_all"] = reading(png(RGB, 8), sig=8)
    s["cut"] = reading(png(RGB, 8)[:90])
    s["name"] = reading(png(RGB, 8, before=[chunk(b"a[1b", b"")]))
    s["critical"] = reading(png(RGB, 8, before=[chunk(b"TEST", b"abc")]))
    s["no_palette"] = reading(png(PALETTE, 8).replace(b"PLTE", b"plTe"))
    s["filter5"] = reading(png(RGB, 8, filters=(5,)))
    s["data_bad"] = reading(png(RGB, 8, data=b"\x78\x9c" + b"\xFF" * 30))
    s["data_short"] = reading(png(RGB, 8, data=zlib.compress(bytes(100))))
    s["data_long"] = reading(png(RGB, 8, data=zlib.compress(bytes(1000))))
    s["data_more"] = reading(png(RGB, 8, after=[chunk(b"IDAT", b"more")]), rows=10)
    s["old"] = reading(png(RGB, 8), version="1.0.6")
    s["older"] = reading(png(RGB, 8), version="1.2.8")
    s["laced_raw"] = reading(png(RGB, 8, interlace=1), set_up="raw")
    s["left"] = reading(png(RGB, 8, before=EARLY, middle=LATE), rows=2, finish=True)
    return s


# --- writing
def writing(color, depth, transformations=0, width=13, height=9, interlace=0, setters=(), filters=None, info_set=None,
            flags=0, set_up=None, flush=0, version="1.2.15", zlib_flags=0, rows=None):
    def play(w, call):
        p = call("png_create_write_struct_2", [w.cstr(version), 0, 0, 0, 0, 0, 0])
        w.m.jumps = {}
        if not p:
            return
        info = call("png_create_info_struct", [p])
        call("png_set_write_fn", [p, file(w, room=20000), 0, 0])
        call("png_set_IHDR", [p, info, width, height, depth, color, interlace, 0, 0])
        if color == PALETTE:
            n = 1 << depth
            call("png_set_PLTE", [p, info, w.alloc(bytes(i * 5 & 0xFF for i in range(3 * n))), n])
        if info_set:
            info_set(w, call, p, info)
        if filters is not None:
            poke(w, p, 597, "B", filters)
        if flags:
            poke(w, p, FLAGS, "I", w.m.u64(p + FLAGS) & 0xFFFFFFFF | flags)
        poke(w, p, 648, "I", flush)
        call("png_write_info", [p, info])
        for name, *args in setters:
            call(name, [p, *args])
        poke(w, p, TRANSFORMATIONS, "I", w.m.u64(p + TRANSFORMATIONS) & 0xFFFFFFFF | transformations)
        poke(w, p, SHIFT_BITS, "5B", 3, 4, 5, 2, 1)
        if set_up:
            set_up(w, p)
        passes = call("png_set_interlace_handling", [p], "u32") if interlace else 1
        lines = pictures[color, depth]
        for _ in range(passes):
            for y in range(height if rows is None else rows):
                call("png_write_row", [p, w.alloc(lines[y])])
        call("png_write_end", [p, info])
        box = w.alloc(struct.pack("<QQ", p, info))
        call("png_destroy_write_struct", [box, box + 8])
    return Scene(play)


pictures = {(c, d): pixels(120, 9, CHANNELS[c] * d) for c, d in KINDS}


def text(w, *entries):
    """png_text: compression, key, text, text_length"""
    return w.alloc(b"".join(struct.pack("<i4xQQQ", kind, w.cstr(key) if key is not None else 0, w.cstr(t) if t is not None else 0,
                                        len(t or b"")) for kind, key, t in entries))


def everything(w, call, p, info):
    pal = struct.unpack("<B", w.read(info + 29, 1))[0] == PALETTE
    d = lambda *v: [("d", x) for x in v]
    call("png_set_cHRM", [p, info, *d(0.3127, 0.329, 0.64, 0.33, 0.3, 0.6, 0.15, 0.06)])
    call("png_set_gAMA", [p, info, ("d", 0), ("d", 0.45455)][:2] + [("d", 0.45455)])
    call("png_set_sBIT", [p, info, w.alloc(bytes([5, 6, 5, 4, 3]))])
    call("png_set_bKGD", [p, info, w.alloc(struct.pack("<BxHHHH", 1, 10, 20, 30, 40))])
    call("png_set_hIST", [p, info, w.alloc(struct.pack("<256H", *range(256)))])
    call("png_set_oFFs", [p, info, -7, 12, 0])
    call("png_set_pHYs", [p, info, 2835, 2000, 1])
    call("png_set_sCAL", [p, info, 1, ("d", 0), ("d", 0.25)][:3] + d(1.5, 0.25))
    call("png_set_pCAL", [p, info, w.cstr("purpose"), -3, 99, 1, 3, w.cstr("unit"),
                          w.alloc(struct.pack("<3Q", *(w.cstr(x) for x in ("1", "2.5", "-3"))))])
    call("png_set_iCCP", [p, info, w.cstr("my profile"), 0, w.alloc(PROFILE), len(PROFILE)])
    call("png_set_tIME", [p, info, w.alloc(struct.pack("<HBBBBBx", 2014, 11, 18, 12, 34, 56))])
    entries = b"".join(struct.pack("<5H", i, i * 2, i * 3, i * 4, i * 5) for i in range(6))
    call("png_set_sPLT", [p, info, w.alloc(struct.pack("<QB7xQi4x", w.cstr("splt"), 8, w.alloc(entries), 6)
                                           + struct.pack("<QB7xQi4x", w.cstr("splt16"), 16, w.alloc(entries), 6)), 2])
    call("png_set_text", [p, info, text(w, (-1, b"Title", b"plain words"), (0, b"Comment", b"packed words " * 40),
                                        (-1, b"Empty", b""), (-1, None, b"no key"), (0, b" two  spaces ", b"x")), 5])
    call("png_set_unknown_chunks", [p, info, w.alloc(b"".join(
        struct.pack("<5s3xQQB7x", n, w.alloc(b"some data"), 9, 0) for n in (b"teSt\0", b"usEr\0", b"laTe\0"))), 3])
    if pal:
        call("png_set_tRNS", [p, info, w.alloc(bytes([0, 128, 255])), 3, 0])


def set_srgb(w, call, p, info):
    call("png_set_sRGB_gAMA_and_cHRM", [p, info, 1])
    call("png_set_sRGB", [p, info, 2])
    call("png_set_tRNS", [p, info, 0, 1, w.alloc(struct.pack("<BxHHHH", 1, 10, 20, 30, 40))])
    call("png_set_bKGD", [p, info, w.alloc(struct.pack("<BxHHHH", 1, 10, 20, 30, 40))])


def set_bad(w, call, p, info):
    call("png_set_gAMA", [p, info, ("d", -1.0)])
    call("png_set_gAMA_fixed", [p, info, 0xFFFFFFFF])
    call("png_set_gAMA_fixed", [p, info, 0])
    call("png_set_gAMA_fixed", [p, info, 100000])
    call("png_set_gAMA", [p, info, ("d", 30000.0)])
    call("png_set_cHRM", [p, info, *(("d", x) for x in (0.3, 0.3, -1.0, 0.3, 0.3, 0.3, 0.1, 0.1))])
    call("png_set_cHRM", [p, info, *(("d", x) for x in (0.3, 0.3, 30000.0, 0.3, 0.3, 0.3, 0.1, 0.1))])
    call("png_set_cHRM_fixed", [p, info, 1, 2, 0xFFFFFFFF, 4, 5, 6, 7, 8])
    call("png_set_cHRM_fixed", [p, info, 1, 2, 3, 4, 5, 6, 7, 8])
    call("png_set_hIST", [p, info, w.alloc(512)])
    call("png_set_iCCP", [p, info, 0, 0, w.alloc(8), 8])
    call("png_set_text", [p, info, text(w, (1, b"International", b"x"), (0, b"\x01bad\x90key" + b"k" * 90, b"yes"),
                                        (-1, b"", b"no name"), (0, b"Nothing", b"")), 4])
    call("png_set_text", [p, info, text(w, *((-1, b"Key%d" % i, b"t" * i) for i in range(12))), 12])
    call("png_set_oFFs", [p, info, 1, 2, 9])
    call("png_set_pHYs", [p, info, 1, 2, 9])
    call("png_set_tIME", [p, info, w.alloc(struct.pack("<HBBBBBx", 2014, 13, 18, 12, 34, 56))])


def heuristics(w, p):
    """Two rows' filters and weights, as png_set_filter_heuristics has them (the original's takes only the default)."""
    poke(w, p, 936, "BB", 2, 2)
    poke(w, p, 944, "Q", w.alloc(b"\xFF\xFF"))
    for at in (952, 960):
        poke(w, p, at, "Q", w.alloc(struct.pack("<2H", 300, 200)))
    for at in (968, 976):
        poke(w, p, at, "Q", w.alloc(struct.pack("<5H", 8, 9, 10, 11, 12)))


def write_scenes():
    s = {}
    for color, depth in KINDS:
        k = f"to_{LETTER[color]}{depth}"
        s[k] = writing(color, depth, filters=0xF8 if depth >= 8 else None)
        s[k + "_laced"] = writing(color, depth, interlace=1, width=21, filters=0x08)
        s[k + "_chunks"] = writing(color, depth, info_set=everything if depth != 16 else set_srgb)
        s[k + "_turned"] = writing(color, depth, BGR | SWAP_ALPHA | SWAP_BYTES | INVERT_MONO | SHIFT, filters=0x10)
        s[k + "_invert"] = writing(color, depth, INVERT_ALPHA | PACKSWAP, filters=0x40)
        s[k + "_packed"] = writing(color, depth, PACK, interlace=depth & 1)
        for after in (0, 1):
            wide = {GRAY: GRAY_ALPHA, RGB: RGBA}.get(color)
            if wide and depth >= 8:
                s[f"{k}_filler{after}"] = writing(color, depth, setters=[("png_set_filler", 0, after)])
    s["to_bad"] = writing(RGB, 8, info_set=set_bad)
    s["to_flush"] = writing(RGB, 8, flush=2, filters=0xF8)
    s["to_heuristics"] = writing(RGB, 8, filters=0xF8, set_up=heuristics)
    s["to_wide"] = writing(RGBA, 16, width=100, filters=0xF8)
    s["to_custom"] = writing(RGB, 8, flags=0x1F)
    s["to_old"] = writing(RGB, 8, version="0.9")
    s["to_nothing"] = writing(RGB, 8, rows=0)
    s["to_part"] = writing(PALETTE, 8, info_set=everything, rows=9)
    for k, (size, color, depth) in {"zero": (0, RGB, 8), "odd": (5, RGB, 4), "odd2": (5, GRAY, 3), "odd3": (5, PALETTE, 16),
                                    "odd4": (5, RGBA, 4), "odd5": (5, 9, 8)}.items():
        s["to_" + k] = _refused(size, color, depth)
    s["to_mng"] = writing(RGB, 8, set_up=lambda w, p: poke(w, p, MNG, "I", 4) or poke(w, p, 1048, "B", 64))
    s["to_mng16"] = writing(RGBA, 16, set_up=lambda w, p: poke(w, p, MNG, "I", 4) or poke(w, p, 1048, "B", 64))
    return s


def _refused(size, color, depth):
    def play(w, call):
        p = call("png_create_write_struct_2", [w.cstr("1.2.15"), 0, 0, 0, 0, 0, 0])
        w.m.jumps = {}
        call("png_set_write_fn", [p, file(w, room=100), 0, 0])
        call("png_write_IHDR", [p, size, size, depth, color, 0, 0, 0])
    return Scene(play)


SCENES = {"libpng-1.2.15": {**read_scenes(), **write_scenes()}}


def _set_trns(r):
    """In place of png_set_tRNS: for grey and RGB pictures png_handle_tRNS gives it a buffer it hasn't filled."""
    count = r.i32(3)
    r.m.calls.append(("png_set_tRNS", r.arg(0), r.arg(1), count, r.read(r.arg(2), count if count != 1 else 0),
                      r.read(r.arg(4), 10)))
    return 0


UNFILLED = {"fakes": {"png_set_tRNS": _set_trns}}


def ending(mode, length):
    def setup(w):
        p = w.alloc(0x470)
        poke(w, p, MODE, "I", mode)
        poke(w, p, 296, "Q", file(w, bytes(length) + struct.pack(">I", zlib.crc32(bytes(length)))))
        poke(w, p, 440, "Q", 8192)
        poke(w, p, 432, "Q", w.alloc(8192))
        poke(w, p, 288, "Q", w.va("png_default_read_data"))
        return [p, w.alloc(0x168), length]
    return setup


WARNINGS = ("plain", "#12 numbered", "#", "#1 one", "#1234567890123456789 long", "#12345678901234 fits", "")


def twice(text):
    """The original's compiler dropped this static's first parameter, which it doesn't use: the text is in both places."""
    def setup(w):
        va = w.cstr(text)
        return [va, va]
    return setup


def rows(*rest, before=False):
    """A random row of every kind of picture, for the functions that work on one: (png_row_info, row, `rest`)."""
    def make(color, depth, width, seed, extra):
        def setup(w):
            r, bits = random.Random(seed), CHANNELS[color] * depth
            n = row_bytes(width, bits)
            info = w.alloc(struct.pack("<IIBBBB", width, n, color, depth, CHANNELS[color], bits))
            line = lambda: w.alloc(bytes(16) + r.randbytes(n) + bytes(8 * width + 16)) + 16
            args = [info, line()] + ([line()] if before else [])
            return ([w.alloc(0x470)] if before else []) + args + [w.alloc(e) if isinstance(e, bytes) else e for e in extra]
        return setup
    return [make(c, d, width, 31 * i + width, extra) for i, extra in enumerate(rest or [()])
            for c, d in KINDS for width in (1, 8, 27)]


SHIFTS = (bytes([3, 4, 5, 2, 1]), bytes([8, 8, 8, 8, 8]), bytes([7, 1, 8, 6, 9]))
OPAQUE = struct.pack("<BxHHHH", 1, 1, 1, 1, 1)
ROWS = {
    "png_read_filter_row": rows((0,), (1,), (2,), (3,), (4,), before=True),
    "png_do_strip_filler": rows((0,), (0x80,), (0x400000,)), "png_do_read_filler": rows((0x1234, 0), (0x1234, 0x80)),
    "png_do_unshift": rows(*((x,) for x in SHIFTS)), "png_do_shift": rows(*((x,) for x in SHIFTS)),
    "png_do_pack": rows((1,), (2,), (4,)), "png_do_expand": rows((0,), (OPAQUE,)),
    "png_do_write_interlace": rows(*((n,) for n in range(7))),
    **{f"png_do_{n}": rows() for n in "invert swap packswap bgr unpack chop read_swap_alpha read_invert_alpha gray_to_rgb "
       "write_swap_alpha write_invert_alpha read_intrapixel write_intrapixel".split()},
}
CASES = cases("libpng-1.2.15", SCENES["libpng-1.2.15"], {
    **ROWS,
    "png_handle_IEND": [ending(mode, n) for mode in (0, 1, 4, 5) for n in (0, 7)],
    "png_warning": [lambda w, t=t: [0, w.cstr(t)] for t in WARNINGS],
}, special={"png_handle_tRNS": UNFILLED, "png_read_info": UNFILLED})
CASES += [
    {"name": "png_create_struct", "ret": "ptr", "imports": CRT, "inputs": [[1], [2], [3], [0]]},
    {"name": "png_default_warning", "ret": "void", "imports": CRT, "inputs": [twice(t) for t in WARNINGS]},
]
TABLES = {"png_sig": 8, "png_pass_start": 28, "png_pass_inc": 28, "png_pass_ystart": 28, "png_pass_yinc": 28,
          "png_pass_mask": 28, "png_pass_dsp_mask": 28, "png_digit": 16, "onebppswaptable": 256, "twobppswaptable": 256,
          "fourbppswaptable": 256, "png_gamma_shift": 36, "png_libpng_ver": 7,
          **{f"png_{n}": 5 for n in "IHDR IDAT IEND PLTE bKGD cHRM gAMA hIST iCCP iTXt oFFs pCAL sCAL pHYs sBIT sPLT sRGB tEXt "
             "tIME tRNS zTXt".split()}}
DATA = [{"name": n, "size": size} for n, size in TABLES.items()]
