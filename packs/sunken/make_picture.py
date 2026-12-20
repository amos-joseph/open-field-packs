"""Writes sunken.svg.make: the T1 page as an open-field Format 2 picture (tempo.svg's header and closing tag around our
own markup), and sunken_shape.h: each top-level part in the document's order with the box it covers at rest, and the
tables the page code (sunken.cpp) moves things by. Run from this folder: python3 -I make_picture.py

The ballroom of a sunken liner, tilted with the wreck: a grand facing us on the low side, three tall windows on the
back wall with kelp coming through a broken pane, a chandelier over the dance floor and three couples of angelfish
dancing on it. The picture holds no transforms; the page moves the parts that move."""
import importlib.util
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("flamingo_picture", os.path.join(HERE, "..", "flamingo", "make_picture.py"))
fl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fl)
spec = importlib.util.spec_from_file_location("sunken_glyphs", os.path.join(HERE, "glyphs.py"))
gl = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gl)

VALUE_COLOURS = ["#3C6087", "#8A653C", "#A2A4A6", "#E52817"]
NAMES = [["voicing", "warble", "decay", "water"], ["felt", "rust", "release", "grit"]]
VOICINGS = ["grand", "felt", "bright", "glass"]
VALUE_PX, NAME_PX, VALUE_Y, NAME_Y = 17, 13, 191, 212

W, LIT, SEA, RUST, PK = "#E6E7E8", "#FFD24A", "#3C6087", "#8A653C", "#F28AA0"
G, M, DK, OFF = "#5C6065", "#3E4348", "#25292D", "#373D42"
STRING_LIT = [W, "#A2A4A6", G, M]
GLASS = ["#16273A", "#0B1622", "#060C13"]
S, T = 1.3, 0.8
KEYS = 7
A, F, CX, CY, ZB, XW, YF, YC, ZF = -0.05, 150, 240, 74, 3, 2.3, 1, -1.05, 0.8
COUPLES = [(0.05, 2.6), (0.7, 1.95), (1.35, 2.5)]
DRAWN = [0, 2, 1]
COUPLE_COLOURS = [PK, LIT, W]
BUBBLES, SILT = 10, 10
ORBIT = 256


