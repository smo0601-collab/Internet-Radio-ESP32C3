#!/usr/bin/env python3
"""
RetroRadio – kompaktes Gehäuse v2 (Python + manifold3d + trimesh)

Gerundeter Korpus im Stil kleiner Röhrenradios: gelochter Lautsprechergrill links,
Display-Fenster mit 4 losen Tastenkappen rechts, umlaufende Zierlinien.

Erzeugt:
  RetroRadio_Gehaeuse.3mf      Schale + Rückwand + 4 Tastenkappen, druckfertig ausgerichtet
  RetroRadio_Schale.stl / RetroRadio_Rueckwand.stl / RetroRadio_Tastenkappen.stl

Koordinaten: X = Breite, Y = Tiefe (Front bei y = 0), Z = Höhe (Boden bei z = 0), mm.

  pip install manifold3d trimesh lxml networkx matplotlib
  python3 retroradio_case.py
"""
import math
import numpy as np
import trimesh
from manifold3d import Manifold, CrossSection, FillRule
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties

# ====================================================================== PARAMETER
W, H, D      = 102.0, 67.0, 44.0   # Außenmaße (D inkl. Rückwand)
R_PROF       = 10.0                # Eckenradius oben (Frontansicht)
R_BOT        = 6.0                 # Eckenradius unten
CHAMF        = 1.2                 # 45°-Fase an Front- und Rückkante
WALL_F       = 2.0                 # Frontwand
WALL_S       = 2.0                 # Seiten, Deckel, Boden
COVER_T      = 2.4                 # Rückwand
SHELL_D      = D - COVER_T
TOL          = 0.3

# --- Lautsprecher 70 x 30 x 15 (Kalotte mittig), liegt unten links hinter dem Grill
SPK_W, SPK_H, SPK_D = 70.0, 30.0, 15.0
SPK_X0, SPK_Z0      = WALL_S + 1.7, WALL_S + 0.4

# --- Lochgrill (Frontansicht)
GR_X0, GR_X1 = 6.0, 50.5
GR_Z0, GR_Z1 = 6.0, H - 6.0
GR_HOLE, GR_PITCH = 1.9, 3.1

# --- OLED-Modul 44,5 x 27,7 mit 4 Tasten (Display links, Tasten ^ v # * rechts)
MOD_W, MOD_H   = 44.5, 27.7
MOD_CX         = GR_X1 + 1.5 + MOD_W / 2 + TOL          # rechts neben dem Grill
MOD_CZ         = SPK_Z0 + SPK_H + TOL + 1.6 + MOD_H / 2  # über dem Lautsprecher
MOD_PCB_T      = 1.6
MOD_HOLES      = (19.75, 11.35)    # Befestigungslöcher ±x/±z ab Modulmitte >>> nachmessen
POST_D, POST_PILOT = 4.6, 1.7      # Schraubsäulen für M2 x 6 Blechschrauben
POST_TIP_D, POST_TIP_L = 3.0, 2.2  # dünnes Ende (neben dem Display-Glas)
DISP_DX, DISP_DZ   = -5.2, 1.1     # Sichtfläche relativ zur Modulmitte
DISP_W, DISP_H     = 25.0, 14.0    # Fensteröffnung innen
KEY_DX             = 14.3
KEY_DZ             = (7.85, 2.35, -3.15, -8.65)  # ^ v # *
KEY_H              = 2.5           # Höhe der Taster über der Platine   >>> nachmessen

# --- lose Tastenkappen
CAP_HEAD   = (6.4, 4.6)            # Kopf vorn (B x H)
CAP_SHAFT  = (5.0, 3.4)            # Schaft durch die Front
CAP_HOLE   = (5.4, 3.8)            # Loch in der Front
CAP_FLANGE = (6.0, 4.6)            # Kragen hinter der Front (hält die Kappe)
CAP_GAP    = 0.6                   # Luft Kopf -> Front (Tastweg)
CAP_HEAD_T = 1.3
CAP_FL_T   = 0.9
CAP_SYM    = ("up", "down", "OK", "menu")
# Tiefenlage (y): Taster-Oberkante und Platine ergeben sich daraus
Y_FLANGE0  = WALL_F + 0.15
Y_KEYTOP   = Y_FLANGE0 + CAP_FL_T + 0.35 + 0.1          # Stößel 0,35 + 0,1 Luft
Y_PCB      = Y_KEYTOP + KEY_H                           # Vorderseite Modulplatine

# --- ESP32-C3 SuperMini (Stiftleisten nach oben, USB-C hinten)
ESP_W, ESP_L  = 18.0, 23.5
ESP_CX        = 80.0
ESP_PAD, PCB_T = 2.0, 1.0
ESP_RAIL_H    = 1.3

