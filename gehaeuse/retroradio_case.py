#!/usr/bin/env python3
"""
RetroRadio – kompaktes Gehäuse v3 (Python + manifold3d + trimesh)

Gerundeter Korpus im Stil kleiner Röhrenradios: Schlitzgrill links, Display-Fenster
mit 4 losen Tastenkappen rechts, umlaufende Zierlinien.

v3: Lautsprecher 17 mm tief; ESP32-C3 mit Stiftleisten nach unten (Dupont-Stecker)
steht hochkant an der rechten Wand; Verstärker hängt in Schienen unter dem Deckel;
Front ohne vertiefte Flächen, alles stützenfrei druckbar (Front auf dem Druckbett).

v3.7: Rückwand passt auch für den ESP32-S3 SuperMini: Finger auf der Stiftseite nur noch mittig,
      keine Finger mehr neben der USB-Buchse (dort sitzen beim S3 die Lötstellen der ersten Pins).

Erzeugt:
  RetroRadio_Gehaeuse.3mf      Schale + Rückwand + 4 Tastenkappen, druckfertig ausgerichtet,
                               ZWEIFARBIG: Schriftzug und Tastensymbole sind eigene Teile
                               (Filament 2), in Bambu Studio / OrcaSlicer schon zugeordnet
  RetroRadio_Schale.stl / RetroRadio_Schale_Schriftzug.stl / RetroRadio_Rueckwand.stl
  RetroRadio_Tastenkappen.stl / RetroRadio_Tastenkappen_Symbole.stl

Koordinaten: X = Breite, Y = Tiefe (Front bei y = 0), Z = Höhe (Boden bei z = 0), mm.

  pip install manifold3d trimesh lxml networkx matplotlib
  python3 retroradio_case.py
"""
import math
import numpy as np
import trimesh
from manifold3d import Manifold, CrossSection, FillRule, JoinType
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties

# ====================================================================== PARAMETER
W, H, D      = 102.0, 67.0, 46.0   # Außenmaße (D inkl. Rückwand)
R_PROF       = 10.0                # Eckenradius oben (Frontansicht)
R_BOT        = 6.0                 # Eckenradius unten
CHAMF        = 1.2                 # 45°-Fase an Front- und Rückkante
WALL_F       = 2.0                 # Frontwand
WALL_S       = 2.0                 # Seiten, Deckel, Boden
COVER_T      = 2.4                 # Rückwand
SHELL_D      = D - COVER_T
TOL          = 0.3

# --- Lautsprecher 70 x 30 x 17 (Kalotte mittig), liegt unten links hinter dem Grill
SPK_W, SPK_H, SPK_D = 70.0, 30.0, 17.0
SPK_CORNER_L = 10.0                # Halter nur an den oberen Ecken, Schenkel je 10 mm
SPK_X0, SPK_Z0      = WALL_S + 1.7, WALL_S + 0.4

# --- Schlitzgrill (Frontansicht): senkrechte Schlitze, durchgehend -> druckt ohne Brücken
GR_X0, GR_X1 = 6.0, 50.5
GR_Z0, GR_Z1 = 6.0, H - 6.0
GR_R         = 6.0                 # Eckenradius des Grillfelds
GR_SLOT, GR_PITCH = 1.8, 3.4       # Schlitzbreite, Abstand
GROOVE_W, GROOVE_D = 0.8, 0.4      # gravierte Zierlinien vorn (schmal -> druckbar)

# --- OLED-Modul 44,5 x 27,7 mit 4 Tasten (Display links, Tasten ^ v # * rechts)
MOD_W, MOD_H   = 44.5, 27.7
MOD_CX         = GR_X1 + 1.5 + MOD_W / 2 + TOL          # rechts neben dem Grill
MOD_CZ         = SPK_Z0 + SPK_H + TOL + 1.6 + MOD_H / 2  # über dem Lautsprecher
MOD_PCB_T      = 1.6
MOD_HOLES      = (19.75, 11.35)    # Befestigungslöcher ±x/±z ab Modulmitte >>> nachmessen
POST_D, POST_PILOT = 4.6, 1.7      # Schraubsäulen für M2 x 6 Blechschrauben
POST_TIP_D, POST_TIP_L = 3.0, 2.2  # dünnes Ende (neben dem Display-Glas)
DISP_DX, DISP_DZ   = -4.7, 0.6     # Sichtfläche relativ zur Modulmitte (nach Probedruck: 0,5 mm rechts, 0,5 mm tiefer)
DISP_W, DISP_H     = 25.0, 14.0    # Fensteröffnung innen
KEY_DX             = 14.3
KEY_DZ             = (7.85, 2.35, -3.15, -8.65)  # ^ v # *
KEY_H              = 2.5           # Höhe der Taster über der Platine   >>> nachmessen

