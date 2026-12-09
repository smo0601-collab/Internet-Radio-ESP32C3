#!/usr/bin/env python3
"""
RetroRadio – parametrisches Gehäuse (Python + manifold3d + trimesh)

Erzeugt:
  RetroRadio_Gehaeuse.3mf   (Schale + Rückwand nebeneinander, druckfertig ausgerichtet)
  RetroRadio_Schale.stl / RetroRadio_Rueckwand.stl

Koordinaten: X = Breite, Y = Tiefe (Front bei y=0), Z = Höhe (Boden bei z=0)
Alle Maße in mm. Die wichtigsten Maße stehen oben und können angepasst werden.

  pip install manifold3d trimesh lxml networkx
  python3 retroradio_case.py
"""
import math
import numpy as np
import trimesh
from manifold3d import Manifold, CrossSection, FillRule
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties

# ------------------------------------------------------------------ PARAMETER
W, H, D      = 136.0, 72.0, 48.0   # Außenmaße (D inkl. Rückwand)
WALL         = 2.4                 # Wandstärke
R_TOP, R_BOT = 12.0, 3.0           # Eckenradien (Frontansicht) oben / unten
COVER_T      = 2.4                 # Rückwand-Dicke
SHELL_D      = D - COVER_T         # Tiefe der Schale
TOL          = 0.3                 # Spiel für Einbauteile

# Lautsprecher 70 x 30 x 15 mm
SPK_W, SPK_H, SPK_D = 70.0, 30.0, 15.0
SPK_CX, SPK_CZ      = 44.0, 38.0

# OLED-Modul mit 4 Tasten: 44,5 x 27,7 mm (vor dem Druck nachmessen!)
MOD_W, MOD_H        = 44.5, 27.7
MOD_CX, MOD_CZ      = 108.0, 38.0
MOD_RECESS          = 0.8          # Front innen dünner (1,6 mm) -> Tasten ragen weiter heraus
WIN_W, WIN_H        = 41.0, 24.0   # Ausschnitt für Display + Tasten

# ESP32-C3 SuperMini 22,5 x 18 mm, USB-C zeigt nach hinten,
# Stiftleisten nach OBEN eingelötet (Dupont-Stecker von oben, ca. 30 mm Platz)
ESP_W, ESP_L        = 18.0, 23.5   # Länge inkl. USB-C-Überstand
ESP_CX              = 104.0
ESP_PAD             = 2.0          # Auflage über dem Boden (Platz für Lötstummel der Stiftleisten)
PCB_T               = 1.0
ESP_RAIL_H          = 1.3          # Seitenführung über der Platine
USB_CZ              = WALL + ESP_PAD + PCB_T + 1.6   # Mitte der USB-C-Buchse

# MAX98357A-Board 18 x 20 mm (blau, 2 Befestigungslöcher an der Klemmen-Seite).
# Schraubklemme (+/−) zeigt nach VORN zum Lautsprecher, Stiftleiste (LRC…Vin) nach hinten.
# Seitliche Schiebeschienen mit Lippen, Einschub von hinten.
AMP_W, AMP_L        = 18.0, 20.0
AMP_CX, AMP_Y0      = 64.0, 21.0
AMP_PCB_T           = 1.6
AMP_PAD             = 3.0          # Auflage: Lötstummel von Klemme/Stiftleiste auf <= 2,5 mm kürzen
AMP_HDR_ZONE        = 4.0          # hinten: Kunststoff der Stiftleiste -> dort keine Lippe
AMP_TERM_W          = 12.5         # Breite der Schraubklemme (vorn, mittig)

# ---------------------------------------------------------------- FRONT-AUFSATZ
# Beschriftungsrahmen (wird auf die Front geklebt) mit Führungsschienen für die
# Schiebeblende. Die Blende fährt nach links über den Lautsprechergrill und hat
# dort passende Schlitze, damit der Ton durchkommt.
FR_T          = 1.2      # Dicke des Rahmens (Klebefläche bis Oberfläche)
FR_X0, FR_X1  = 30.0, 134.0   # Schienenlänge
FR_Z0, FR_Z1  = 18.0, 58.0    # Außenkante unten/oben
CH_GAP        = 0.25     # Spiel der Blende in der Schiene
SH_T          = 1.6      # Dicke der Schiebeblende
BEZ_X0, BEZ_X1 = 83.5, 132.5  # Bereich vor dem Display-Fenster (= Blende geschlossen)