# --- MAX98357A 18 x 20 (Schraubklemme vorn Richtung Lautsprecher)
AMP_W, AMP_L  = 18.0, 20.0
AMP_CX        = 36.0
AMP_Y0        = WALL_F + SPK_D + 3.0
AMP_PCB_T, AMP_PAD, AMP_HDR_ZONE = 1.6, 3.0, 4.0

# --- Rückwand-Verschraubung (M3 x 8 Blechschrauben)
BOSS_D, BOSS_HOLE, SCREW_CLEAR, BOSS_LEN = 7.0, 2.6, 3.3, 9.0

FEET_H = 2.0
BADGE_TEXT = "RetroRadio"         # gravierter Schriftzug unten rechts
BADGE_SIZE = 6.0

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

def prism_xz(pts, y0, y1, fill=FillRule.Positive, multi=False):
    polys = [np.asarray(p, float) for p in pts] if multi else [np.asarray(pts, float)]
    cs = CrossSection(polys, fill)
    return Manifold.extrude(cs, y1 - y0).rotate([90, 0, 0]).translate([0, y1, 0])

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
    if sym == "menu": return [_ccw([(x - s/2, z + d - 0.28), (x + s/2, z + d - 0.28),
                                    (x + s/2, z + d + 0.28), (x - s/2, z + d + 0.28)]) for d in (-s/3, 0, s/3)]
    return text_polys(sym, x, z, s * 0.75)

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

    # --- Lochgrill: vertieftes Feld mit Löchern im Wabenraster
    shell = shell - rrect((GR_X0 + GR_X1) / 2, (GR_Z0 + GR_Z1) / 2, GR_X1 - GR_X0, GR_Z1 - GR_Z0, 5.0, -1, 0.6)
    holes = []
    row = 0
    z = GR_Z0 + 2.6
    while z < GR_Z1 - 2.4:
        x = GR_X0 + 2.6 + (GR_PITCH / 2 if row % 2 else 0)
        while x < GR_X1 - 2.4:
            # Abstand zu den Rundungen des Felds und zu den Schraubdomen
            ok = all(math.hypot(x - bx, z - bz) > BOSS_D / 2 + 2.0 for bx, bz in boss_positions())
            if ok: holes.append((x, z))
            x += GR_PITCH
        z += GR_PITCH * math.sqrt(3) / 2
        row += 1
    hm = Manifold()
    for (x, z) in holes:
        hm = hm + cyl_y(x, z, GR_HOLE / 2, -1, WALL_F + 1, 12)
    shell = shell - hm

    # --- Lautsprecher-Rahmen hinter dem Grill (Lautsprecher liegt an der Frontwand an)
    sx0, sz0 = SPK_X0, SPK_Z0
    sx1, sz1 = sx0 + SPK_W + 2 * TOL, sz0 + SPK_H + 2 * TOL
    rim = box(sx0 - 1.2, sx1 + 1.2, WALL_F - 0.1, WALL_F + 6, sz0 - 1.2, sz1 + 1.2) - \
          box(sx0, sx1, WALL_F - 1, WALL_F + 7, sz0, sz1)
    rim = rim ^ prism_xz(profile(WALL_S - 0.2), 0, SHELL_D)       # an die Außenwände angepasst
    # Klemmrippen (halten den Lautsprecher saugend, etwas Heißkleber genügt)
    for xx in (sx0 + 12, sx1 - 12):
        rim = rim + box(xx - 0.6, xx + 0.6, WALL_F + 1, WALL_F + 6, sz1 - 0.25, sz1)
        rim = rim + box(xx - 0.6, xx + 0.6, WALL_F + 1, WALL_F + 6, sz0, sz0 + 0.25)
    shell = shell + rim

    # --- Bedienfeld: leicht vertiefte Fläche um Display und Tasten
    pcx = MOD_CX + 0.5
    shell = shell - rrect(pcx, MOD_CZ, MOD_W - 1.0, MOD_H + 1.0, 3.0, -1, 0.5)
    # Display-Fenster mit 45°-Schräge nach vorn
    dx, dz = MOD_CX + DISP_DX, MOD_CZ + DISP_DZ
    win = Manifold.batch_hull([rrect(dx, dz, DISP_W + 2 * (WALL_F - 0.5), DISP_H + 2 * (WALL_F - 0.5), 2.0, -0.5, 0.5),
                               rrect(dx, dz, DISP_W, DISP_H, 1.0, WALL_F - 0.01, WALL_F + 0.01)])
    shell = shell - win - rrect(dx, dz, DISP_W, DISP_H, 1.0, 0, WALL_F + 1)
    # Löcher für die Tastenkappen
    for i in range(4):
        kx, kz = key_pos(i)
        shell = shell - rrect(kx, kz, CAP_HOLE[0], CAP_HOLE[1], 0.8, -1, WALL_F + 1)

    # --- Schraubsäulen für das Modul (M2 x 6 durch die Befestigungslöcher)
    for sx in (-1, 1):
        for sz in (-1, 1):
            px, pz = MOD_CX + sx * MOD_HOLES[0], MOD_CZ + sz * MOD_HOLES[1]
            shell = shell + cyl_y(px, pz, POST_D / 2, WALL_F - 0.1, Y_PCB - POST_TIP_L)
            shell = shell + cyl_y(px, pz, POST_TIP_D / 2, Y_PCB - POST_TIP_L - 0.01, Y_PCB)
            shell = shell - cyl_y(px, pz, POST_PILOT / 2, 1.2, Y_PCB + 1)

    # --- Typenschild: gravierter Schriftzug mit Zierlinie unter dem Bedienfeld
    bx0, bx1 = GR_X1 + 3.0, W - 6.0
    bz = (SPK_Z0 + 4 + MOD_CZ - MOD_H / 2 - 1) / 2
    polys = text_polys(BADGE_TEXT, (bx0 + bx1) / 2, bz + 1.2, BADGE_SIZE, "DejaVu Serif", "italic")
    polys.append(_ccw([(bx0 + 4, bz - 4.2), (bx1 - 4, bz - 4.2), (bx1 - 4, bz - 3.6), (bx0 + 4, bz - 3.6)]))
    shell = shell - prism_xz(polys, -1, 0.5, FillRule.EvenOdd, multi=True)

    # --- ESP32-C3-Halter (Einschub von hinten, Rückwand drückt auf die USB-Buchse)
    y1 = SHELL_D
    y0 = y1 - ESP_L - TOL
    x0, x1 = ESP_CX - ESP_W/2 - TOL, ESP_CX + ESP_W/2 + TOL
    zf = WALL_S - 0.1
    zp = WALL_S + ESP_PAD
    zt = zp + PCB_T
    c = box(ESP_CX - 4.5, ESP_CX + 4.5, y0, y1 - 0.5, zf, zp)
    c += box(x0 - 1.2, x0, y0 - 1.2, y1, zf, zt + ESP_RAIL_H)
    c += box(x1, x1 + 1.2, y0 - 1.2, y1, zf, zt + ESP_RAIL_H)
    c += box(x0 - 1.2, x1 + 1.2, y0 - 1.2, y0, zf, zt + ESP_RAIL_H)
    for s in (-1, 1):
        cx = ESP_CX + s * 5.0
        c += box(cx - 1.2, cx + 1.2, y0 - 0.1, y0 + 1.4, zt + 0.15, zt + ESP_RAIL_H)
    # dort freischneiden, wo der Lautsprecher (Rückseite) sitzt
    c = c - box(SPK_X0 - 0.5, SPK_X0 + SPK_W + 2 * TOL + 0.4, 0, WALL_F + SPK_D + 0.4, 0, SPK_Z0 + SPK_H + 1)
    shell = shell + c

    # --- MAX98357A-Halter (Schiebeschienen, Einschub von hinten)
    ax0, ax1 = AMP_CX - AMP_W/2 - TOL, AMP_CX + AMP_W/2 + TOL
    ay0, ay1 = AMP_Y0, AMP_Y0 + AMP_L + TOL
    zp = WALL_S + AMP_PAD
    zt = zp + AMP_PCB_T
    a = box(ax0 + 2, ax1 - 2, ay0 + 6.5, ay1 - 5.0, WALL_S - 0.1, zp)
    for (wx0, wx1, lx0, lx1) in [(ax0 - 1.4, ax0, ax0, ax0 + 0.8), (ax1, ax1 + 1.4, ax1 - 0.8, ax1)]:
        a += box(wx0, wx1, ay0 - 1.4, ay1, WALL_S - 0.1, zt + 1.4)
        a += box(lx0 - 0.1, lx1 + 0.1, ay0 + 1.0, ay1 - AMP_HDR_ZONE, zt + 0.15, zt + 1.4)
    a += box(ax0 - 1.4, ax1 + 1.4, ay0 - 1.4, ay0, WALL_S - 0.1, zp + 0.8)
    shell = shell + a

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
    cov = cov + lip
    # Schraublöcher mit Senkung
    for (bx, bz) in boss_positions():
        cov = cov - cyl_y(bx, bz, SCREW_CLEAR / 2, SHELL_D - 5, D + 1)
        cov = cov - Manifold.cylinder(1.8, SCREW_CLEAR / 2, 3.2, 32).rotate([-90, 0, 0]).translate([bx, D - 1.8, bz])
    # Niederhalter auf der USB-C-Buchse
    usb_top = WALL_S + ESP_PAD + PCB_T + 3.2
    cov = cov + box(ESP_CX - 4.5, ESP_CX + 4.5, SHELL_D - 6, SHELL_D + 0.1, usb_top + 0.1, usb_top + 2.6)
    # USB-C-Ausschnitt mit Senkung (Wand dort 0,8 mm)
    usb_cz = WALL_S + ESP_PAD + PCB_T + 1.6
    cov = cov - rrect(ESP_CX, usb_cz, 10.0, 4.4, 2.1, SHELL_D - 1, D + 1)
    cov = cov - rrect(ESP_CX, usb_cz, 13.5, 7.5, 3.0, SHELL_D + 0.8, D + 1)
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
    """Kappe in Einbaulage (Kopf vorn) bzw. flach zum Drucken (Kopf unten)."""
    kx, kz = key_pos(i)
    y_head0 = -CAP_GAP - CAP_HEAD_T
    head = rrect(kx, kz, CAP_HEAD[0], CAP_HEAD[1], 1.3, y_head0, -CAP_GAP)
    shaft = rrect(kx, kz, CAP_SHAFT[0], CAP_SHAFT[1], 0.7, -CAP_GAP - 0.01, Y_FLANGE0 + 0.01)
    flange = rrect(kx, kz, CAP_FLANGE[0], CAP_FLANGE[1], 0.9, Y_FLANGE0, Y_FLANGE0 + CAP_FL_T)
    nub = cyl_y(kx, kz, 1.0, Y_FLANGE0 + CAP_FL_T - 0.01, Y_FLANGE0 + CAP_FL_T + 0.35, 24)
    cap = head + shaft + flange + nub
    sym = symbol_polys(CAP_SYM[i], kx, kz, 2.6)
    cap = cap - prism_xz(sym, y_head0 - 1, y_head0 + 0.45, FillRule.EvenOdd, multi=True)
    return cap