# --- lose Tastenkappen: werden von INNEN eingesetzt (vor dem Display-Modul).
#     Der Stößel mit dem Symbol schaut vorn 1 mm durch das Loch, der Kragen hinten
#     liegt an der Wand an, das Modul dahinter hält die Kappen.
CAP_SHAFT  = (6.2, 3.6)            # Stößel durch die Front (B x H), vorn mit Symbol
CAP_HOLE   = (6.6, 4.0)            # Loch in der Front (0,2 mm Luft je Seite)
CAP_FLANGE = (7.6, 5.0)            # Kragen hinter der Front, 0,5 mm Auflage je Seite
CAP_OUT    = 1.0                   # so weit steht die Taste vorn heraus
CAP_FL_T0  = 1.25                  # Bezugsmaß für die Lage des Moduls (unverändert)
CAP_FL_T   = CAP_FL_T0 + 0.4       # Kragen hinten 0,4 mm dicker (Probedruck: Kappen erreichten die Taster nicht)
CAP_SYM    = ("up", "down", "OK", "menu")
# Tiefenlage (y): Taster-Oberkante und Platine ergeben sich daraus
Y_FLANGE0  = WALL_F + 0.15
Y_KEYTOP   = Y_FLANGE0 + CAP_FL_T0 + 0.1                # Lage der Taster/des Moduls bleibt
Y_PCB      = Y_KEYTOP + KEY_H                           # Vorderseite Modulplatine

# --- ESP32-C3 SuperMini, Stiftleisten nach UNTEN eingelötet (Dupont-Buchsen gesteckt).
#     Steht hochkant an der rechten Wand: Bauteilseite (USB-C, Chip) zur Wand,
#     Stifte zeigen waagerecht ins Gehäuse. Einschub von hinten, USB-C in der Rückwand.
ESP_W, ESP_PCB_L, USB_OVER = 18.0, 22.5, 1.0   # Platine 18 x 22,5, USB-C steht 1 mm über
PCB_T        = 1.0                 # Nennmaß (Deckel-Finger und USB-Öffnung sind darauf ausgelegt)
ESP_SLOT     = 1.6                 # Schlitz am Antennen-Ende ab Bauteilseite (Platinen 0,8 ... 1,45 mm)
ESP_ZTOL     = 0.3
ESP_HOLD_DZ  = 1.0                 # Halter am Antennen-Ende 1 mm höher (Probedruck); Rückwand unverändert
ESP_X_COMP   = 95.0                # Bauteilseite der Platine (x)
ESP_Z0       = 9.5                 # Unterkante der Platine (über dem Schraubdom unten rechts)
ESP_HDR      = 2.5                 # Kunststoff der Stiftleiste
PIN_FREE     = 4.5                 # Rückwand-Finger Stiftseite: so weit von beiden Längskanten frei (Leisten + Dupont)
DUPONT_L     = 14.0                # Dupont-Buchse
ESP_Y0       = None                # wird unten aus der Gehäusetiefe berechnet
USB_W, USB_T = 8.94, 3.26

# --- MAX98357A 18 x 20: hängt waagerecht in Schienen unter dem Deckel, oben links.
#     Platz für Dupont-Stecker nach unten UND nach oben, Schraubklemme vorn.
AMP_W, AMP_L  = 18.0, 20.0
AMP_CX        = 26.0
AMP_Z_BOT     = 38.4               # Unterseite der Platine
AMP_PCB_T     = 1.6
AMP_HDR_ZONE  = 4.5                # hinten: Stiftleiste, dort keine Schienenlippen
AMP_SIDE_CLR  = -0.3               # je Seite; Innenweite 17,4 mm (zwei Probedrucke: je 0,6 mm zu breit)

# --- Rückwand-Verschraubung (M3 x 8 Blechschrauben)
BOSS_D, BOSS_HOLE, SCREW_CLEAR, BOSS_LEN = 7.0, 2.6, 3.3, 9.0

FEET_H = 2.0
BADGE_LINE1, BADGE_SIZE1 = "Smo\u2019s", 4.6      # Schriftzug unten rechts, zweizeilig
BADGE_LINE2, BADGE_SIZE2 = "RetroRadio", 6.4
INLAY_D    = 0.6                   # Tiefe der farbigen Einlagen (3 Schichten à 0,2 mm)
INLAY_GROW = 0.12                  # Schrift/Symbole je Seite verdicken

SHELL_D_ = D - 2.4
ESP_Y0   = SHELL_D_ - 0.2 - USB_OVER - ESP_PCB_L      # Vorderkante ESP-Platine
AMP_Y0   = SHELL_D_ - 3.5 - AMP_L                      # Vorderkante Verstärker

