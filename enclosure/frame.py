"""Shallow wall frame, in millimetres. +Y is up and +Z points away from the wall."""
from itertools import product
from math import cos, pi, sin
from pathlib import Path

import cadquery as cq

OUT = Path(__file__).resolve().parent
W, H = 86, 112
FLOOR, SHOULDER = 1.4, 9.0
MAT_BACK, MAT_FACE = 9.8, 11.2
ART_Y, WINDOW = 10.0, 28.0
M2 = 1.65  # Blind pilot diameter. Tune to the filament and screws.
CORNERS = [(i * 37.5, j * 47.5) for i, j in product((-1, 1), repeat=2)]
PCB_X, PCB_Y = 7, -29.8
PCB = [(PCB_X + x, PCB_Y) for x in (-19.6, 19.6)]
# Rev B.3 SW2 is a top-operated Omron B3U-1000P. All heights reference the wall.
PTT_X, PTT_Y = PCB_X - 14.1, PCB_Y - 14.2
SWITCH_TOP = 2.6 + 1.6 + 1.6  # post + PCB + switch
GAP, STROKE = .25, .50
CAP_W, CAP_D, PLAY = 5.6, 1.76, .25
FLANGE_Z = SHOULDER - 1.44
# The optical centre is 2.76 mm right of the carrier centre with the flex left.
PANEL = [(x - 2.76, y + ART_Y) for x, y in product((-21.5, 21.5), (-14, 14))]


def slab(w, h, z0, z1, x=0, y=0):
    return cq.Workplane("XY", origin=(x, y, z0)).rect(w, h).extrude(z1 - z0)


def pins(points, diameter, z0, z1):
    return (cq.Workplane("XY", origin=(0, 0, z0)).pushPoints(points)
            .circle(diameter / 2).extrude(z1 - z0))


def moulding():
    # Cross section (inset, height from the shoulder). The last three points
    # form a self-supporting 45-degree seat over the edge of the mat.
    profile = [(0, 0), (0, 3.05), (.75, 3.8), (2.1, 3.8), (2.7, 3.2)]
    for x in (3.85, 5.95, 8.05):
        for n in range(9):
            a = pi * n / 8
            profile.append((x - cos(a), 3.2 + .58 * sin(a)))
    profile += [(9.4, 3.2), (9.4, 2.7), (9.85, 2.4), (10.4, 2.4),
                (11.1, 2.84), (12.1, 3.8), (13.55, 3.8), (14, 3.64)]
    face_end = len(profile)
    profile += [(14, 2.9), (12, .9), (12, 0)]

    # Lower only the four visible diagonal seams. Keep the seat level.
    def ring(d, z, groove):
        x, y = W / 2 - d, H / 2 - d
        points = []
        for i, j in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            corner = (i * x, j * y, SHOULDER + z - groove)
            a = (i * (x - .55), j * y, SHOULDER + z)
            b = (i * x, j * (y - .55), SHOULDER + z)
            points.extend((b, corner, a) if i == j else (a, corner, b))
        return points

    rings = [ring(d, z, .22 if 0 < n < face_end else 0)
             for n, (d, z) in enumerate(profile)]
    faces = []
    for a, b in zip(rings, rings[1:] + rings[:1]):
        for i in range(len(a)):
            strip = [a[i-1], a[i], b[i], b[i-1]]
            faces.append(cq.Face.makeFromWires(cq.Wire.makePolygon(strip, close=True)))
    shape = cq.Solid.makeSolid(cq.Shell.makeShell(faces)).clean()
    frame = cq.Workplane(obj=shape).cut(pins(CORNERS, M2, SHOULDER - 1, SHOULDER + 2.7))
    # Continue the inner bead down to the shoulder to guide the key on four sides.
    guide = slab(9, 2.2, SHOULDER, 11.8, PTT_X, PTT_Y + .5)
    slot = slab(CAP_W + 2 * PLAY, CAP_D + 2 * PLAY, 8, 14, PTT_X, PTT_Y)
    return frame.union(guide).cut(slot)