# Lage von Display und Tasten auf dem Modul (bezogen auf die Modulmitte, mm,
# x nach rechts, z nach oben, Blick von vorn). Ermittelt aus dem Foto des Moduls
# (Display links, Tasten ^ v # * übereinander rechts, Stiftleiste oben).
DISP_DX, DISP_DZ  = -5.2, 1.1        # Mitte der sichtbaren Displayfläche
DISP_W,  DISP_H   = 24.5, 13.5       # Ausschnitt (Sichtfläche 23,7 x 12,9)
KEY_DX            = 14.3             # Tasten-Spalte rechts vom Display
KEY_DZ            = (7.85, 2.35, -3.15, -8.65)   # von oben nach unten: K1 ^, K2 v, K3 #, K4 *
KEY_W,   KEY_H    = 7.0, 4.2         # Schlitz im Rahmen (SMD-Taster ca. 6 x 3,5 mm)
# Symbole rechts neben den Tasten (K1..K4) und Legende unter dem Display
KEY_SYM           = ("up", "down", "OK", "menu")
LEGEND            = ("\u25b2 lauter   \u25bc leiser", "OK Sender   \u2261 Men\u00fc")
ENGRAVE           = 0.5      # Gravurtiefe

# Display-Klemmbügel (2 Stück, je 1 Schraube M3 x 8)
MOD_PCB_T           = 1.6          # Platinenstärke des OLED-Moduls
CLAMP_Y0            = 6.0          # Oberkante der Schraubsäulen = Unterseite Bügel
CLAMP_T             = 3.0          # Bügelstärke
CLAMP_W             = 6.0          # Bügelbreite
CORNER_PAD          = 3.4          # Druckfläche auf den Platinenecken (Dreieck)

# Schraubdome (M3 x 8 Blechschraube oder M2,5)
BOSS_D, BOSS_HOLE   = 7.0, 2.6
SCREW_CLEAR         = 3.3

FEET_H              = 2.5


# ------------------------------------------------------------------ HELFER
def rr_points(x0, z0, x1, z1, rt, rb, n=24):
    """Abgerundetes Rechteck (oben rt, unten rb), gegen den Uhrzeigersinn."""
    pts = []
    def arc(cx, cz, r, a0, a1):
        for i in range(n + 1):
            a = math.radians(a0 + (a1 - a0) * i / n)
            pts.append((cx + r * math.cos(a), cz + r * math.sin(a)))
    arc(x1 - rb, z0 + rb, rb, -90, 0)
    arc(x1 - rt, z1 - rt, rt, 0, 90)
    arc(x0 + rt, z1 - rt, rt, 90, 180)
    arc(x0 + rb, z0 + rb, rb, 180, 270)
    return pts

def prism_xz(pts, y0, y1):
    """2D-Profil in der XZ-Ebene, extrudiert von y0 bis y1."""
    cs = CrossSection([pts])
    m = Manifold.extrude(cs, y1 - y0)          # entlang +Z
    m = m.rotate([90, 0, 0])                   # Z -> -Y
    return m.translate([0, y1, 0])

def prism_xy(pts, z0, z1):
    cs = CrossSection([pts])
    return Manifold.extrude(cs, z1 - z0).translate([0, 0, z0])

def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])

def cyl_y(cx, cz, r, y0, y1, n=48):
    c = Manifold.cylinder(y1 - y0, r, r, n)      # entlang Z
    return c.rotate([-90, 0, 0]).translate([cx, y0, cz])

def slot_xz(cx, cz, w, h, y0, y1):
    r = min(w, h) / 2 - 1e-3
    return prism_xz(rr_points(cx - w/2, cz - h/2, cx + w/2, cz + h/2, r, r, 12), y0, y1)

def frame_xz(cx, cz, w, h, t, y0, y1, r=0.6):
    o = rr_points(cx - w/2 - t, cz - h/2 - t, cx + w/2 + t, cz + h/2 + t, r + t, r + t, 6)
    i = rr_points(cx - w/2, cz - h/2, cx + w/2, cz + h/2, r, r, 6)
    return prism_xz(o, y0, y1) - prism_xz(i, y0 - 1, y1 + 1)

def groove_xz(cx, cz, w, h, gw, depth, r=2.0):
    """Zierrille in der Frontfläche (y=0 .. depth)."""
    return frame_xz(cx, cz, w, h, gw, -1, depth, r)