# ====================================================================== EXPORT
def to_trimesh(m):
    x = m.to_mesh()
    return trimesh.Trimesh(np.array(x.vert_properties)[:, :3], np.array(x.tri_verts), process=False)

if __name__ == "__main__":
    R = trimesh.transformations.rotation_matrix
    shell, cover = make_shell(), make_cover()
    caps = [make_cap(i) for i in range(4)]
    ts, tc = to_trimesh(shell), to_trimesh(cover)
    print("Schale  :", ts.is_watertight, ts.bounds.round(1).tolist(), round(ts.volume / 1000, 1), "cm3")
    print("Rückwand:", tc.is_watertight, tc.bounds.round(1).tolist())
    print("Modul-Mitte:", round(MOD_CX, 2), round(MOD_CZ, 2), " Platine vorn bei y =", round(Y_PCB, 2))

    # Druckausrichtung
    s = ts.copy(); s.apply_transform(R(math.radians(90), [1, 0, 0])); s.apply_translation(-s.bounds[0])
    c = tc.copy(); c.apply_transform(R(math.radians(-90), [1, 0, 0])); c.apply_translation(-c.bounds[0])
    c.apply_translation([0, s.bounds[1][1] + 6, 0])
    kp = []
    for i, m in enumerate(caps):
        t = to_trimesh(m); t.apply_transform(R(math.radians(90), [1, 0, 0]))   # Kopf (vorn) nach unten
        t.apply_translation(-t.bounds[0]); t.apply_translation([i * 9.0, c.bounds[1][1] + 6, 0])
        kp.append(t)
    caps_t = trimesh.util.concatenate(kp)
    s.export("RetroRadio_Schale.stl"); c.export("RetroRadio_Rueckwand.stl"); caps_t.export("RetroRadio_Tastenkappen.stl")
    sc = trimesh.Scene()
    sc.add_geometry(s, node_name="Schale", geom_name="Schale")
    sc.add_geometry(c, node_name="Rueckwand", geom_name="Rueckwand")
    for i, t in enumerate(kp):
        sc.add_geometry(t, node_name=f"Taste_{i+1}_{CAP_SYM[i]}", geom_name=f"Taste_{i+1}")
    sc.export("RetroRadio_Gehaeuse.3mf")
    print("Druckplatte:", (sc.bounds[1] - sc.bounds[0]).round(1).tolist())
    print("3MF geschrieben.")