def button():
    # Flat-sided so the cap cannot rotate. The outer bevel follows the moulding.
    cap = slab(CAP_W, CAP_D, SHOULDER, 12.72, PTT_X, PTT_Y)
    cap = cap.faces(">Z").edges("<Y").chamfer(.64)
    flange = slab(12.8, CAP_D, FLANGE_Z, SHOULDER, PTT_X, PTT_Y)
    nose = slab(1.8, CAP_D, SWITCH_TOP + GAP, FLANGE_Z, PTT_X, PTT_Y)
    return cap.union(flange).union(nose)


def mat():
    # Both bevels print facing up. The outer bevel nests inside the moulding.
    plate = slab(W - 24.7, H - 24.7, MAT_BACK, MAT_FACE)
    plate = plate.faces(">Z").edges().chamfer(1.2)
    bevel = (cq.Workplane("XY", origin=(0, ART_Y, MAT_FACE - 1))
             .rect(WINDOW, WINDOW).workplane(offset=2)
             .rect(WINDOW + 4, WINDOW + 4).loft(ruled=True))
    # Both wings pass through this notch when the loaded front is lowered.
    # Leave the cut below the visible edge of the moulding (Y = -42).
    keyway = slab(13.8, 3.8, 9, 12, PTT_X, PTT_Y)
    return plate.cut(slab(WINDOW, WINDOW, 9, 11, y=ART_Y)).cut(bevel).cut(keyway)


def tray():
    shell = (slab(W - 4, H - 4, 0, SHOULDER).edges("|Z").fillet(2)
             .cut(slab(W - 8, H - 8, FLOOR, SHOULDER + 1)))
    shell = (shell.union(pins(CORNERS, 6.6, FLOOR, SHOULDER))
             .cut(pins(CORNERS, 2.4, -1, SHOULDER + 1))
             .cut(pins(CORNERS, 4.8, -1, 1.5)))

    # The open-topped cable notch avoids bridging across the USB-C plug.
    port = slab(15, 6, 2.2, SHOULDER + 1, PCB_X, -53)
    hanger = slab(13, 23, FLOOR, 2.4, y=40).edges("|Z").fillet(4)
    keyhole = (pins([(0, 35)], 8.4, -1, 3)
               .union(slab(3.8, 10, -1, 3, y=40))
               .union(pins([(0, 45)], 3.8, -1, 3)))
    shell = shell.union(hanger).cut(keyhole).cut(port)

    # Both boards screw directly to the tray. Reserve 4.6 mm behind the
    # carrier for the side-entry connector, and 2.2 mm in front for glass.
    shell = (shell.union(pins(PANEL, 4.6, FLOOR, 6.0))
             .cut(pins(PANEL, M2, 3.0, 7))
             .union(pins(PCB, 4.6, FLOOR, 2.6))
             .cut(pins(PCB, M2, .5, 3)))
    # Mat supports avoid the electronics, battery bay and right cable channel.
    for x in (-28.5, 28.5):
        for y in (-42, 42):
            shell = shell.union(slab(3.6, 2.4, FLOOR, MAT_BACK, x, y))
    # The left wing bottoms out on this post, just outside the circular PCB.
    stop = slab(2, 3, FLOOR, FLANGE_Z - STROKE, PTT_X - 5.4, PTT_Y)
    return shell.union(pins([(-29, 0), (28.5, -7)], 3, FLOOR, MAT_BACK)).union(stop)


def main():
    assembly = cq.Assembly(name="Sputnik")
    for name, part, color in (("frame", moulding(), "#713E27"),
                              ("mat", mat(), "#FFF2D9"),
                              ("back", tray(), "#513224"),
                              ("button", button(), "#713E27")):
        assert part.val().isValid() and len(part.solids().vals()) == 1, name
        assembly.add(part, name=name, color=cq.Color(color))
        if name == "button":  # Lay the entire T profile flat. No supports.
            part = part.translate((-PTT_X, -PTT_Y, -SHOULDER)).rotate((0, 0, 0), (1, 0, 0), -90)
        bed = part.translate((0, 0, -part.val().BoundingBox().zmin))
        bed.val().exportStl(str(OUT / f"{name}.stl"), tolerance=.015,
                            angularTolerance=.1, relative=False)
    assembly.export(str(OUT / "sputnik.step"))


if __name__ == "__main__":
    main()