# Positionen der Schraubdome: in die Ecken geschmiegt
def boss_positions():
    pos = []
    # oben: entlang der Diagonale im Radius, unten: an die Wände geschoben
    d = (R_TOP - WALL) - BOSS_D / 2 + 0.6
    k = d / math.sqrt(2)
    pos.append((R_TOP - k, H - R_TOP + k))
    pos.append((W - R_TOP + k, H - R_TOP + k))
    pos.append((WALL + BOSS_D / 2 - 0.6, WALL + BOSS_D / 2 - 0.6))
    pos.append((W - WALL - BOSS_D / 2 + 0.6, WALL + BOSS_D / 2 - 0.6))
    return pos

def clamp_screw_z():
    off = MOD_H / 2 + TOL + 1.2 + 0.4 + CLAMP_W / 2
    return (MOD_CZ + off, MOD_CZ - off)

# ------------------------------------------------------------------ SCHALE
def make_shell():
    outer = prism_xz(rr_points(0, 0, W, H, R_TOP, R_BOT), 0, SHELL_D)
    inner = prism_xz(rr_points(WALL, WALL, W - WALL, H - WALL, R_TOP - WALL, max(0.5, R_BOT - WALL)),
                     WALL, SHELL_D + 1)
    shell = outer - inner

    # Schraubdome über volle Tiefe (druckbar ohne Stützen, Front liegt unten)
    for (bx, bz) in boss_positions():
        boss = cyl_y(bx, bz, BOSS_D / 2, WALL - 0.1, SHELL_D)
        shell = shell + (boss ^ prism_xz(rr_points(0.01, 0.01, W - 0.01, H - 0.01, R_TOP, R_BOT), 0, SHELL_D))
        shell = shell - cyl_y(bx, bz, BOSS_HOLE / 2, SHELL_D - 14, SHELL_D + 1)

    # --- Lautsprechergrill: waagerechte Schlitze (klassisch)
    n_slots, pitch, sh = 7, 4.0, 2.0
    z_start = SPK_CZ - (n_slots - 1) * pitch / 2
    for i in range(n_slots):
        shell = shell - slot_xz(SPK_CX, z_start + i * pitch, SPK_W - 6, sh, -1, WALL + 1)
    # Zierrille um den Grill
    shell = shell - groove_xz(SPK_CX, SPK_CZ, SPK_W + 2, SPK_H + 6, 1.0, 0.6, 3)
    # Lautsprecher-Halterahmen innen
    shell = shell + frame_xz(SPK_CX, SPK_CZ, SPK_W + 2 * TOL, SPK_H + 2 * TOL, 1.2, WALL - 0.1, WALL + 5)

    # --- OLED-/Tastenmodul
    # Tasche innen (Front dort nur 1,6 mm)
    shell = shell - box(MOD_CX - MOD_W/2 - TOL, MOD_CX + MOD_W/2 + TOL, WALL - MOD_RECESS, WALL + 0.1,
                        MOD_CZ - MOD_H/2 - TOL, MOD_CZ + MOD_H/2 + TOL)
    # Fenster für Display und Tasten
    shell = shell - prism_xz(rr_points(MOD_CX - WIN_W/2, MOD_CZ - WIN_H/2, MOD_CX + WIN_W/2, MOD_CZ + WIN_H/2,
                                       1.5, 1.5, 8), -1, WALL + 1)
    # Führung innen: nur 4 Eckwinkel -> Stiftleiste/Dupont-Stecker dürfen an
    # jeder Kante sitzen (gerade nach hinten oder gewinkelt zur Seite)
    fr = frame_xz(MOD_CX, MOD_CZ, MOD_W + 2 * TOL + 0.2, MOD_H + 2 * TOL + 0.2, 1.2, WALL - 0.2, CLAMP_Y0 - 0.3, 0.3)
    keep = Manifold()
    for sx in (-1, 1):
        for sz in (-1, 1):
            cx = MOD_CX + sx * (MOD_W / 2 + 0.5)
            cz = MOD_CZ + sz * (MOD_H / 2 + 0.5)
            keep = keep + box(cx - 5, cx + 5, WALL - 1, WALL + 5, cz - 5, cz + 5)
    shell = shell + (fr ^ keep)
    # Schraubsäulen für die beiden Klemmbügel (oben und unten mittig)
    for zc in clamp_screw_z():
        shell = shell + cyl_y(MOD_CX, zc, 3.2, WALL - 0.1, CLAMP_Y0)
        shell = shell - cyl_y(MOD_CX, zc, BOSS_HOLE / 2, 1.0, CLAMP_Y0 + 1)
    # Zierrahmen-Rille ums Fenster
    shell = shell - groove_xz(MOD_CX, MOD_CZ, WIN_W + 5, WIN_H + 5, 1.0, 0.6, 3)

    # --- Zierlinien unten (Retro-Sockelleiste)
    shell = shell - box(4, W - 4, -1, 0.6, 9.0, 9.8)

    # --- ESP32-C3-Halter: Einschub von hinten, Rückwand drückt auf die USB-Buchse
    y1 = SHELL_D
    y0 = y1 - ESP_L - TOL
    x0, x1 = ESP_CX - ESP_W/2 - TOL, ESP_CX + ESP_W/2 + TOL
    zf = WALL - 0.1
    zp = WALL + ESP_PAD                    # Unterseite Platine
    zt = zp + PCB_T                        # Oberseite Platine
    # Auflage nur in der Mitte -> Lötstummel der Stiftleisten an den Rändern frei
    cradle = box(ESP_CX - 4.5, ESP_CX + 4.5, y0, y1 - 0.5, zf, zp)
    # Seitenwände (ohne Lippe, die Stiftleisten sitzen direkt an der Kante)
    cradle += box(x0 - 1.2, x0, y0 - 1.2, y1, zf, zt + ESP_RAIL_H)
    cradle += box(x1, x1 + 1.2, y0 - 1.2, y1, zf, zt + ESP_RAIL_H)
    # Anschlag vorn mit zwei Haltekrallen über die Platinenkante (neben der Keramikantenne)
    cradle += box(x0 - 1.2, x1 + 1.2, y0 - 1.2, y0, zf, zt + ESP_RAIL_H)
    for sx in (-1, 1):
        cx = ESP_CX + sx * 5.0
        cradle += box(cx - 1.2, cx + 1.2, y0 - 0.1, y0 + 1.4, zt + 0.15, zt + ESP_RAIL_H)
    shell = shell + cradle

    # --- MAX98357A-Halter: Schiebeschienen links/rechts, Einschub von hinten
    ax0, ax1 = AMP_CX - AMP_W/2 - TOL, AMP_CX + AMP_W/2 + TOL
    ay0, ay1 = AMP_Y0, AMP_Y0 + AMP_L + TOL
    zp = WALL + AMP_PAD
    zt = zp + AMP_PCB_T
    # Auflage nur in der Mitte (Lötstummel der Klemme vorn und der Stiftleiste hinten frei)
    amp = box(ax0 + 2, ax1 - 2, ay0 + 6.5, ay1 - 5.0, WALL - 0.1, zp)
    for (wx0, wx1, lx0, lx1) in [(ax0 - 1.4, ax0, ax0, ax0 + 0.8), (ax1, ax1 + 1.4, ax1 - 0.8, ax1)]:
        amp += box(wx0, wx1, ay0 - 1.4, ay1, WALL - 0.1, zt + 1.4)                       # Schiene
        amp += box(lx0 - 0.1, lx1 + 0.1, ay0 + 1.0, ay1 - AMP_HDR_ZONE, zt + 0.15, zt + 1.4)  # Lippe
    # Anschlag vorn (unter der Platine, die Klemme steht frei darüber)
    amp += box(ax0 - 1.4, ax1 + 1.4, ay0 - 1.4, ay0, WALL - 0.1, zp + 0.8)
    shell = shell + amp

    # --- Füße
    for (fx0, fx1) in [(10, 30), (W - 30, W - 10)]:
        foot = prism_xz(rr_points(fx0, -FEET_H, fx1, 0.5, 1.2, 1.2, 8), 4, SHELL_D - 4)
        shell = shell + foot

    return shell