def n(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


def path(d, stroke="none", width=0, fill="none"):
    d = d.replace(" Z", "z").replace("Z", "z")
    st = ' stroke="%s" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round"' % (stroke, n(width)) if stroke != "none" else ""
    return '<path fill="%s"%s d="%s"/>\n' % (fill, st, d)


def circle(x, y, r, stroke, width, fill="none"):
    return '<circle fill="%s" stroke="%s" stroke-width="%s" cx="%s" cy="%s" r="%s"/>\n' % (fill, stroke, n(width), n(x), n(y), n(r))


def group(name, body, hidden=False):
    return '<g id="%s"%s>\n%s</g>\n' % (name, ' visibility="hidden"' if hidden else "", body)


def rot(x, y):
    c, s = math.cos(A), math.sin(A)
    return 240 + (x - 240) * c - (y - 100) * s, 100 + (x - 240) * s + (y - 100) * c


def P(x, y, z):
    return rot(CX + x * F / z, CY + y * F / z)


def pt(p):
    return "%s,%s" % (n(p[0]), n(p[1]))


def poly(pts, close=True):
    return "M" + " L".join(pt(p) for p in pts) + (" Z" if close else "")


def L(*pts):
    return poly(pts, False)


def ell(cx, cy, rx, ry):
    k = 0.5523
    return ("M%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s Z"
            % tuple(n(v) for v in (cx - rx, cy, cx - rx, cy - ry * k, cx - rx * k, cy - ry, cx, cy - ry,
                                   cx + rx * k, cy - ry, cx + rx, cy - ry * k, cx + rx, cy,
                                   cx + rx, cy + ry * k, cx + rx * k, cy + ry, cx, cy + ry,
                                   cx - rx * k, cy + ry, cx - rx, cy + ry * k, cx - rx, cy)))


def scaled(d, k, dx=0.0, dy=0.0):
    return fl.mapped(d.replace("Z", "z"), lambda x, y: (dx + x * k, dy + y * k))


def ring(cx, cz, r, k=40):
    return poly([P(cx + math.cos(i / k * math.pi * 2) * r, YF, cz + math.sin(i / k * math.pi * 2) * r * 0.9) for i in range(k)])


def arc(cx, cz, r, q, k=10):
    return poly([P(cx + math.cos((q * k + i) / (4 * k) * math.pi * 2) * r, YF, cz + math.sin((q * k + i) / (4 * k) * math.pi * 2) * r * 0.9) for i in range(k + 1)], False)


def allo(text, x, baseline, px):
    k, at, d = px / 1000, x, ""
    for c in text:
        adv, g = gl.GLYPHS[c]
        if g:
            d += " " + fl.mapped(g, lambda gx, gy, at=at: (at + gx * k, baseline + gy * k))
        at += adv * k
    return d.strip()


def centred(text, cx, baseline, px, colour):
    return path(allo(text, cx - sum(gl.GLYPHS[c][0] for c in text) * px / 2000, baseline, px), fill=colour)


def room():
    """The room's lines, each its own part so a redraw lists only what it reaches."""
    out = []
    out.append(("ceiling", path(L(P(-XW, YC, ZF), P(-XW, YC, ZB), P(XW, YC, ZB), P(XW, YC, ZF)), G, S)))
    out.append(("beam", path(L(P(-XW, YC, 2.3), P(XW, YC, 2.3)), M, T)))
    for k in range(1, 23):
        x = -XW + k * 0.2
        out.append(("board_%d" % k, path(L(P(x, YF, ZB), P(x, YF, ZF)), DK, T)))
    out.append(("floor", path(L(P(-XW, YF, ZF), P(-XW, YF, ZB), P(XW, YF, ZB), P(XW, YF, ZF)), G, S)))
    out.append(("dance", path(ring(0.55, 2.15, 0.95), fill="#000000")))
    for q in range(4):
        out.append(("ring_%d" % q, path(arc(0.55, 2.15, 0.95, q), M, S) + path(arc(0.55, 2.15, 0.8, q), DK, T)))
    for side, sx in (("l", -1), ("r", 1)):
        x = sx * XW
        out.append(("corner_" + side, path(L(P(x, YC, ZB), P(x, YF, ZB)), G, S)))
        out.append(("cornice_" + side, path(L(P(x, -0.88, ZB), P(x, -0.88, ZF)), M, T)))
    out.append(("cornice", path(L(P(-XW, -0.88, ZB), P(XW, -0.88, ZB)), M, T)))
    for i, x in enumerate((-1.95, -0.65, 0.65, 1.95)):
        body = path(poly([P(x - 0.08, YF, ZB), P(x - 0.08, -0.88, ZB), P(x + 0.08, -0.88, ZB), P(x + 0.08, YF, ZB)]), G, T, "#000000")
        body += path(poly([P(x - 0.12, -0.8, ZB), P(x - 0.12, -0.88, ZB), P(x + 0.12, -0.88, ZB), P(x + 0.12, -0.8, ZB)]) + " "
                     + poly([P(x - 0.12, YF, ZB), P(x - 0.12, 0.9, ZB), P(x + 0.12, 0.9, ZB), P(x + 0.12, YF, ZB)]), G, T, "#000000")
        out.append(("pilaster_%d" % i, body))
    for i, (x, y) in enumerate([(0.65, -0.62), (-1.95, -0.2), (1.95, -0.45), (-0.65, 0.1)]):
        a, b, w = P(x, -0.8, ZB), P(x, y, ZB), 2.6
        d = ("M%s,%s C%s,%s %s,%s %s,%s M%s,%s C%s,%s %s,%s %s,%s M%s,%s L%s,%s"
             % tuple(n(v) for v in (a[0] - w, a[1], a[0] - w, a[1] + 6, b[0] - 2, b[1] - 6, b[0] - 1, b[1],
                                    a[0] + w, a[1], a[0] + w, a[1] + 4, b[0] + 1.5, b[1] - 10, b[0] + 0.5, b[1] - 4,
                                    a[0], a[1], b[0] + 0.2, b[1] + 4)))
        out.append(("rust_%d" % i, path(d, RUST, T), True))
    return out


def window(i):
    x, w = (i - 1) * 1.3, 0.36
    a, b, c, d, top = P(x - w, 0.5, ZB), P(x - w, -0.4, ZB), P(x + w, -0.4, ZB), P(x + w, 0.5, ZB), P(x, -0.76, ZB)
    arch = ("M%s,%s L%s,%s C%s,%s %s,%s %s,%s C%s,%s %s,%s %s,%s L%s,%s Z"
            % tuple(n(v) for v in (a[0], a[1], b[0], b[1], b[0], top[1] + 4, top[0] - 8, top[1], top[0], top[1],
                                   top[0] + 8, top[1], c[0], top[1] + 4, c[0], c[1], d[0], d[1])))
    return arch, x, w


FISH = "M0,0 C3,-2.4 9,-2.6 13,0 C9,2.6 3,2.4 0,0 Z M13,0 L16.5,-2.6 C15.6,-0.8 15.6,0.8 16.5,2.6 Z"


def windows():
    out = []
    for i in range(3):
        arch = window(i)[0]
        for s, colour in enumerate(GLASS):
            out.append(("glass_%d_%d" % (i, s), path(arch, fill=colour), s != 1))
    for i in range(3):
        out.append(("wf_%d" % i, path(scaled(FISH, 0.8), G, T * 0.8, "#000000"), True))
    for i in range(3):
        arch, x, w = window(i)
        body = path(arch, G, S)
        body += path(L(P(x, 0.5, ZB), P(x, -0.76, ZB)) + " " + L(P(x - w, 0.05, ZB), P(x + w, 0.05, ZB)) + " " + L(P(x - w, -0.4, ZB), P(x + w, -0.4, ZB)), M, T)
        body += path(poly([P(x - w - 0.08, 0.5, ZB), P(x + w + 0.08, 0.5, ZB), P(x + w + 0.08, 0.56, ZB), P(x - w - 0.08, 0.56, ZB)]), G, T, "#000000")
        body += path(poly([P(x - 0.06, -0.8, ZB), P(x + 0.06, -0.8, ZB), P(x + 0.04, -0.7, ZB), P(x - 0.04, -0.7, ZB)]), G, T, "#000000")
        out.append(("window_%d" % i, body))
    bp = P(1.48, -0.18, ZB)
    crack = " ".join("M%s,%s L%s,%s" % (n(bp[0]), n(bp[1]), n(bp[0] + dx), n(bp[1] + dy)) for dx, dy in ((-7, -5), (5, -8), (8, 3), (-4, 9), (2, 12)))
    out.append(("crack", path(crack, M, T)))
    for i in range(3):
        h = 40 + i * 9
        out.append(("kelp_%d" % i, path("M0,0 C-3,%s 4,%s 0,%s" % (n(-h * 0.3), n(-h * 0.6), n(-h)), SEA, S)))
    return out


KELP_AT = [P(1.3, 0.5, ZB), P(1.38, 0.5, ZB), P(1.24, 0.5, ZB)]
KELP_H = [40, 49, 58]


def grand():
    """The grand facing us, in units of 2.5 cm, drawn in an oblique view; returns its parts and each key's top."""
    go, gsc, HB, HT, HK, KB, KD = P(-2.5, YF, 1.9), 1.7, 28, 40, 29, 25, -14

    def _g(x, d, h):
        gx, gy = go[0] + gsc * (x + 0.35 * d), go[1] + gsc * (-h - 0.265 * d)
        c, s = math.cos(A), math.sin(A)
        return 240 + (gx - 240) * c - (gy - 100) * s, 100 + (gx - 240) * s + (gy - 100) * c

    def q(x, d, h):
        return pt(_g(x, d, h))

    def gp(pts, close=True):
        return "M" + " L".join(q(*p) for p in pts) + (" Z" if close else "")

    def box(x0, x1, d0, d1, h0, h1):
        return (gp([[x1, d0, h0], [x1, d1, h0], [x1, d1, h1], [x1, d0, h1]]) + " " + gp([[x0, d0, h1], [x1, d0, h1], [x1, d1, h1], [x0, d1, h1]])
                + " " + gp([[x0, d0, h0], [x1, d0, h0], [x1, d0, h1], [x0, d0, h1]]))

    def outline(m, d0=0):
        r = lambda x, d: q(*m(x, d))
        return "M%s L%s L%s C%s %s %s C%s %s %s Z" % (r(0, d0), r(60, d0), r(60, 28), r(60, 58), r(42, 66), r(37, 86), r(34, 100), r(16, 106), r(0, 96))

    def leg(x, d, top):
        return box(x - 1.6, x + 1.6, d - 1.6, d + 1.6, 2, top) + " " + box(x - 2, x + 2, d - 2, d + 2, 0, 2)

    out = [("grand_tail", path(leg(14, 86, HB), W, S, "#000000"))]

    def bz(a, b, c, e, t):
        return a * (1 - t) ** 3 + 3 * b * t * (1 - t) ** 2 + 3 * c * t * t * (1 - t) + e * t ** 3

    bent = [(60, 0)]
    for sg in ([(60, 28), (60, 58), (42, 66), (37, 86)], [(37, 86), (34, 100), (16, 106), (0, 96)]):
        for i in range(41):
            t = i / 40
            bent.append((bz(sg[0][0], sg[1][0], sg[2][0], sg[3][0], t), bz(sg[0][1], sg[1][1], sg[2][1], sg[3][1], t)))
    e = 0
    for i, (x, d) in enumerate(bent):
        if _g(x, d, HT)[0] > _g(*bent[e], HT)[0]:
            e = i
    seen = bent[:e + 1]
    out.append(("grand_side", path(gp([(x, d, HT) for x, d in seen] + [(x, d, HB) for x, d in reversed(seen)]), W, S, "#000000")))
    back = path(outline(lambda x, d: (x, d, HT)), W, S, "#000000")
    back += path(outline(lambda x, d: (3 + x * 0.9, 4 + d * 0.9, HT)), M, T)
    out.append(("grand_top", back))
    for k in range(KEYS):
        x = 6 + k * 48 / (KEYS - 1)
        d = gp([(x, 14, HT), (x, 90 - x, HT)], False)
        out.append(("str_%d" % k, path(d, OFF, T)))
        for c, colour in enumerate(STRING_LIT):
            out.append(("str_%d_%d" % (k, c), path(d, colour, T), True))
    front = path(gp([(0, 0, HT), (60, 0, HT), (60, 12, HT), (0, 12, HT)]), W, S, "#000000")
    front += path(gp([(0, 0, HK), (60, 0, HK), (60, 0, HT), (0, 0, HT)]), W, S, "#000000")
    out.append(("grand_case", front))
    front = path(leg(-1, -4, KB) + " " + leg(61, -4, KB), W, S, "#000000")
    front += path(box(26.5, 27.5, -4, -3, 3, KB) + " " + box(32.5, 33.5, -4, -3, 3, KB), W, T, "#000000")
    front += path(box(24, 36, -5, -2, 0, 3), W, T, "#000000")
    front += path(" ".join(gp([(x, -5, 1.5), (x, -8, 1.2)], False) for x in (26, 30, 34)), LIT, S)
    out.append(("grand_legs", front))
    front = path(box(-3, 63, KD, 0, KB, HK), W, S, "#000000")
    kx0, kxw = 0.5, 59 / KEYS
    tops, keys = [], []
    for k in range(KEYS):
        x = kx0 + k * kxw
        d = (gp([(x, KD + 0.5, HK + 0.2), (x + kxw, KD + 0.5, HK + 0.2), (x + kxw, -0.5, HK + 0.2), (x, -0.5, HK + 0.2)]) + " "
             + gp([(x, KD + 0.5, HK - 2), (x + kxw, KD + 0.5, HK - 2), (x + kxw, KD + 0.5, HK + 0.2), (x, KD + 0.5, HK + 0.2)]))
        front += path(d, W, T * 0.7, "#000000")
        keys.append(d)
        tops.append(_g(x + kxw / 2, -4, HK))
    out.append(("grand_keys", front))
    for k, d in enumerate(keys):
        out.append(("key_%d" % k, path(d, W, T * 0.7, LIT), True))
    blacks = []
    for k in range(KEYS - 1):
        if k not in (2, 6):
            x, h = kx0 + (k + 1) * kxw, kxw * 0.3
            blacks.append(box(x - h, x + h, -8, -0.5, HK + 0.2, HK + 1.6))
    out.append(("grand_blacks", path(" ".join(blacks), W, T * 0.5, DK)))
    for k, d in enumerate(blacks):
        out.append(("kb_%d" % k, path(d, W, T * 0.5, LIT), True))
    out.append(("grand_cheek_l", path(box(-3, 0.5, KD, 0, HK, HK + 4), W, S, "#000000")))
    out.append(("grand_cheek_r", path(box(59.5, 63, KD, 0, HK, HK + 4), W, S, "#000000")))
    lid = ""
    phi = 0.86
    cf, sf = math.cos(phi), math.sin(phi)
    LID = lambda x, d: (x * cf, d, HT + x * sf)
    lid += path(gp([(56, 30, HT), LID(46, 30)], False), W, S)
    lid += path(outline(LID, 12), W, S, "#000000")
    lid += path(outline(lambda x, d: LID(3 + x * 0.9, 15 + (d - 12) * 0.9), 12), DK, T)
    out.append(("grand_lid", lid))
    out.append(("grand_desk", path(gp([(10, 5, HT), (50, 5, HT), (50, 8, HT + 10), (10, 8, HT + 10)]) + " " + gp([(10, 5, HT), (50, 5, HT), (50, 5, HT + 1.2), (10, 5, HT + 1.2)]), W, T, "#000000")))
    return out, tops


def sand():
    dune = "M0,148 C24,146 40,160 70,161 C100,162 124,157 156,160 C180,162 198,169 222,172"
    body = path(dune + " L222,224 L0,224 Z", fill="#000000") + path(dune, G, S)
    body += path("M12,160 C26,158 40,166 58,167 M98,167 C112,166 126,164 142,166", M, T)
    return [("dune", body)]


def dancer(colour):
    k = 0.62
    body = path(scaled("M1,-6 C-2,-12 -7,-16 -13,-19 C-11,-13 -10,-8 -9,-4 Z M1,6 C-2,12 -7,16 -13,19 C-11,13 -10,8 -9,4 Z", k), colour, 1.6 * k, "#000000")
    body += path(scaled("M-9,0 L-16,-5 C-14.5,-2 -14.5,2 -16,5 Z", k), colour, 1.6 * k, "#000000")
    body += path(scaled("M12,0 C10,-4.5 5,-7.5 -1,-7.5 C-5,-7.5 -8.5,-3.5 -9.5,0 C-8.5,3.5 -5,7.5 -1,7.5 C5,7.5 10,4.5 12,0 Z", k), colour, 1.8 * k, "#000000")
    body += path(scaled("M4,-5 C2,-2 2,2 4,5 M-3,-7 C-4.5,-2.5 -4.5,2.5 -3,7 M3,2 C1,4 -1,5 -3,5", k), colour, 1 * k)
    body += circle(7.2 * k, -1.6 * k, 1.6 * k, colour, 1 * k, "#000000") + circle(7.4 * k, -1.6 * k, 0.6 * k, colour, 0.6 * k, colour)
    return body


ROSE = P(0.55, YC, 2.3)
CHAIN = 34


def chandelier():
    y = CHAIN
    body = path("M0,0 L0,%d" % y, G, T)
    body += path(scaled("M0,0 L0,9 M-20,4 C-18,12 -8,14 0,14 C8,14 18,12 20,4 M-11,6 C-10,11 -5,12 0,12 C5,12 10,11 11,6", 1, 0, y), LIT, S)
    body += path(scaled("M-6,13 C-6,19 6,19 6,13 Z", 1, 0, y), LIT, S, "#000000") + path(scaled("M0,18 L0,24", 1, 0, y), LIT, S)
    body += circle(0, y + 25.5, 1.4, LIT, T, "#000000")
    body += path(scaled("M-22,4 L-18,4 M-13,6 L-9,6 M9,6 L13,6 M18,4 L22,4 M-20,4 L-20,0 M-11,6 L-11,2 M11,6 L11,2 M20,4 L20,0", 1, 0, y), LIT, S)
    body += path(scaled("M-16,10 L-16,15 M-8,12 L-8,17 M8,12 L8,17 M16,10 L16,15", 1, 0, y), LIT, T)
    body += "".join(circle(x, y + yy, 0.9, LIT, T) for x, yy in ((-16, 16), (-8, 18), (8, 18), (16, 16)))
    body += group("crust_0", path(scaled("M-13,11.5 C-13,14 -12,15 -12.5,18 M13,11.5 C13,13 13.5,14 13,16", 1, 0, y), RUST, S), True)
    body += group("crust_1", path(scaled("M-4,18 C-4,20 -3.5,21 -4,23 M19,8 C19,10 19.5,11 19,13 M-19,8 L-19,11", 1, 0, y), RUST, S), True)
    body += group("flames", "".join(circle(x, y + yy, 1.3, LIT, 0.6, LIT) for x, yy in ((-20, -1.6), (-11, 0.4), (11, 0.4), (20, -1.6))), True)
    return body


def value_cells(i):
    """Slot i's number from x 0, moved into place by the page: a dash before it is heard, a hundreds 1, tens and
    ones; slot 0 also holds the voicings' names, centred."""
    c = VALUE_COLOURS[i]
    out = group("neg_%d" % i, path(allo("-", 0, VALUE_Y, VALUE_PX), fill=c), True)
    out += group("hun_%d" % i, path(allo("1", 0, VALUE_Y, VALUE_PX), fill=c), True)
    out += "".join(group("ten_%d_%d" % (i, d), path(allo(str(d), 0, VALUE_Y, VALUE_PX), fill=c), True) for d in range(10))
    out += "".join(group("one_%d_%d" % (i, d), path(allo(str(d), 0, VALUE_Y, VALUE_PX), fill=c), True) for d in range(10))
    if i == 0:
        for k, word in enumerate(VOICINGS):
            out += group("word_%d" % k, centred(word, 60, VALUE_Y, 14 if len(word) > 7 else VALUE_PX, c), True)
    return out


def parts():
    """Every top-level part in drawing order: (name, markup, hidden)."""
    out = [("bg", path("M0,0 L480,0 L480,224 L0,224 Z", fill="#000000"), False)]
    for p in room() + windows():
        out.append(p if len(p) == 3 else (p[0], p[1], False))
    piano, tops = grand()
    out += [p if len(p) == 3 else (p[0], p[1], False) for p in piano]
    out += [(name, body, False) for name, body in sand()]
    for i in range(6):
        out.append(("shadow_%d" % i, path(ell(0, 0, 9, 2), fill="#1B1E21"), False))
    for slot in range(6):
        c = DRAWN[slot >> 1]
        out.append(("dancer_%d" % slot, dancer(COUPLE_COLOURS[c]), False))
    out.append(("rose", path(ell(ROSE[0], ROSE[1] + 1, 7, 2.4), G, T, "#000000"), False))
    out.append(("chand", chandelier(), False))
    for i in range(BUBBLES):
        out.append(("bub_%d" % i, circle(0, 0, 2, W, 1), True))
    for i in range(SILT):
        out.append(("silt_%d" % i, circle(0, 0, 0.7, "#6B6E72", 0.5, "#6B6E72"), True))
    out.append(("row", path("M0,172 L480,172 L480,224 L0,224 Z", fill="#000000") + path("M16,172.5 L464,172.5", OFF, 1), False))
    for i in range(4):
        out.append(("value_%d" % i, value_cells(i), False))
        out.append(("name_%d" % i, "".join(group("name_%d_%d" % (i, k), centred(NAMES[k][i], 60 + 120 * i, NAME_Y, NAME_PX, "#A2A4A6"), k == 1) for k in (0, 1)), False))
    out.append(("status", centred("switched off", 400, 32, NAME_PX, "#E52817"), True))
    return out, tops


SLOTS = {"status": (330, 12, 470, 44)}
for _i in range(4):
    SLOTS["value_%d" % _i] = (120 * _i + 4, 174, 120 * _i + 116, 198)
    SLOTS["name_%d" % _i] = (120 * _i + 4, 198, 120 * _i + 116, 224)


def box_of(markup):
    """The box a part's marks cover, whole px, strokes in."""
    x0 = y0 = 1e9
    x1 = y1 = -1e9
    for tag in re.finditer(r"<(path|circle)\b([^>]*)>", markup):
        kind, a = tag.group(1), dict(re.findall(r'([\w-]+)="([^"]*)"', tag.group(2)))
        pad = float(a.get("stroke-width", 0)) / 2 + 1 if a.get("stroke") else 1
        if kind == "circle":
            cx, cy, r = float(a["cx"]), float(a["cy"]), float(a["r"])
            pts = [(cx - r, cy - r), (cx + r, cy + r)]
        else:
            v = [float(t) for t in re.findall(r"-?[\d.]+", a["d"])]
            pts = list(zip(v[0::2], v[1::2]))
        for x, y in pts:
            x0, y0, x1, y1 = min(x0, x - pad), min(y0, y - pad), max(x1, x + pad), max(y1, y + pad)
    return [math.floor(x0), math.floor(y0), math.ceil(x1), math.ceil(y1)]


def tables(names, tops):
    q = lambda v: int(round(v * 1024))
    rows = []
    rows.append("static const short PP_SIN[1024] = {%s};" % ", ".join(str(round(math.sin(i / 1024 * 2 * math.pi) * 16384)) for i in range(1024)))
    orbit = []
    for cx, cz in COUPLES:
        for j in range(ORBIT):
            a = j / ORBIT * 2 * math.pi
            x, z = cx + math.cos(a) * 0.22, cz + math.sin(a) * 0.18
            p = P(x, YF, z)
            orbit.append("{%d, %d, %d}" % (q(p[0]), q(p[1]), q(F / z / 62)))
    rows.append("// Where a dancer stands on its couple's circle, a turn in %d steps: x and y on the floor (q) and its size (q)." % ORBIT)
    rows.append("static const int PP_ORBIT[3][%d][3] = {%s};" % (ORBIT, ", ".join("{%s}" % ", ".join(orbit[c * ORBIT:(c + 1) * ORBIT]) for c in range(3))))
    rows.append("// How high a hop lifts, in 16 ms steps after the note (q px at size 1).")
    rows.append("static const int PP_HOP[17] = {%s};" % ", ".join(str(q(14 + h * 8 * math.sin(h * math.pi))) for h in (1 - i / 16 for i in range(17))))
    rows.append("static const int PP_KELP[3][3] = {%s};" % ", ".join("{%d, %d, %d}" % (q(p[0]), q(p[1]), round(163 / h / 100 * 65536)) for p, h in zip(KELP_AT, KELP_H)))
    rows.append("static const int PP_HOOK[2] = {%d, %d};" % (q(ROSE[0]), q(ROSE[1] + 2)))
    fish = []
    for i in range(3):
        p0, p1 = P((i - 1) * 1.3, -0.1 + i * 0.12, 3), P((i - 1) * 1.3 - 1, -0.1 + i * 0.12, 3)
        fish.append("{%d, %d, %d, %d}" % (q(p0[0]), q(p0[1]), q(p1[0] - p0[0]), q(p1[1] - p0[1])))
    rows.append("// Each window's fish where it crosses the middle (q) and how far it goes for a whole unit of its swim (q).")
    rows.append("static const int PP_FISH[3][4] = {%s};" % ", ".join(fish))
    rows.append("static const short PP_SILT_Y[%d] = {%s};" % (SILT, ", ".join(str(132 + (i * 47) % 36) for i in range(SILT))))
    rows.append("// Each cell's advance (q): the digits, then -.")
    rows.append("static const int PP_ADV[11] = {%s};" % ", ".join(str(round(gl.GLYPHS[c][0] * VALUE_PX / 1000 * 1024)) for c in "0123456789-"))
    lit = [0, 7, 1, 8, 2, 3, 9, 4, 10, 5, 11, 6]
    rows.append("// Each of the 88 keys' lit key in the octave drawn: 0-6 the white keys C to B, 7-11 the black keys C# to A#.")
    rows.append("static const unsigned char PP_KEY12[88] = {%s};" % ", ".join(str(lit[(k + 9) % 12]) for k in range(88)))
    rows.append("static const unsigned PP_KEY_STEP[89] = {%s};" % ", ".join("%du" % round(440 * 2 ** ((21 + k - .5 - 69) / 12) / 88200 * 2 ** 32) for k in range(89)))
    first = lambda x: names.index(x)
    rows.append("enum { %s };" % ", ".join("PP_%s = %d" % (x.upper(), first(x)) for x in (
        "glass_0_0", "wf_0", "rust_0", "kelp_0", "str_0", "key_0", "kb_0", "shadow_0", "dancer_0", "chand", "bub_0", "silt_0", "value_0", "status")))
    return rows


def main():
    ps, tops = parts()
    body = "".join(group(name, markup, hidden) for name, markup, hidden in ps)
    assert "_x" not in body and "transform" not in body and "<text" not in body
    assert not re.search(r"\d\.\d{5}", body)
    added = len(body.encode())
    head, tail = 371, 7
    text = ("op1f picture 2\nsize %d\nfrom tempo.svg 43996 eb050950\nc 0 0 %d\na %d\n%s\nc 0 43989 %d\n"
            % (head + added + tail, head, added, body, tail))
    with open("sunken.svg.make", "w", newline="\n") as f:
        f.write(text)
    os.makedirs("prototype", exist_ok=True)
    with open(os.path.join("prototype", "sunken.view.svg"), "w") as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 480 224">\n%s</svg>\n' % body)
    names = [p[0] for p in ps]
    table = ["enum { PP_PARTS = %d, PP_KEYS = %d, PP_BUBBLES = %d, PP_SILT = %d, PP_ORBIT_STEPS = %d };" % (len(ps), KEYS, BUBBLES, SILT, ORBIT),
             "struct PpPart { const char* name; short x0, y0, x1, y1, hidden; };",
             "static const PpPart PP_PART[PP_PARTS] = {"]
    for name, markup, hidden in ps:
        b = list(SLOTS[name]) if name in SLOTS else box_of(markup)
        table.append('    {"%s", %d, %d, %d, %d, %d},' % (name, b[0], b[1], b[2], b[3], hidden))
    table.append("};")
    table += tables(names, tops)
    order = [names.index("str_%d" % k) for k in range(KEYS)]
    assert all(names.index("str_%d_%d" % (k, c)) == order[k] + 1 + c for k in range(KEYS) for c in range(4))
    assert all(names.index("str_%d" % k) == order[0] + 5 * k for k in range(KEYS))
    for stem, count in (("glass_%d_0", 3), ("wf_%d", 3), ("rust_%d", 4), ("kelp_%d", 3), ("key_%d", KEYS), ("kb_%d", 5), ("shadow_%d", 6),
                        ("dancer_%d", 6), ("bub_%d", BUBBLES), ("silt_%d", SILT), ("value_%d", 4)):
        at = [names.index(stem % i) for i in range(count)]
        step = 3 if stem == "glass_%d_0" else 2 if stem == "value_%d" else 1
        assert at == list(range(at[0], at[0] + step * count, step)), stem
    with open("sunken_shape.h", "w") as f:
        f.write("#pragma once\n" + "\n".join(table) + "\n")
    print("wrote sunken.svg.make: %d bytes of our markup, %d parts; sunken_shape.h" % (added, len(ps)))


if __name__ == "__main__":
    main()