# ====================================================================== HELFER
def rr_points(x0, z0, x1, z1, r, n=20, rb=None):
    lim = lambda v: max(0.05, min(v, (x1 - x0) / 2 - 1e-3, (z1 - z0) / 2 - 1e-3))
    r = lim(r); rb = r if rb is None else lim(rb)
    pts = []
    for cx, cz, a0, rr in [(x1 - rb, z0 + rb, -90, rb), (x1 - r, z1 - r, 0, r), (x0 + r, z1 - r, 90, r), (x0 + rb, z0 + rb, 180, rb)]:
        for i in range(n + 1):
            a = math.radians(a0 + 90 * i / n)
            pts.append((cx + rr * math.cos(a), cz + rr * math.sin(a)))
    return pts

def prism_xz(pts, y0, y1, fill=FillRule.Positive, multi=False, grow=0.0):
    polys = [np.asarray(p, float) for p in pts] if multi else [np.asarray(pts, float)]
    cs = CrossSection(polys, fill)
    if grow:
        cs = cs.offset(grow, JoinType.Round, 2.0, 24)      # Striche verdicken (druckbar mit 0,4er Düse)
    return Manifold.extrude(cs, y1 - y0).rotate([90, 0, 0]).translate([0, y1, 0])

def _yz_prism(pts_yz, x0, x1):
    """Polygon in der y-z-Ebene, in x von x0 bis x1 extrudiert."""
    pts = _ccw([(float(y), float(z)) for (y, z) in pts_yz])
    m = Manifold.extrude(CrossSection([np.asarray(pts, float)], FillRule.Positive), x1 - x0)
    # Extrusion läuft in +z; Achsen tauschen: (u,v,w) -> x=w, y=u, z=v
    return m.transform(np.array([[0, 0, 1, x0], [1, 0, 0, 0], [0, 1, 0, 0]], float))

def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])

def cyl_y(cx, cz, r, y0, y1, n=40):
    return Manifold.cylinder(y1 - y0, r, r, n).rotate([-90, 0, 0]).translate([cx, y0, cz])

def rrect(cx, cz, w, h, r, y0, y1):
    return prism_xz(rr_points(cx - w/2, cz - h/2, cx + w/2, cz + h/2, r), y0, y1)

def profile(inset=0.0):
    return rr_points(inset, inset, W - inset, H - inset, R_PROF - inset, rb=R_BOT - inset)

def body(y0, y1, inset=0.0, chamfer_front=False, chamfer_back=False):
    """Gerundeter Korpus von y0 bis y1, optional mit 45°-Fase vorn/hinten."""
    a = y0 + (CHAMF if chamfer_front else 0)
    b = y1 - (CHAMF if chamfer_back else 0)
    m = prism_xz(profile(inset), a, b)
    if chamfer_front:
        m = m + Manifold.batch_hull([prism_xz(profile(inset + CHAMF), y0, y0 + 0.01),
                                     prism_xz(profile(inset), a, a + 0.01)])
    if chamfer_back:
        m = m + Manifold.batch_hull([prism_xz(profile(inset), b - 0.01, b),
                                     prism_xz(profile(inset + CHAMF), y1 - 0.01, y1)])
    return m

def _ccw(pts):
    a = sum(x0 * z1 - x1 * z0 for (x0, z0), (x1, z1) in zip(pts, pts[1:] + pts[:1]))
    return pts if a > 0 else pts[::-1]

def text_polys(txt, x, z, size, family="DejaVu Sans", style="normal"):
    tp = TextPath((0, 0), txt, size=size, prop=FontProperties(family=family, weight="bold", style=style))
    polys = [p for p in tp.to_polygons() if len(p) > 2]
    allp = np.vstack(polys)
    dx = x - (allp[:, 0].max() + allp[:, 0].min()) / 2
    dz = z - (allp[:, 1].max() + allp[:, 1].min()) / 2
    return [p + [dx, dz] for p in polys]

def symbol_polys(sym, x, z, s):
    if sym == "up":   return [_ccw([(x, z + s/2), (x - s/2, z - s/2), (x + s/2, z - s/2)])]
    if sym == "down": return [_ccw([(x, z - s/2), (x + s/2, z + s/2), (x - s/2, z + s/2)])]
    if sym == "menu": return [_ccw([(x - s/2, z + d - 0.25), (x + s/2, z + d - 0.25),     # nach dem Verdicken
                                    (x + s/2, z + d + 0.25), (x - s/2, z + d + 0.25)]) for d in (-1.2, 0, 1.2)]  # 0,45 mm Abstand
    return text_polys(sym, x, z, s * 1.2)