# ------------------------------------------------------------------ RÜCKWAND
def make_cover():
    # liegt bei y = SHELL_D .. D (Innenfläche bei SHELL_D)
    cov = prism_xz(rr_points(0, 0, W, H, R_TOP, R_BOT), SHELL_D, D)
    # Zentrierkragen, der innen in die Schale greift (unterbrochen an den Domen und an der ESP-Wiege)
    lip_o = rr_points(WALL + TOL, WALL + TOL, W - WALL - TOL, H - WALL - TOL,
                      R_TOP - WALL - TOL, max(0.5, R_BOT - WALL - TOL))
    lip_i = rr_points(WALL + TOL + 1.2, WALL + TOL + 1.2, W - WALL - TOL - 1.2, H - WALL - TOL - 1.2,
                      R_TOP - WALL - TOL - 1.2, 0.5)
    lip = prism_xz(lip_o, SHELL_D - 2.5, SHELL_D + 0.1) - prism_xz(lip_i, SHELL_D - 3, SHELL_D + 1)
    for (bx, bz) in boss_positions():
        lip = lip - cyl_y(bx, bz, BOSS_D / 2 + 1.5, SHELL_D - 4, SHELL_D + 1)
    lip = lip - box(ESP_CX - 14, ESP_CX + 14, SHELL_D - 4, SHELL_D + 1, 0, WALL + 10)
    lip = lip - box(0, W, SHELL_D - 4, SHELL_D + 1, 0, WALL + TOL + 1.3)   # unterer Teil weg (Boden-Einbauten)
    cov = cov + lip

    # Schraublöcher mit Senkung
    for (bx, bz) in boss_positions():
        cov = cov - cyl_y(bx, bz, SCREW_CLEAR / 2, SHELL_D - 5, D + 1)
        cone = Manifold.cylinder(1.8, SCREW_CLEAR / 2, 3.2, 32).rotate([-90, 0, 0]).translate([bx, D - 1.8, bz])
        cov = cov - cone - cyl_y(bx, bz, 3.2, D - 0.01, D + 1)

    # Niederhalter: drückt von oben auf die USB-C-Buchse des ESP32
    usb_top = WALL + ESP_PAD + PCB_T + 3.2
    cov = cov + box(ESP_CX - 4.5, ESP_CX + 4.5, SHELL_D - 6, SHELL_D + 0.1, usb_top + 0.1, usb_top + 2.6)

    # USB-C: Durchbruch + Senkung von außen (Wand dort nur 0,8 mm)
    cov = cov - slot_xz(ESP_CX, USB_CZ, 10.0, 4.4, SHELL_D - 1, D + 1)
    cov = cov - slot_xz(ESP_CX, USB_CZ, 13.5, 7.5, SHELL_D + 0.8, D + 1)

    # Lüftungs-/Bassreflex-Schlitze hinter dem Lautsprecher
    for i in range(6):
        cov = cov - slot_xz(SPK_CX - 25 + i * 10, SPK_CZ + 2, 3.0, 26, SHELL_D - 3, D + 1)

    # Zierrille am Rand
    cov = cov - (prism_xz(rr_points(3, 3, W - 3, H - 3, R_TOP - 3, 1), D - 0.6, D + 1)
                 - prism_xz(rr_points(4, 4, W - 4, H - 4, R_TOP - 4, 0.5), D - 1, D + 2))
    return cov

