"""Sputnik wall frame in millimetres. +Y is up, +Z faces the viewer."""
from itertools import product
from math import cos, pi, sin
from pathlib import Path

import cadquery as cq

OUT = Path(__file__).resolve().parent
W, H = 84, 92
FACE = 20.0                 # shoulder on which the moulding sits
ART_Y = 3.0                 # optical lift above centre
WINDOW = 28.0
GLASS_OFFSET = 2.76         # from the centre of a 48 x 33 carrier, flex left
PCB_Y = -18
M2, M25 = 1.65, 2.05       # pilot diameters, tune to the filament and screws
CORNERS = [(x * 35.5, y * 39.5) for x, y in product((-1, 1), repeat=2)]
PANEL = [(x - GLASS_OFFSET, y + ART_Y)
         for x, y in product((-21.5, 21.5), (-14, 14))]


def slab(w, h, z0, z1, x=0, y=0):
    return cq.Workplane("XY", origin=(x, y, z0)).rect(w, h).extrude(z1 - z0)


def pins(points, diameter, z0, z1):
    return (cq.Workplane("XY", origin=(0, 0, z0)).pushPoints(points)
            .circle(diameter / 2).extrude(z1 - z0))


def moulding():
    # Cross section as (inset, height). Three convex reeds between the
    # outside bead and scooped inner edge give real relief in a single print.
    profile = [(0, 0), (0, 5.7), (.9, 6.6), (1.8, 6.6), (2.4, 6), (2.4, 5.35)]
    for x in (3.6, 5.8, 8.0):
        for n in range(9):
            a = pi * n / 8
            profile.append((x - 1.00 * cos(a), 5.35 + .84 * sin(a)))
    profile += [(9.3, 5.35), (9.3, 4.65), (9.8, 4.1), (10.4, 3.62),
                (11.1, 3.31), (11.8, 3.22), (12.3, 3.22), (12.3, 3.65),
                (12.65, 4), (13.45, 4), (14, 3.45), (14, 0)]

    # Closed strips of planar faces. Lower the four diagonal seams slightly
    # to scribe a mitre without dividing the part or its flat first layer.
    def ring(d, z):
        x, y = W / 2 - d, H / 2 - d
        points = []
        for i, j in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            corner = (i * x, j * y, FACE + z - (.4 if z else 0))
            a = (i * (x - .58), j * y, FACE + z)
            b = (i * x, j * (y - .58), FACE + z)
            points.extend((b, corner, a) if i == j else (a, corner, b))
        return points

    rings = [ring(*p) for p in profile]
    faces = []
    for a, b in zip(rings, rings[1:] + rings[:1]):
        for i in range(len(a)):
            strip = [a[i-1], a[i], b[i], b[i-1]]
            faces.append(cq.Face.makeFromWires(cq.Wire.makePolygon(strip, close=True)))
    shape = cq.Solid.makeSolid(cq.Shell.makeShell(faces)).clean()
    return (cq.Workplane(obj=shape)
            .cut(pins(CORNERS, M25, FACE - 1, FACE + 4.1)))


def mat():
    # Print face down. The four lands bear on bare PCB, never the glass.
    plate = slab(66, 74, 17.6, 20).edges("|Z").chamfer(3)
    bevel = (cq.Workplane("XY", origin=(0, ART_Y, 18.3))
             .rect(WINDOW, WINDOW).workplane(offset=2.7)
             .rect(WINDOW + 5.4, WINDOW + 5.4).loft(ruled=True))
    up = (cq.Workplane("XY", origin=(0, 0, 17))
          .polyline([(-3, 28), (3, 28), (0, 32)]).close().extrude(1.2))
    return (plate.cut(up).cut(slab(WINDOW, WINDOW, 16, 19, y=ART_Y)).cut(bevel)
            .union(pins(PANEL, 4.6, 15.4, 17.6))
            .cut(pins(PANEL, M2, 15, 19.4)))


def tray():
    # Guide the mat at the corners. Leave the middle of each
    # long side open inside for the cable bend and the optional cell.
    shell = (slab(80, 88, 0, FACE).edges("|Z").fillet(2)
             .cut(slab(75.2, 83.2, 2.2, FACE + 1)))
    for x, y in CORNERS:
        shell = shell.union(slab(8.6, 8.6, 2.2, FACE, x, y).edges("|Z").fillet(2))
    for side in (-1, 1):
        # Self-supporting 45 degree ledge under the top and bottom edges.
        ledge = (cq.Workplane("YZ", origin=(-34, 0, 0))
                 .polyline([(side * 41.7, 10.4), (side * 34.5, 17.6),
                            (side * 34.5, FACE), (side * 41.7, FACE)])
                 .close().extrude(68))
        if side < 0:  # Leave a vertical insertion path for Sputnik.
            ledge = ledge.cut(slab(36, 12, 10, 21, y=-39))
        shell = shell.union(ledge)
    pocket = slab(66.6, 74.6, 17.6, FACE + 1).edges("|Z").chamfer(3)
    shell = (shell.cut(pocket)
             .cut(pins(CORNERS, 2.9, -1, FACE + 1))
             .cut(pins(CORNERS, 5.9, -1, 3)))

    mounts = [(-19.6, PCB_Y), (19.6, PCB_Y)]
    # USB opening is centred on the receptacle, 7.37 mm off the wall.
    port = slab(15, 10, 3.2, 11.6, y=-42).edges("|Y").fillet(1.4)
    keyhole = (pins([(0, 24)], 8.4, -1, 4)
               .union(slab(3.8, 10, -1, 4, y=29))
               .union(pins([(0, 34)], 3.8, -1, 4)))
    return (shell.cut(keyhole).cut(port)
            .union(pins(mounts, 4.6, 2.2, 4.4))
            .cut(pins(mounts, M2, 1.2, 5)))


def main():
    assembly = cq.Assembly(name="Sputnik")
    for name, part, color in (("frame", moulding(), "#713E27"),
                              ("mat", mat(), "#FFF2D9"),
                              ("back", tray(), "#513224")):
        assert part.val().isValid() and len(part.solids().vals()) == 1, name
        assembly.add(part, name=name, color=cq.Color(color))
        if name == "mat":
            part = part.rotate((0, 0, 0), (1, 0, 0), 180)
        bed = part.translate((0, 0, -part.val().BoundingBox().zmin))
        bed.val().exportStl(str(OUT / f"{name}.stl"), tolerance=.015,
                            angularTolerance=.1, relative=False)
    assembly.export(str(OUT / "sputnik.step"))


if __name__ == "__main__":
    main()