def badge_polys():
    bx0, bx1 = GR_X1 + 3.0, W - 6.0
    cx = (bx0 + bx1) / 2
    bz = (SPK_Z0 + 4 + MOD_CZ - MOD_H / 2 - 1) / 2
    p = text_polys(BADGE_LINE1, cx, bz + 7.2, BADGE_SIZE1, "DejaVu Serif", "italic")
    p += text_polys(BADGE_LINE2, cx, bz + 0.4, BADGE_SIZE2, "DejaVu Serif", "italic")
    p.append(_ccw([(bx0 + 4, bz - 4.6), (bx1 - 4, bz - 4.6), (bx1 - 4, bz - 3.9), (bx0 + 4, bz - 3.9)]))
    return p

def make_badge():
    """Farbige Einlage für den Schriftzug (bündig mit der Front)."""
    return prism_xz(badge_polys(), 0, INLAY_D, FillRule.EvenOdd, multi=True, grow=INLAY_GROW)

def boss_positions():
    kt = ((R_PROF - WALL_S) - BOSS_D / 2 + 0.5) / math.sqrt(2)
    rb = WALL_S + BOSS_D / 2 - 0.5                        # unten: an die Wände geschoben
    return [(rb, rb), (W - rb, rb),
            (R_PROF - kt, H - R_PROF + kt), (W - R_PROF + kt, H - R_PROF + kt)]

def key_pos(i):
    return MOD_CX + KEY_DX, MOD_CZ + KEY_DZ[i]