# ------------------------------------------------------------------ DISPLAY-KLEMMBÜGEL
def make_clamp(top=True):
    """Bügel in Einbaulage (Koordinaten der Schale). Liegt außerhalb der Platinenkontur
    und drückt nur mit dreieckigen Pads auf die 4 Ecken -> Stiftleiste darf an jeder Kante sitzen."""
    sz = 1 if top else -1
    zc = clamp_screw_z()[0 if top else 1]
    half = MOD_W / 2 + TOL + 1.2 + 0.4                     # bis über die Eckführung
    bar = box(MOD_CX - half - 0.5, MOD_CX + half + 0.5, CLAMP_Y0, CLAMP_Y0 + CLAMP_T,
              zc - CLAMP_W / 2, zc + CLAMP_W / 2)
    ypcb = WALL - MOD_RECESS + MOD_PCB_T                     # Rückseite der Modulplatine
    ez = MOD_CZ + sz * MOD_H / 2                             # Platinenkante oben/unten
    for sx in (-1, 1):
        ex = MOD_CX + sx * MOD_W / 2                         # Platinenecke
        # Dreieck auf der Ecke (innerhalb der Platine), Druckfläche
        tri = [(ex, ez), (ex - sx * CORNER_PAD, ez), (ex, ez - sz * CORNER_PAD)]
        if (sx * sz) < 0: tri = tri[::-1]
        pad = prism_xz(tri, ypcb, CLAMP_Y0 + 0.01)
        # Arm vom Bügel zum Pad (oberhalb der Eckführung)
        arm = prism_xz(tri, CLAMP_Y0, CLAMP_Y0 + CLAMP_T) + box(
            min(ex, ex - sx * CORNER_PAD), max(ex, ex - sx * CORNER_PAD), CLAMP_Y0, CLAMP_Y0 + CLAMP_T,
            min(ez, zc), max(ez, zc))
        bar = bar + pad + arm
    # Schraubloch mit Senkung
    bar = bar - cyl_y(MOD_CX, zc, SCREW_CLEAR / 2, CLAMP_Y0 - 1, CLAMP_Y0 + CLAMP_T + 1)
    bar = bar - Manifold.cylinder(1.6, SCREW_CLEAR / 2, 3.1, 32).rotate([-90, 0, 0]).translate(
        [MOD_CX, CLAMP_Y0 + CLAMP_T - 1.6 + 0.001, zc])
    return bar

# ------------------------------------------------------------------ FRONT-AUFSATZ
def _ccw(pts):
    a = sum(x0 * z1 - x1 * z0 for (x0, z0), (x1, z1) in zip(pts, pts[1:] + pts[:1]))
    return pts if a > 0 else pts[::-1]

def prism_xz_multi(polys, y0, y1):
    cs = CrossSection([np.asarray(p, float) for p in polys], FillRule.EvenOdd)
    return Manifold.extrude(cs, y1 - y0).rotate([90, 0, 0]).translate([0, y1, 0])

def text_polys(txt, x, z, size, anchor="center"):
    """Text als Polygone (mm) in der XZ-Ebene, Blick von vorn."""
    fp = FontProperties(family="DejaVu Sans", weight="bold")
    tp = TextPath((0, 0), txt, size=size, prop=fp)
    polys = [p for p in tp.to_polygons() if len(p) > 2]
    if not polys: return []
    allp = np.vstack(polys)
    w = allp[:, 0].max() - allp[:, 0].min()
    dx = x - allp[:, 0].min() - (w / 2 if anchor == "center" else (w if anchor == "right" else 0))
    dz = z - (allp[:, 1].max() + allp[:, 1].min()) / 2
    return [p + [dx, dz] for p in polys]

def symbol_polys(sym, x, z, s=3.0):
    if sym == "left":  return [_ccw([(x - s/2, z), (x + s/2, z + s/2), (x + s/2, z - s/2)])]
    if sym == "right": return [_ccw([(x + s/2, z), (x - s/2, z + s/2), (x - s/2, z - s/2)])]
    if sym == "up":    return [_ccw([(x, z + s/2), (x - s/2, z - s/2), (x + s/2, z - s/2)])]
    if sym == "down":  return [_ccw([(x, z - s/2), (x + s/2, z + s/2), (x - s/2, z + s/2)])]
    if sym == "menu":  return [_ccw([(x - s/2, z + d - 0.3), (x + s/2, z + d - 0.3), (x + s/2, z + d + 0.3), (x - s/2, z + d + 0.3)])
                               for d in (-s/3, 0, s/3)]
    return text_polys(sym, x, z, s * 0.8)

def rail_profile(bottom=True):
    """Schwalbenschwanz-Schiene im (z, y)-Schnitt, y < 0 = vor der Front."""
    z0, zi = FR_Z0, FR_Z0 + 2.0              # Außenkante, Innenkante Schienenwand
    y_base, y_lip, y_top = -FR_T, -FR_T - SH_T - 2 * CH_GAP - 0.4, -FR_T - SH_T - 2 * CH_GAP - 1.4
    pts = [(z0, 0.0), (z0 + 5.0, 0.0), (z0 + 5.0, y_base), (zi, y_base),
           (zi + (y_base - y_lip), y_lip), (z0 + 5.0, y_lip), (z0 + 5.0, y_top), (z0, y_top)]
    if not bottom:
        m = (FR_Z0 + FR_Z1) / 2
        pts = [(2 * m - z, y) for (z, y) in pts]
    return pts