# ====================================================================== SCHALE
def make_shell():
    outer = body(0, SHELL_D, 0, chamfer_front=True)
    inner = prism_xz(profile(WALL_S), WALL_F, SHELL_D + 1)
    shell = outer - inner

    # --- Zierlinien rundum (vorn und hinten)
    for yz in (5.0, SHELL_D - 4.0):
        ring = prism_xz(profile(0), yz, yz + 0.9) - prism_xz(profile(0.5), yz - 1, yz + 2)
        shell = shell - ring

    # --- Schraubdome für die Rückwand: nur hinten, mit 45°-Stütze (stützenfrei druckbar)
    clip = prism_xz(profile(0.05), 0, SHELL_D)
    for (bx, bz) in boss_positions():
        y0 = SHELL_D - BOSS_LEN
        cx, cz = (W / 2 - bx), (H / 2 - bz)
        n = math.hypot(cx, cz); ux, uz = -cx / n, -cz / n      # Richtung zur Ecke
        tip = (bx + ux * (BOSS_D / 2), bz + uz * (BOSS_D / 2))
        boss = cyl_y(bx, bz, BOSS_D / 2, y0, SHELL_D)
        boss = boss + Manifold.batch_hull([cyl_y(bx, bz, BOSS_D / 2, y0, y0 + 0.01),
                                           cyl_y(tip[0], tip[1], 0.3, y0 - BOSS_D, y0 - BOSS_D + 0.01)])
        shell = shell + (boss ^ clip)
        shell = shell - cyl_y(bx, bz, BOSS_HOLE / 2, y0 - 0.5, SHELL_D + 1)

    # --- Schlitzgrill: senkrechte Schlitze mit runden Enden, folgen der Feldrundung
    fx0, fx1, fz0, fz1 = GR_X0, GR_X1, GR_Z0, GR_Z1
    slots = Manifold()
    n = int((fx1 - fx0 - 2 * 1.6) // GR_PITCH) + 1
    xs0 = (fx0 + fx1) / 2 - (n - 1) * GR_PITCH / 2
    for i in range(n):
        x = xs0 + i * GR_PITCH
        dx = max(0.0, max(fx0 + GR_R - x, x - (fx1 - GR_R)))   # in der Eckenzone kürzer
        cut = GR_R - math.sqrt(max(0.0, GR_R ** 2 - dx ** 2))
        z0, z1 = fz0 + 1.8 + cut, fz1 - 1.8 - cut
        if z1 - z0 > 4:
            slots = slots + rrect(x, (z0 + z1) / 2, GR_SLOT, z1 - z0, GR_SLOT / 2 - 0.01, -1, WALL_F + 1)
    shell = shell - slots
    # gravierte Zierlinie um den Grill
    ring = rrect((fx0 + fx1) / 2, (fz0 + fz1) / 2, fx1 - fx0 + 2 * GROOVE_W, fz1 - fz0 + 2 * GROOVE_W, GR_R + GROOVE_W, -1, GROOVE_D) - \
           rrect((fx0 + fx1) / 2, (fz0 + fz1) / 2, fx1 - fx0, fz1 - fz0, GR_R, -2, 2)
    shell = shell - ring

    # --- Lautsprecher-Halter hinter dem Grill: nur die beiden oberen Ecken (je 10 mm lange Winkel),
    #     unten kein Rahmen mehr (Lautsprecher liegt auf dem Boden und an der Frontwand an)
    sx0, sz0 = SPK_X0, SPK_Z0
    sx1, sz1 = sx0 + SPK_W + 2 * TOL, sz0 + SPK_H + 2 * TOL
    rim = box(sx0 - 1.2, sx1 + 1.2, WALL_F - 0.1, WALL_F + 6, sz0 - 1.2, sz1 + 1.2) - \
          box(sx0, sx1, WALL_F - 1, WALL_F + 7, sz0, sz1)
    L = SPK_CORNER_L
    corners = box(sx0 - 2, sx0 + L, WALL_F - 1, WALL_F + 7, sz1 - L, sz1 + 2) + \
              box(sx1 - L, sx1 + 2, WALL_F - 1, WALL_F + 7, sz1 - L, sz1 + 2)
    rim = (rim ^ corners) ^ prism_xz(profile(WALL_S - 0.2), 0, SHELL_D)       # an die Außenwände angepasst
    shell = shell + rim

    # --- Bedienfeld: nur eine gravierte Zierlinie (keine vertiefte Fläche -> nichts schwebt)
    pcx = MOD_CX + 0.5
    pw, ph = MOD_W - 1.0, MOD_H + 1.0
    ring = rrect(pcx, MOD_CZ, pw + 2 * GROOVE_W, ph + 2 * GROOVE_W, 3.0 + GROOVE_W, -1, GROOVE_D) - \
           rrect(pcx, MOD_CZ, pw, ph, 3.0, -2, 2)
    shell = shell - ring
    # Display-Fenster: gerade Wände, nur 0,8 mm Fase an der Vorderkante
    dx, dz = MOD_CX + DISP_DX, MOD_CZ + DISP_DZ
    win = Manifold.batch_hull([rrect(dx, dz, DISP_W + 1.6, DISP_H + 1.6, 1.8, -0.5, 0.0),
                               rrect(dx, dz, DISP_W, DISP_H, 1.0, 0.8, 0.81)])
    shell = shell - win - rrect(dx, dz, DISP_W, DISP_H, 1.0, 0, WALL_F + 1)
    # Löcher für die Tastenkappen
    for i in range(4):
        kx, kz = key_pos(i)
        shell = shell - rrect(kx, kz, CAP_HOLE[0], CAP_HOLE[1], 0.8, -1, WALL_F + 1)
        # 0,4-mm-Fase vorn: gleicht die breitgedrückte erste Schicht aus (Front liegt auf dem Bett)
        shell = shell - Manifold.batch_hull([rrect(kx, kz, CAP_HOLE[0] + 0.8, CAP_HOLE[1] + 0.8, 1.2, -0.5, 0.0),
                                             rrect(kx, kz, CAP_HOLE[0], CAP_HOLE[1], 0.8, 0.4, 0.41)])

    # --- Schraubsäulen für das Modul (M2 x 6 durch die Befestigungslöcher)
    for sx in (-1, 1):
        for sz in (-1, 1):
            px, pz = MOD_CX + sx * MOD_HOLES[0], MOD_CZ + sz * MOD_HOLES[1]
            shell = shell + cyl_y(px, pz, POST_D / 2, WALL_F - 0.1, Y_PCB - POST_TIP_L)
            shell = shell + cyl_y(px, pz, POST_TIP_D / 2, Y_PCB - POST_TIP_L - 0.01, Y_PCB)
            shell = shell - cyl_y(px, pz, POST_PILOT / 2, 1.2, Y_PCB + 1)

    # --- Typenschild: Schriftzug mit Zierlinie, Vertiefung für die farbige Einlage
    shell = shell - prism_xz(badge_polys(), -1, INLAY_D, FillRule.EvenOdd, multi=True, grow=INLAY_GROW)

    inner_clip = prism_xz(profile(WALL_S - 0.3), WALL_F - 0.3, SHELL_D)   # bis in die Wände

    # --- ESP32-C3-Halter: hochkant an der rechten Wand.
    #     USB-Ende: die USB-Buchse sitzt in der Öffnung der Rückwand (legt Höhe und Wandabstand fest).
    #     Antennen-Ende: Halter mit 2-mm-Schlitz und Anschlag, fasst nur die ersten 1,0 mm der Kante
    #     (Stiftleisten beginnen erst 1,1 mm hinter der Kante, Bauteilseite bleibt frei).
    xc = ESP_X_COMP
    xs = xc - ESP_SLOT
    ez0, ez1 = ESP_Z0 + ESP_HOLD_DZ, ESP_Z0 + ESP_W + ESP_HOLD_DZ
    yf = ESP_Y0 - 0.5                                  # Anschlag 0,5 mm Luft für längere Platinen
    tz = ESP_ZTOL
    t = 0.15
    hz0, hz1 = ez0 - tz - 1.6, ez1 + tz + 1.6
    blk = box(xs - 1.6, W, yf - 1.6, yf + 1.5, hz0, hz1)
    blk = blk - box(xs, W + 1, yf, yf + 5, ez0 - tz, ez1 + tz)                 # Schlitz + Bauteilseite frei
    blk = blk - box(xs - 2, W + 1, yf + 1.5 - 0.01, yf + 5, hz0 - 1, hz1 + 1)
    # die Finger oben/unten nur 1,0 mm tief (Stiftleisten!), der Finger auf der Stiftseite ebenso
    blk = blk - box(xs - 2, W + 1, yf + 1.0, yf + 5, hz0 - 1, hz1 + 1)
    ramp = Manifold.batch_hull([box(xs - 1.6, W, yf - 1.6, yf - 1.59, hz0, hz1),
                                box(W - 3, W, yf - 1.6 - 9, yf - 1.6 - 8.99, hz0, hz1)])
    shell = shell + ((blk + ramp) ^ inner_clip)

    # --- Verstärker-Schienen: hängen am Deckel, vorn 45° angeschrägt (stützenfrei)
    ax0, ax1 = AMP_CX - AMP_W / 2, AMP_CX + AMP_W / 2
    ay0, ay_lip = AMP_Y0, AMP_Y0 + AMP_L - AMP_HDR_ZONE
    zb, zt = AMP_Z_BOT, AMP_Z_BOT + AMP_PCB_T
    zr = zb - 1.0                                      # Unterkante der Schienen
    a = Manifold()
    c = AMP_SIDE_CLR
    for (wx0, wx1, lx0, lx1) in [(ax0 - c - 1.4, ax0 - c, ax0 - c - 0.5, ax0 + 0.9),     # Lippen greifen 0,5 mm
                                 (ax1 + c, ax1 + c + 1.4, ax1 - 0.9, ax1 + c + 0.5)]:    # in die Wand (sauber verbunden)
        hz = H + 1 - zr
        prof = [(ay0 - 1.2, zr), (ay_lip, zr), (ay_lip, H + 1), (ay0 - 1.2 - hz, H + 1)]
        a += _yz_prism(prof, wx0, wx1)
        a += box(lx0, lx1, ay0 - 1.0, ay_lip, zr + 0.01, zb - t)     # Lippe unten
        a += box(lx0, lx1, ay0 - 1.0, ay_lip, zt + t, zt + 1.0)       # Lippe oben
        a += box(lx0, lx1, ay0 - 1.0, ay0, zr + 0.01, zt + 1.0)       # Anschlag vorn
    shell = shell + (a ^ inner_clip)

    # --- Füße (zwei Leisten)
    for (fx0, fx1) in [(9, 24), (W - 24, W - 9)]:
        shell = shell + prism_xz(rr_points(fx0, -FEET_H, fx1, 0.6, 1.0), 5, SHELL_D - 5)
    return shell

# ====================================================================== RÜCKWAND
def make_cover():
    cov = body(SHELL_D, D, 0, chamfer_back=True)
    # Zentrierkragen innen (an Domen, ESP und Boden unterbrochen)
    lip = prism_xz(profile(WALL_S + TOL), SHELL_D - 2.5, SHELL_D + 0.1) - \
          prism_xz(profile(WALL_S + TOL + 1.2), SHELL_D - 3, SHELL_D + 1)
    for (bx, bz) in boss_positions():
        lip = lip - cyl_y(bx, bz, BOSS_D / 2 + 1.5, SHELL_D - 4, SHELL_D + 1)
    lip = lip - box(0, W, SHELL_D - 4, SHELL_D + 1, 0, WALL_S + 12)
    lip = lip - box(ESP_X_COMP - 8, W, SHELL_D - 4, SHELL_D + 1, 0, ESP_Z0 + ESP_W + 4)   # ESP
    cov = cov + lip
    # Schraublöcher mit Senkung
    for (bx, bz) in boss_positions():
        cov = cov - cyl_y(bx, bz, SCREW_CLEAR / 2, SHELL_D - 5, D + 1)
        cov = cov - Manifold.cylinder(1.8, SCREW_CLEAR / 2, 3.2, 32).rotate([-90, 0, 0]).translate([bx, D - 1.8, bz])
    # Gabel für das hintere Ende der ESP-Platine (hält sie gegen den Zug der Dupont-Kabel)
    xc, xp = ESP_X_COMP, ESP_X_COMP - PCB_T
    ez0, ez1 = ESP_Z0, ESP_Z0 + ESP_W
    pcb_back = SHELL_D - 0.2 - USB_OVER
    yb = pcb_back - 0.8
    # Stiftseite: nur in der Mitte zwischen den beiden Stiftleisten (Reihen 15,24 mm auseinander).
    # Beim ESP32-S3 SuperMini (9 Pins je Seite) beginnen die Leisten direkt an der USB-Kante,
    # ein durchgehender Finger stößt dort an Kunststoff und Dupont-Stecker.
    cov = cov + box(xp - 0.15 - 1.2, xp - 0.15, yb, SHELL_D + 0.1, ez0 + PIN_FREE, ez1 - PIN_FREE)
    # Bauteilseite: keine Finger mehr neben der USB-Buchse. Beim ESP32-S3 SuperMini sitzen dort die
    # Lötstellen der ersten Pins (Leisten reichen bis an die USB-Kante). Zur Wand hin hält die
    # USB-Buchse in ihrer Öffnung die Platine, zur Gehäusemitte der Finger auf der Stiftseite.
    # USB-C-Ausschnitt mit Senkung (Wand dort 0,8 mm), Buchse liegt hochkant
    ux, uz = xc + USB_T / 2, ez0 + ESP_W / 2
    cov = cov - rrect(ux, uz, USB_T + 0.9, USB_W + 0.9, 1.9, SHELL_D - 1, D + 1)
    cov = cov - rrect(ux, uz, 7.5, 13.5, 3.0, SHELL_D + 0.8, D + 1)
    # Lüftungs-/Bassreflex-Schlitze hinter dem Lautsprecher und oben
    for i in range(7):
        x = 14 + i * 6.0
        cov = cov - rrect(x, 24, 2.6, 22, 1.25, SHELL_D - 3, D + 1)
    # Zierlinie
    ring = prism_xz(profile(3.5), D - 0.5, D + 1) - prism_xz(profile(4.3), D - 1, D + 2)
    cov = cov - ring
    return cov

# ====================================================================== TASTENKAPPEN
def make_cap(i, laid_flat=True):
    """Tastenkappe in Einbaulage: Stößel vorn (y < 0 steht heraus), Kragen hinter der Front."""
    kx, kz = key_pos(i)
    y_face = -CAP_OUT
    shaft = rrect(kx, kz, CAP_SHAFT[0], CAP_SHAFT[1], 0.9, y_face, Y_FLANGE0 + 0.01)
    flange = rrect(kx, kz, CAP_FLANGE[0], CAP_FLANGE[1], 1.0, Y_FLANGE0, Y_FLANGE0 + CAP_FL_T)
    # Kragen an den Schraubsäulen des Moduls freischneiden (0,3 mm Luft)
    for sx in (-1, 1):
        for sz in (-1, 1):
            flange = flange - cyl_y(MOD_CX + sx * MOD_HOLES[0], MOD_CZ + sz * MOD_HOLES[1], POST_D / 2 + 0.3,
                                    Y_FLANGE0 - 1, Y_FLANGE0 + CAP_FL_T + 1)
    cap = shaft + flange
    sym = symbol_polys(CAP_SYM[i], kx, kz, 2.6)
    cap = cap - prism_xz(sym, y_face - 1, y_face + INLAY_D, FillRule.EvenOdd, multi=True, grow=INLAY_GROW)
    return cap

def make_cap_symbol(i):
    """Farbige Einlage für das Tastensymbol (bündig mit der Stirnfläche)."""
    kx, kz = key_pos(i)
    y_face = -CAP_OUT
    return prism_xz(symbol_polys(CAP_SYM[i], kx, kz, 2.6), y_face, y_face + INLAY_D, FillRule.EvenOdd, multi=True,
                    grow=INLAY_GROW)

# ====================================================================== EXPORT
def to_trimesh(m):
    x = m.to_mesh()
    return trimesh.Trimesh(np.array(x.vert_properties)[:, :3], np.array(x.tri_verts), process=False)

def write_3mf(path, objects):
    """objects: [(Name, [(Teilname, trimesh, Filament), ...]), ...]
    Jedes Objekt besteht aus Teilen (3MF-Komponenten). Für Bambu Studio / OrcaSlicer
    wird die Filamentzuordnung in Metadata/model_settings.config mitgeliefert."""
    import zipfile
    from xml.sax.saxutils import quoteattr
    res, build, cfg = [], [], []
    oid = 1
    for name, parts in objects:
        comp_ids = []
        cfg_parts = []
        for pname, mesh, ext in parts:
            v = "".join(f'<vertex x="{a:.6f}" y="{b:.6f}" z="{c:.6f}"/>' for a, b, c in mesh.vertices)
            t = "".join(f'<triangle v1="{a}" v2="{b}" v3="{c}"/>' for a, b, c in mesh.faces)
            res.append(f'<object id="{oid}" type="model" name={quoteattr(pname)}><mesh><vertices>{v}</vertices>'
                       f'<triangles>{t}</triangles></mesh></object>')
            comp_ids.append(oid)
            cfg_parts.append(f'    <part id="{oid}" subtype="normal_part">\n'
                             f'      <metadata key="name" value={quoteattr(pname)}/>\n'
                             f'      <metadata key="extruder" value="{ext}"/>\n    </part>\n')
            oid += 1
        comps = "".join(f'<component objectid="{c}"/>' for c in comp_ids)
        res.append(f'<object id="{oid}" type="model" name={quoteattr(name)}><components>{comps}</components></object>')
        build.append(f'<item objectid="{oid}"/>')
        cfg.append(f'  <object id="{oid}">\n    <metadata key="name" value={quoteattr(name)}/>\n'
                   f'    <metadata key="extruder" value="{parts[0][2]}"/>\n' + "".join(cfg_parts) + '  </object>\n')
        oid += 1
    model = ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="de-DE" '
             'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">'
             '<metadata name="Title">RetroRadio Gehaeuse</metadata><resources>' + "".join(res) +
             '</resources><build>' + "".join(build) + '</build></model>')
    ctypes = ('<?xml version="1.0" encoding="UTF-8"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
              '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
              '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>'
              '<Default Extension="config" ContentType="text/xml"/></Types>')
    rels = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Target="/3D/3dmodel.model" Id="rel0" '
            'Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", ctypes)
        z.writestr("_rels/.rels", rels)
        z.writestr("3D/3dmodel.model", model)
        z.writestr("Metadata/model_settings.config",
                   '<?xml version="1.0" encoding="UTF-8"?>\n<config>\n' + "".join(cfg) + '</config>\n')