def make_frame():
    mcx, mcz = MOD_CX, MOD_CZ
    # Grundplatte vor dem Display + Schienenbasis
    base = box(BEZ_X0, BEZ_X1, -FR_T, 0, FR_Z0, FR_Z1)
    rails = Manifold()
    for bottom in (True, False):
        rails = rails + rail_x(rail_profile(bottom), FR_X0, FR_X1)
    frame = base + rails
    # Endanschlag rechts (Blende stoppt bündig über dem Display)
    frame = frame + box(BEZ_X1, FR_X1, -FR_T - SH_T - 2 * CH_GAP - 1.4, 0, FR_Z0, FR_Z1)
    # Ausschnitte: Display und Tasten
    dx, dz = mcx + DISP_DX, mcz + DISP_DZ
    frame = frame - prism_xz(rr_points(dx - DISP_W/2, dz - DISP_H/2, dx + DISP_W/2, dz + DISP_H/2, 1.2, 1.2, 6), -FR_T - 1, 1)
    kx = mcx + KEY_DX
    for kz in KEY_DZ:
        frame = frame - prism_xz(rr_points(kx - KEY_W/2, mcz + kz - KEY_H/2, kx + KEY_W/2, mcz + kz + KEY_H/2,
                                           0.8, 0.8, 4), -FR_T - 1, 1)
    # Gravuren: Symbole rechts neben den Tasten, Legende unter dem Display
    polys = []
    for sym, kz in zip(KEY_SYM, KEY_DZ):
        polys += symbol_polys(sym, kx + KEY_W / 2 + 3.3, mcz + kz, 2.8)
    ly = dz - DISP_H / 2 - 3.6
    lx = dx - DISP_W / 2 - 1.0
    for j, line in enumerate(LEGEND):
        polys += text_polys(line, lx, ly - j * 3.6, 2.4, anchor="left")
    # Zierrahmen um das Display
    o = rr_points(dx - DISP_W/2 - 1.6, dz - DISP_H/2 - 1.6, dx + DISP_W/2 + 1.6, dz + DISP_H/2 + 1.6, 2.6, 2.6, 6)
    i_ = rr_points(dx - DISP_W/2 - 1.0, dz - DISP_H/2 - 1.0, dx + DISP_W/2 + 1.0, dz + DISP_H/2 + 1.0, 2.0, 2.0, 6)
    polys += [o, i_]
    if polys:
        frame = frame - prism_xz_multi(polys, -FR_T - 1, -FR_T + ENGRAVE)
    return frame

def rail_x(pts_zy, x0, x1):
    """(z, y)-Profil entlang X von x0 bis x1 extrudieren."""
    cs = CrossSection([_ccw([(z, y) for (z, y) in pts_zy])])   # 2D: u = z, v = y
    m = Manifold.extrude(cs, x1 - x0)                          # Punkte (u, v, w)
    # Ziel: x = w + x0, y = v, z = u.  Rotation: erst um Y (+90): (u,v,w) -> (w, v, -u)
    m = m.rotate([0, 90, 0])
    # jetzt (x=w, y=v, z=-u) -> an XY spiegeln, um z = u zu erhalten
    m = m.mirror([0, 0, 1])
    return m.translate([x0, 0, 0])

def make_shutter(open_pos=False):
    """Schiebeblende in Einbaulage (geschlossen = vor dem Display)."""
    zi0 = FR_Z0 + 2.0 + CH_GAP                 # Innenkante Schiene + Spiel
    zi1 = FR_Z1 - 2.0 - CH_GAP
    y_in, y_out = -FR_T - CH_GAP, -FR_T - CH_GAP - SH_T
    w = BEZ_X1 - BEZ_X0 - 0.4
    x0 = BEZ_X0 + 0.2 if not open_pos else FR_X0 + 5.3   # offen: liegt am Endstopper an
    x1 = x0 + w
    # Querschnitt mit 45°-Fasen passend zur Schwalbenschwanz-Schiene
    prof = [(zi0, y_in), (zi1, y_in), (zi1 - SH_T, y_out), (zi0 + SH_T, y_out)]
    sh = rail_x(prof, x0, x1)
    # Schlitze passend zum Lautsprechergrill (gleiche Höhe und Teilung)
    n_slots, pitch, shh = 7, 4.0, 2.0
    z_start = SPK_CZ - (n_slots - 1) * pitch / 2
    for i in range(n_slots):
        sh = sh - slot_xz(x0 + 6 + (w - 9) / 2, z_start + i * pitch, w - 9, shh, y_out - 1, y_in + 1)
    # Griffleiste links
    sh = sh + prism_xz(rr_points(x0 + 1.2, zi0 + 3, x0 + 3.6, zi1 - 3, 1.0, 1.0, 6), y_out - 2.2, y_out + 0.01)
    return sh

def make_plug():
    """Endstopper: wird nach dem Einschieben der Blende links in die untere Schiene geklebt."""
    zi0 = FR_Z0 + 2.0 + CH_GAP + 0.1
    y_in, y_out = -FR_T - CH_GAP - 0.05, -FR_T - CH_GAP - SH_T + 0.05
    prof = [(zi0, y_in), (zi0 + 6, y_in), (zi0 + 6, y_out), (zi0 + SH_T, y_out)]
    return rail_x(prof, FR_X0, FR_X0 + 5)

# ------------------------------------------------------------------ EXPORT
def to_trimesh(m):
    mesh = m.to_mesh()
    return trimesh.Trimesh(vertices=np.array(mesh.vert_properties)[:, :3],
                           faces=np.array(mesh.tri_verts), process=False)

if __name__ == "__main__":
    shell = make_shell()
    cover = make_cover()
    t_shell, t_cover = to_trimesh(shell), to_trimesh(cover)
    print("Schale  :", t_shell.is_watertight, t_shell.bounds.round(2).tolist(), round(t_shell.volume / 1000, 1), "cm3")
    print("Rückwand:", t_cover.is_watertight, t_cover.bounds.round(2).tolist(), round(t_cover.volume / 1000, 1), "cm3")

    # Zusammenbau-Ansicht für Kontrolle
    t_cl = [to_trimesh(make_clamp(t)) for t in (True, False)]
    for k in t_cl: print("Bügel   :", k.is_watertight, k.bounds.round(2).tolist())
    trimesh.util.concatenate([t_shell, t_cover] + t_cl).export("assembly_preview.stl")

    # Druckausrichtung: Schale mit Front nach unten (y=0 -> Druckbett), Rückwand flach (Außenseite unten)
    R = trimesh.transformations.rotation_matrix
    s = t_shell.copy(); s.apply_transform(R(math.radians(90), [1, 0, 0]))       # y -> z
    s.apply_translation(-s.bounds[0])
    c = t_cover.copy(); c.apply_transform(R(math.radians(-90), [1, 0, 0]))
    c.apply_translation(-c.bounds[0])
    c.apply_translation([0, s.bounds[1][1] + 8, 0])
    # Schale: Front muss unten liegen -> prüfen
    s.export("RetroRadio_Schale.stl"); c.export("RetroRadio_Rueckwand.stl")

    # Klemmbügel: flach, Bügelrücken auf dem Bett, Pads zeigen nach oben
    clamps = []
    for i, top in enumerate((True, False)):
        k = to_trimesh(make_clamp(top))
        k.apply_transform(R(math.radians(90), [1, 0, 0]))     # y -> z (Pads zeigen nach unten)
        k.apply_transform(R(math.radians(180), [1, 0, 0]))    # umdrehen -> Pads oben
        k.apply_translation(-k.bounds[0])
        k.apply_translation([W + 10, i * 22.0, 0])
        clamps.append(k)
    clamps[0].export("RetroRadio_Display_Klemmbuegel.stl")

    scene = trimesh.Scene()
    scene.add_geometry(s, node_name="Schale", geom_name="Schale")
    scene.add_geometry(c, node_name="Rueckwand", geom_name="Rueckwand")
    scene.add_geometry(clamps[0], node_name="Klemmbuegel_oben", geom_name="Klemmbuegel_oben")
    scene.add_geometry(clamps[1], node_name="Klemmbuegel_unten", geom_name="Klemmbuegel_unten")
    scene.export("RetroRadio_Gehaeuse.3mf")

    # Front-Aufsatz: eigene Druckdatei (Rahmen, Schiebeblende, Endstopper)
    def lay(m, dx, dy):
        t = to_trimesh(m)
        t.apply_transform(R(math.radians(-90), [1, 0, 0]))     # Außenseite nach oben, Klebefläche unten
        t.apply_translation(-t.bounds[0])
        t.apply_translation([dx, dy, 0])
        return t
    f  = lay(make_frame(),   0, 0)
    sh = lay(make_shutter(), 0, f.bounds[1][1] + 6)
    pl = lay(make_plug(),    sh.bounds[1][0] + 8, f.bounds[1][1] + 6)
    for t, n in [(f, "Beschriftungsrahmen"), (sh, "Schiebeblende"), (pl, "Endstopper")]:
        print(f"{n:20s}", t.is_watertight, t.extents.round(1).tolist())
        t.export(f"RetroRadio_{n}.stl")
    sc2 = trimesh.Scene()
    sc2.add_geometry(f,  node_name="Beschriftungsrahmen", geom_name="Beschriftungsrahmen")
    sc2.add_geometry(sh, node_name="Schiebeblende",       geom_name="Schiebeblende")
    sc2.add_geometry(pl, node_name="Endstopper",          geom_name="Endstopper")
    sc2.export("RetroRadio_Front_Aufsatz.3mf")
    print("3MF geschrieben.")