if __name__ == "__main__":
    R = trimesh.transformations.rotation_matrix
    shell, cover, badge = make_shell(), make_cover(), make_badge()
    caps = [make_cap(i) for i in range(4)]
    syms = [make_cap_symbol(i) for i in range(4)]
    ts, tc = to_trimesh(shell), to_trimesh(cover)
    print("Schale  :", ts.is_watertight, ts.bounds.round(1).tolist(), round(ts.volume / 1000, 1), "cm3")
    print("Rückwand:", tc.is_watertight, tc.bounds.round(1).tolist())
    print("Einlagen: Schriftzug", round((badge ^ shell).volume(), 3), "mm³ Überlappung,",
          "Symbole", round(sum((syms[i] ^ caps[i]).volume() for i in range(4)), 3), "mm³ Überlappung")
    print("Modul-Mitte:", round(MOD_CX, 2), round(MOD_CZ, 2), " Platine vorn bei y =", round(Y_PCB, 2))
    print("ESP vorn bei y =", round(ESP_Y0, 2), " Verstärker vorn bei y =", round(AMP_Y0, 2))

    def place(meshes, rot, offset):
        """gleiche Lage für Körper und Einlage: drehen, an der Gruppe ausrichten, verschieben"""
        out = [m.copy() for m in meshes]
        for m in out: m.apply_transform(rot)
        lo = np.min([m.bounds[0] for m in out], axis=0)
        for m in out: m.apply_translation(offset - lo)
        return out
    s, sb = place([ts, to_trimesh(badge)], R(math.radians(90), [1, 0, 0]), np.zeros(3))
    c, = place([tc], R(math.radians(-90), [1, 0, 0]), np.array([0, s.bounds[1][1] + 6, 0]))
    kp, kc = [], []
    for i in range(4):
        k, ksym = place([to_trimesh(caps[i]), to_trimesh(syms[i])], R(math.radians(-90), [1, 0, 0]),
                        np.array([i * 10.0, c.bounds[1][1] + 6, 0]))     # Kragen unten, Symbol oben -> kein Überhang
        kp.append(k); kc.append(ksym)
    s.export("RetroRadio_Schale.stl"); sb.export("RetroRadio_Schale_Schriftzug.stl"); c.export("RetroRadio_Rueckwand.stl")
    trimesh.util.concatenate(kp).export("RetroRadio_Tastenkappen.stl")
    trimesh.util.concatenate(kc).export("RetroRadio_Tastenkappen_Symbole.stl")
    objs = [("Schale", [("Schale", s, 1), ("Schriftzug", sb, 2)]),
            ("Rueckwand", [("Rueckwand", c, 1)])]
    for i in range(4):
        objs.append((f"Taste_{i+1}_{CAP_SYM[i]}", [(f"Kappe_{CAP_SYM[i]}", kp[i], 1), (f"Symbol_{CAP_SYM[i]}", kc[i], 2)]))
    write_3mf("RetroRadio_Gehaeuse.3mf", objs)
    allb = np.array([m.bounds for m in [s, c] + kp])
    print("Druckplatte:", (allb[:, 1].max(0) - allb[:, 0].min(0)).round(1).tolist())
    print("3MF geschrieben (zweifarbig).")
