"""Generate a CNC-machined Celestial Gyroscope sculpture in headless Blender
and export BOTH:
  - /tmp/blender_hero.obj      (high-poly reference, >= 1,200,000 triangles)
  - /tmp/blender_hero_cage.obj (ultra-sharp CNC control cage, ~35K-55K triangles,
                                sharp creases > 32 deg preserved via EDGE_SPLIT)

Every component is a closed, watertight, outward-oriented manifold exported as
its own OBJ object group (`o <name>`).

Usage:
    /run/current-system/sw/bin/blender --background --python scripts/gen_blender_hero.py
"""

import math
import os
import sys
import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT_HIGH_OBJ = "/tmp/blender_hero.obj"
OUT_HIGH_BLEND = "/tmp/blender_hero.blend"
OUT_CAGE_OBJ = "/tmp/blender_hero_cage.obj"
OUT_CAGE_BLEND = "/tmp/blender_hero_cage.blend"

TARGET_MIN_HIGH_TRIS = 1_200_000
TARGET_CAGE_MIN_TRIS = 35_000
TARGET_CAGE_MAX_TRIS = 55_000
CREASE_DEG = 32.0


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def ensure_outward_normals(bm: bmesh.types.BMesh):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def finish_object(name: str, bm: bmesh.types.BMesh, mat=None, matrix=None, add_edge_split: bool = False):
    ensure_outward_normals(bm)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    for poly in mesh.polygons:
        poly.use_smooth = True
    obj = bpy.data.objects.new(name, mesh)
    if matrix is not None:
        obj.matrix_world = matrix
    if mat is not None:
        obj.data.materials.append(mat)
    bpy.context.collection.objects.link(obj)
    if add_edge_split:
        es = obj.modifiers.new(name="EdgeSplit", type="EDGE_SPLIT")
        es.split_angle = math.radians(CREASE_DEG)
        es.use_edge_angle = True
        es.use_edge_sharp = True
    tri = obj.modifiers.new(name="Triangulate", type="TRIANGULATE")
    tri.quad_method = "BEAUTY"
    tri.ngon_method = "BEAUTY"
    bpy.context.view_layer.update()
    return obj


def subdivide_closed_polyline(pts, subdiv: int):
    """Subdivide each straight segment of a closed 2D polyline without rounding corners."""
    if subdiv <= 1:
        return list(pts)
    out = []
    n = len(pts)
    for i in range(n):
        a = pts[i]
        b = pts[(i + 1) % n]
        for s in range(subdiv):
            t = s / subdiv
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    return out


def subdivide_open_polyline(pts, subdiv: int):
    """Subdivide each straight segment of an open 2D polyline without rounding corners."""
    if subdiv <= 1:
        return list(pts)
    out = []
    for i in range(len(pts) - 1):
        a = pts[i]
        b = pts[i + 1]
        for s in range(subdiv):
            t = s / subdiv
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    out.append(pts[-1])
    return out


def build_cnc_fluted_core(
    name: str,
    radius: float = 0.27,
    u_seg: int = 144,
    v_seg: int = 36,
    add_edge_split: bool = False,
):
    """Closed machined ovoid core with 12 helix-aligned torsion flutes and a
    sharp CNC-beveled equatorial collar band (zero diagonal sawtooth zigzags)."""
    bm = bmesh.new()
    # Explicit collar latitudes so equatorial bevel edges align 100% with quad rings
    collar_cs = [0.195, 0.165, 0.135, 0.095, -0.095, -0.135, -0.165, -0.195]
    thetas_set = []
    for iv in range(1, v_seg):
        th = math.pi * iv / v_seg
        ct_v = math.cos(th)
        if all(abs(ct_v - cc) > 0.012 for cc in collar_cs):
            thetas_set.append(th)
    for cc in collar_cs:
        thetas_set.append(math.acos(cc))
    thetas = sorted(thetas_set)

    rings = []
    for theta in thetas:
        st = math.sin(theta)
        ct = math.cos(theta)
        act = abs(ct)
        z_base = ct * radius * 1.18
        r_base = st * radius
        # Stepped CNC equatorial collar (trapezoidal bevel ring, flat crown, crisp grooves)
        collar = 0.0
        if act <= 0.0951:
            collar = 0.024
        elif act < 0.135:
            collar = 0.024 * (0.135 - act) / 0.040
        elif act <= 0.1651:
            collar = -0.011
        elif act < 0.195:
            collar = -0.011 * (0.195 - act) / 0.030
        ring = []
        # Damp flutes smoothly inside the machined equatorial collar so it reads cleanly
        collar_fade = 0.0 if act <= 0.1651 else min(1.0, (act - 0.165) / 0.09)
        eq_mask = (st ** 1.15) * collar_fade
        for iu in range(u_seg):
            u_angle = 2.0 * math.pi * iu / u_seg
            # Twist mesh longitude WITH the helical flute so every meridian edge follows
            # exact crests & valleys -> silky CNC turbine fluting, zero sawtooth zigzags!
            phi = u_angle - 1.85 * ct
            flute = 0.032 * eq_mask * math.cos(12.0 * u_angle)
            r = max(0.010, r_base + flute + collar)
            ring.append(bm.verts.new((r * math.cos(phi), r * math.sin(phi), z_base)))
        rings.append(ring)

    n_pole = bm.verts.new((0.0, 0.0, radius * 1.22))
    s_pole = bm.verts.new((0.0, 0.0, -radius * 1.22))
    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        bm.faces.new((n_pole, rings[0][iu], rings[0][iu1]))
        bm.faces.new((s_pole, rings[-1][iu1], rings[-1][iu]))
    for iv in range(len(rings) - 1):
        r0 = rings[iv]
        r1 = rings[iv + 1]
        for iu in range(u_seg):
            iu1 = (iu + 1) % u_seg
            bm.faces.new((r0[iu], r1[iu], r1[iu1], r0[iu1]))

    return finish_object(name, bm, add_edge_split=add_edge_split)


def cnc_ring_profile(width: float, thickness: float, subdiv: int = 1):
    """Precision 20-point Swiss-watch / CNC-lathed stepped bevel gimbal cross-section.
    Every profile corner turns 45-76 deg (> 32 deg crease) so edges stay razor-sharp
    while circumferential curves stay perfectly smooth cubic Bezier arcs."""
    hw = width * 0.5
    ht = thickness * 0.5
    base = [
        # Flat top rim with 45 deg chamfers
        (-ht * 0.72,  hw),
        ( ht * 0.72,  hw),
        # Outer upper bevel & flat shoulder land
        ( ht * 0.94,  hw * 0.76),
        ( ht * 0.94,  hw * 0.52),
        # Upper machined channel step
        ( ht * 0.74,  hw * 0.44),
        ( ht * 0.74,  hw * 0.25),
        # Crisp raised central meridian crest band
        ( ht * 1.08,  hw * 0.17),
        ( ht * 1.08, -hw * 0.17),
        # Lower machined channel step
        ( ht * 0.74, -hw * 0.25),
        ( ht * 0.74, -hw * 0.44),
        # Outer lower shoulder land & bevel
        ( ht * 0.94, -hw * 0.52),
        ( ht * 0.94, -hw * 0.76),
        # Flat bottom rim with 45 deg chamfers
        ( ht * 0.72, -hw),
        (-ht * 0.72, -hw),
        # Inner lower bevel & land
        (-ht * 0.94, -hw * 0.76),
        (-ht * 0.94, -hw * 0.48),
        # Inner precision raceway recess
        (-ht * 0.76, -hw * 0.38),
        (-ht * 0.76,  hw * 0.38),
        # Inner upper land & bevel
        (-ht * 0.94,  hw * 0.48),
        (-ht * 0.94,  hw * 0.76),
    ]
    return subdivide_closed_polyline(base, subdiv)


def build_cnc_ring(
    name: str,
    major_r: float,
    width: float,
    thickness: float,
    u_seg: int,
    profile_subdiv: int = 1,
    matrix=None,
    add_edge_split: bool = False,
):
    """Exact CNC-lathed gimbal ring: ZERO lumpy circumferential noise."""
    bm = bmesh.new()
    prof = cnc_ring_profile(width, thickness, subdiv=profile_subdiv)
    v_seg = len(prof)
    rings = []
    for iu in range(u_seg):
        u = 2.0 * math.pi * iu / u_seg
        cu = math.cos(u)
        su = math.sin(u)
        ring = []
        for dr, dz in prof:
            r = major_r + dr
            ring.append(bm.verts.new((r * cu, r * su, dz)))
        rings.append(ring)

    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        r0 = rings[iu]
        r1 = rings[iu1]
        for iv in range(v_seg):
            iv1 = (iv + 1) % v_seg
            bm.faces.new((r0[iv], r1[iv], r1[iv1], r0[iv1]))

    return finish_object(name, bm, matrix=matrix, add_edge_split=add_edge_split)


def cnc_arch_profile(subdiv: int = 1):
    """12-point chamfered milled-beam Gothic arch cross-section with crisp ribs."""
    base = [
        ( 1.05,  0.18),
        ( 0.76,  0.40),
        ( 0.34,  0.94),
        (-0.34,  0.94),
        (-0.76,  0.40),
        (-1.05,  0.18),
        (-1.05, -0.18),
        (-0.76, -0.40),
        (-0.34, -0.94),
        ( 0.34, -0.94),
        ( 0.76, -0.40),
        ( 1.05, -0.18),
    ]
    return subdivide_closed_polyline(base, subdiv)


def build_cnc_flying_arch(
    name: str,
    start_angle: float,
    eq_r: float = 0.86,
    pole_z: float = 0.86,
    pole_r: float = 0.075,
    u_seg: int = 48,
    profile_subdiv: int = 1,
    add_edge_split: bool = False,
):
    """Tapered Gothic flying buttress arch with crisp chamfered beam cross-section."""
    bm = bmesh.new()
    ca = math.cos(start_angle)
    sa = math.sin(start_angle)
    radial = Vector((ca, sa, 0.0))
    tangent = Vector((-sa, ca, 0.0))
    up = Vector((0.0, 0.0, 1.0))

    centers = []
    for iu in range(u_seg + 1):
        t = iu / u_seg
        ang = -math.pi * 0.5 + math.pi * t
        ct = math.cos(ang)
        st = math.sin(ang)
        r_curve = pole_r + (eq_r - pole_r) * (ct ** 0.72) + 0.08 * (math.sin(math.pi * t) ** 2)
        z_curve = pole_z * math.copysign(abs(st) ** 0.92, st)
        centers.append(radial * r_curve + up * z_curve)

    prof = cnc_arch_profile(subdiv=profile_subdiv)
    v_seg = len(prof)
    rings = []
    for iu in range(u_seg + 1):
        t = iu / u_seg
        if iu == 0:
            dir_v = (centers[1] - centers[0]).normalized()
        elif iu == u_seg:
            dir_v = (centers[u_seg] - centers[u_seg - 1]).normalized()
        else:
            dir_v = (centers[iu + 1] - centers[iu - 1]).normalized()
        n_v = dir_v.cross(tangent).normalized()
        bulge = 0.55 + 0.45 * math.sin(math.pi * t)
        rx = 0.052 * bulge
        ry = 0.034 * bulge
        ring = []
        for px, py in prof:
            pt = centers[iu] + n_v * (rx * px) + tangent * (ry * py)
            ring.append(bm.verts.new(pt))
        rings.append(ring)

    for iu in range(u_seg):
        r0 = rings[iu]
        r1 = rings[iu + 1]
        for iv in range(v_seg):
            iv1 = (iv + 1) % v_seg
            bm.faces.new((r0[iv], r1[iv], r1[iv1], r0[iv1]))

    c_bot = bm.verts.new(centers[0] - (centers[1] - centers[0]).normalized() * 0.012)
    c_top = bm.verts.new(centers[-1] + (centers[-1] - centers[-2]).normalized() * 0.012)
    for iv in range(v_seg):
        iv1 = (iv + 1) % v_seg
        bm.faces.new((c_bot, rings[0][iv1], rings[0][iv]))
        bm.faces.new((c_top, rings[-1][iv], rings[-1][iv1]))

    return finish_object(name, bm, add_edge_split=add_edge_split)


def build_cnc_polar_finial(
    name: str,
    sign_z: float = 1.0,
    u_seg: int = 48,
    lathe_subdiv: int = 1,
    add_edge_split: bool = False,
):
    """Turned-lathe multi-tiered CNC lotus crown and beveled spire at +/-Z pole."""
    bm = bmesh.new()
    # Explicit stepped (t, r, petal_amp) architectural finial profile
    base_stations = [
        (0.00, 0.105, 0.000),
        (0.04, 0.128, 0.004),
        (0.08, 0.142, 0.008),
        (0.14, 0.156, 0.012),
        (0.20, 0.138, 0.010),
        (0.25, 0.100, 0.004),
        (0.28, 0.056, 0.000),
        (0.32, 0.056, 0.000),
        (0.34, 0.084, 0.000),
        (0.38, 0.084, 0.000),
        (0.40, 0.050, 0.000),
        (0.45, 0.050, 0.000),
        (0.49, 0.082, 0.008),
        (0.55, 0.098, 0.011),
        (0.61, 0.088, 0.009),
        (0.66, 0.056, 0.003),
        (0.69, 0.042, 0.000),
        (0.71, 0.064, 0.000),
        (0.74, 0.064, 0.000),
        (0.76, 0.036, 0.000),
        (0.83, 0.029, 0.000),
        (0.90, 0.021, 0.000),
        (0.96, 0.012, 0.000),
        (0.99, 0.005, 0.000),
    ]
    stations = []
    if lathe_subdiv <= 1:
        stations = base_stations
    else:
        for i in range(len(base_stations) - 1):
            a = base_stations[i]
            b = base_stations[i + 1]
            for s in range(lathe_subdiv):
                f = s / lathe_subdiv
                stations.append((
                    a[0] + (b[0] - a[0]) * f,
                    a[1] + (b[1] - a[1]) * f,
                    a[2] + (b[2] - a[2]) * f,
                ))
        stations.append(base_stations[-1])

    z_start = 0.78 * sign_z
    z_end = 1.05 * sign_z
    rings = []
    for t, r_base, petal_amp in stations:
        z = z_start + (z_end - z_start) * t
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            r = max(0.003, r_base + petal_amp * math.cos(8.0 * phi))
            ring.append(bm.verts.new((r * math.cos(phi), r * math.sin(phi), z)))
        rings.append(ring)

    cap0 = bm.verts.new((0.0, 0.0, z_start - 0.008 * sign_z))
    cap1 = bm.verts.new((0.0, 0.0, z_end + 0.006 * sign_z))
    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        if sign_z > 0:
            bm.faces.new((cap0, rings[0][iu1], rings[0][iu]))
            bm.faces.new((cap1, rings[-1][iu], rings[-1][iu1]))
        else:
            bm.faces.new((cap0, rings[0][iu], rings[0][iu1]))
            bm.faces.new((cap1, rings[-1][iu1], rings[-1][iu]))
    for ih in range(len(rings) - 1):
        r0 = rings[ih]
        r1 = rings[ih + 1]
        for iu in range(u_seg):
            iu1 = (iu + 1) % u_seg
            if sign_z > 0:
                bm.faces.new((r0[iu], r0[iu1], r1[iu1], r1[iu]))
            else:
                bm.faces.new((r0[iu], r1[iu], r1[iu1], r0[iu1]))

    return finish_object(name, bm, add_edge_split=add_edge_split)


def build_cnc_pivot_axle(
    name: str,
    p0: Vector,
    p1: Vector,
    base_r: float = 0.032,
    u_seg: int = 32,
    lathe_subdiv: int = 1,
    add_edge_split: bool = False,
):
    """Turned CNC pivot bearing shaft with stepped thrust collars (sharp 45/90 deg steps)."""
    bm = bmesh.new()
    axis = p1 - p0
    length = axis.length
    z_dir = axis.normalized()
    ref = Vector((0.0, 0.0, 1.0)) if abs(z_dir.z) < 0.9 else Vector((1.0, 0.0, 0.0))
    x_dir = ref.cross(z_dir).normalized()
    y_dir = z_dir.cross(x_dir).normalized()

    base_prof = [
        (0.00, base_r * 1.48),
        (0.11, base_r * 1.48),
        (0.15, base_r * 1.24),
        (0.18, base_r * 1.00),
        (0.41, base_r * 1.00),
        (0.44, base_r * 1.38),
        (0.56, base_r * 1.38),
        (0.59, base_r * 1.00),
        (0.82, base_r * 1.00),
        (0.85, base_r * 1.24),
        (0.89, base_r * 1.48),
        (1.00, base_r * 1.48),
    ]
    prof = subdivide_open_polyline(base_prof, lathe_subdiv)

    rings = []
    for t, r in prof:
        c = p0 + z_dir * (length * t)
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            ring.append(bm.verts.new(c + x_dir * (r * math.cos(phi)) + y_dir * (r * math.sin(phi))))
        rings.append(ring)

    cap0 = bm.verts.new(p0 - z_dir * 0.006)
    cap1 = bm.verts.new(p1 + z_dir * 0.006)
    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        bm.faces.new((cap0, rings[0][iu1], rings[0][iu]))
        bm.faces.new((cap1, rings[-1][iu], rings[-1][iu1]))
    for ih in range(len(rings) - 1):
        r0 = rings[ih]
        r1 = rings[ih + 1]
        for iu in range(u_seg):
            iu1 = (iu + 1) % u_seg
            bm.faces.new((r0[iu], r0[iu1], r1[iu1], r1[iu]))

    return finish_object(name, bm, add_edge_split=add_edge_split)


def build_cnc_helical_wire(
    name: str,
    phase: float,
    u_seg: int = 56,
    v_seg: int = 12,
    add_edge_split: bool = False,
):
    """Fine precision-drawn smooth helical gold wire coiling cleanly around the core."""
    bm = bmesh.new()
    centers = []
    for iu in range(u_seg + 1):
        t = iu / u_seg
        ang = phase + 2.4 * math.pi * t
        env = math.sin(math.pi * t)
        r = 0.31 + 0.078 * env
        z = -0.35 + 0.70 * t
        centers.append(Vector((r * math.cos(ang), r * math.sin(ang), z)))

    rings = []
    for iu in range(u_seg + 1):
        t = iu / u_seg
        if iu == 0:
            dir_v = (centers[1] - centers[0]).normalized()
        elif iu == u_seg:
            dir_v = (centers[u_seg] - centers[u_seg - 1]).normalized()
        else:
            dir_v = (centers[iu + 1] - centers[iu - 1]).normalized()
        ref = Vector((0.0, 0.0, 1.0)) if abs(dir_v.z) < 0.9 else Vector((1.0, 0.0, 0.0))
        x_dir = ref.cross(dir_v).normalized()
        y_dir = dir_v.cross(x_dir).normalized()
        # Crisp fine precision wire with tapered ends
        rad = 0.0085 + 0.0075 * (math.sin(math.pi * t) ** 0.5)
        ring = []
        for iv in range(v_seg):
            v = 2.0 * math.pi * iv / v_seg
            pt = centers[iu] + x_dir * (rad * math.cos(v)) + y_dir * (rad * math.sin(v))
            ring.append(bm.verts.new(pt))
        rings.append(ring)

    c0 = bm.verts.new(centers[0] - (centers[1] - centers[0]).normalized() * 0.006)
    c1 = bm.verts.new(centers[-1] + (centers[-1] - centers[-2]).normalized() * 0.006)
    for iv in range(v_seg):
        iv1 = (iv + 1) % v_seg
        bm.faces.new((c0, rings[0][iv1], rings[0][iv]))
        bm.faces.new((c1, rings[-1][iv], rings[-1][iv1]))
    for iu in range(u_seg):
        r0 = rings[iu]
        r1 = rings[iu + 1]
        for iv in range(v_seg):
            iv1 = (iv + 1) % v_seg
            bm.faces.new((r0[iv], r1[iv], r1[iv1], r0[iv1]))

    return finish_object(name, bm, add_edge_split=add_edge_split)


def build_cnc_cabochon(
    name: str,
    center: Vector,
    u_seg: int = 24,
    lathe_subdiv: int = 1,
    add_edge_split: bool = False,
):
    """Crisp beveled jewel boss seated in a stepped bezel collar on the outer ring."""
    bm = bmesh.new()
    base_prof = [
        (0.044, -0.036),
        (0.056, -0.026),
        (0.056, -0.010),
        (0.046, -0.004),
        (0.054,  0.004),
        (0.050,  0.018),
        (0.036,  0.032),
        (0.018,  0.042),
    ]
    prof = subdivide_open_polyline(base_prof, lathe_subdiv)
    rings = []
    for r, z in prof:
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            ring.append(bm.verts.new((r * math.cos(phi), r * math.sin(phi), z)))
        rings.append(ring)

    sp = bm.verts.new((0.0, 0.0, -0.042))
    np = bm.verts.new((0.0, 0.0, 0.045))
    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        bm.faces.new((sp, rings[0][iu1], rings[0][iu]))
        bm.faces.new((np, rings[-1][iu], rings[-1][iu1]))
    for iv in range(len(rings) - 1):
        r0 = rings[iv]
        r1 = rings[iv + 1]
        for iu in range(u_seg):
            iu1 = (iu + 1) % u_seg
            bm.faces.new((r0[iu], r0[iu1], r1[iu1], r1[iu]))

    return finish_object(name, bm, matrix=Matrix.Translation(center), add_edge_split=add_edge_split)


def build_gyro_scene(high_poly: bool):
    clear_scene()
    es = not high_poly

    outer_r = 0.86
    mid_r = 0.66
    inner_r = 0.48

    mat_outer = Matrix.Rotation(0.0, 4, "X")
    mat_mid = Euler((math.radians(54.0), math.radians(16.0), math.radians(12.0)), "XYZ").to_matrix().to_4x4()
    mat_inner = Euler((math.radians(-38.0), math.radians(28.0), math.radians(66.0)), "XYZ").to_matrix().to_4x4()

    if high_poly:
        build_cnc_fluted_core("core_fluted", radius=0.27, u_seg=480, v_seg=280, add_edge_split=False)
        build_cnc_ring("ring_outer", outer_r, 0.14, 0.105, u_seg=640, profile_subdiv=11, matrix=mat_outer)
        build_cnc_ring("ring_mid", mid_r, 0.115, 0.088, u_seg=560, profile_subdiv=10, matrix=mat_mid)
        build_cnc_ring("ring_inner", inner_r, 0.095, 0.072, u_seg=480, profile_subdiv=9, matrix=mat_inner)
        for k in range(4):
            ang = k * math.pi * 0.5 + math.pi * 0.25
            build_cnc_flying_arch(f"arch_{k}", ang, eq_r=outer_r, pole_z=0.86, u_seg=160, profile_subdiv=5)
        build_cnc_polar_finial("finial_north", sign_z=1.0, u_seg=144, lathe_subdiv=6)
        build_cnc_polar_finial("finial_south", sign_z=-1.0, u_seg=144, lathe_subdiv=6)
        axle_u, axle_sub = 72, 6
        wire_u, wire_v = 160, 48
        cab_u, cab_sub = 72, 6
    else:
        build_cnc_fluted_core("core_fluted", radius=0.27, u_seg=144, v_seg=34, add_edge_split=es)
        build_cnc_ring("ring_outer", outer_r, 0.14, 0.105, u_seg=160, profile_subdiv=1, matrix=mat_outer, add_edge_split=es)
        build_cnc_ring("ring_mid", mid_r, 0.115, 0.088, u_seg=144, profile_subdiv=1, matrix=mat_mid, add_edge_split=es)
        build_cnc_ring("ring_inner", inner_r, 0.095, 0.072, u_seg=128, profile_subdiv=1, matrix=mat_inner, add_edge_split=es)
        for k in range(4):
            ang = k * math.pi * 0.5 + math.pi * 0.25
            build_cnc_flying_arch(f"arch_{k}", ang, eq_r=outer_r, pole_z=0.86, u_seg=48, profile_subdiv=1, add_edge_split=es)
        build_cnc_polar_finial("finial_north", sign_z=1.0, u_seg=48, lathe_subdiv=1, add_edge_split=es)
        build_cnc_polar_finial("finial_south", sign_z=-1.0, u_seg=48, lathe_subdiv=1, add_edge_split=es)
        axle_u, axle_sub = 32, 1
        wire_u, wire_v = 56, 12
        cab_u, cab_sub = 24, 1

    # Cardan pivot axles along exact plane-intersection axes
    n_outer = Vector((0.0, 0.0, 1.0))
    n_mid = (mat_mid @ Vector((0.0, 0.0, 1.0))).normalized()
    n_inner = (mat_inner @ Vector((0.0, 0.0, 1.0))).normalized()

    axis_om = n_outer.cross(n_mid).normalized()
    for s_idx, s in enumerate((1.0, -1.0)):
        build_cnc_pivot_axle(
            f"axle_om_{s_idx}",
            axis_om * (mid_r - 0.015) * s,
            axis_om * (outer_r + 0.015) * s,
            base_r=0.036,
            u_seg=axle_u,
            lathe_subdiv=axle_sub,
            add_edge_split=es,
        )
    axis_mi = n_mid.cross(n_inner).normalized()
    for s_idx, s in enumerate((1.0, -1.0)):
        build_cnc_pivot_axle(
            f"axle_mi_{s_idx}",
            axis_mi * (inner_r - 0.015) * s,
            axis_mi * (mid_r + 0.015) * s,
            base_r=0.030,
            u_seg=axle_u,
            lathe_subdiv=axle_sub,
            add_edge_split=es,
        )
    for s_idx, s in enumerate((1.0, -1.0)):
        build_cnc_pivot_axle(
            f"axle_ic_{s_idx}",
            Vector((0.0, 0.0, 0.24 * s)),
            Vector((0.0, 0.0, 0.80 * s)),
            base_r=0.024,
            u_seg=axle_u,
            lathe_subdiv=axle_sub,
            add_edge_split=es,
        )

    # Four fine helical precision wires around the fluted core
    for k in range(4):
        build_cnc_helical_wire(
            f"tendril_{k}",
            phase=k * math.pi * 0.5,
            u_seg=wire_u,
            v_seg=wire_v,
            add_edge_split=es,
        )

    # Eight beveled jewel cabochons seated on the outer ring
    for k in range(8):
        ang = k * math.pi * 0.25
        pos = Vector(((outer_r + 0.042) * math.cos(ang), (outer_r + 0.042) * math.sin(ang), 0.0))
        build_cnc_cabochon(f"cabochon_{k}", pos, u_seg=cab_u, lathe_subdiv=cab_sub, add_edge_split=es)

    bpy.context.view_layer.update()


def count_evaluated_mesh():
    depsgraph = bpy.context.evaluated_depsgraph_get()
    total_verts = 0
    total_tris = 0
    for obj in bpy.context.scene.objects:
        if obj.type != "MESH":
            continue
        eval_obj = obj.evaluated_get(depsgraph)
        mesh = eval_obj.to_mesh()
        mesh.calc_loop_triangles()
        total_verts += len(mesh.vertices)
        total_tris += len(mesh.loop_triangles)
        eval_obj.to_mesh_clear()
    return total_verts, total_tris


def export_obj(filepath: str, export_normals: bool = False):
    bpy.ops.wm.obj_export(
        filepath=filepath,
        export_triangulated_mesh=True,
        export_object_groups=True,
        export_normals=export_normals,
        export_uv=False,
        export_materials=False,
        export_colors=False,
        apply_modifiers=True,
        apply_transform=True,
        forward_axis="NEGATIVE_Z",
        up_axis="Y",
    )
    return os.path.getsize(filepath) / (1024.0 * 1024.0)


def main():
    cage_only = "--cage-only" in sys.argv

    # 1. Build & export CNC-machined ultra-sharp control cage (~35K-55K tris)
    build_gyro_scene(high_poly=False)
    cage_verts, cage_tris = count_evaluated_mesh()
    print(f"[gen_blender_hero] Cage scene: vertices={cage_verts:,} triangles={cage_tris:,}")
    if cage_tris < TARGET_CAGE_MIN_TRIS or cage_tris > TARGET_CAGE_MAX_TRIS:
        raise RuntimeError(
            f"Cage triangles {cage_tris:,} outside [{TARGET_CAGE_MIN_TRIS:,}, {TARGET_CAGE_MAX_TRIS:,}]"
        )
    bpy.ops.wm.save_as_mainfile(filepath=OUT_CAGE_BLEND)
    cage_mb = export_obj(OUT_CAGE_OBJ, export_normals=False)
    print(f"[gen_blender_hero] Exported {OUT_CAGE_OBJ} ({cage_mb:.2f} MB, crease={CREASE_DEG} deg)")

    # 2. Build & export high-poly reference OBJ (>= 1,200,000 tris)
    if not cage_only:
        build_gyro_scene(high_poly=True)
        high_verts, high_tris = count_evaluated_mesh()
        print(f"[gen_blender_hero] High-poly scene: vertices={high_verts:,} triangles={high_tris:,}")
        if high_tris < TARGET_MIN_HIGH_TRIS:
            raise RuntimeError(
                f"Expected >= {TARGET_MIN_HIGH_TRIS:,} high-poly triangles, got {high_tris:,}"
            )
        bpy.ops.wm.save_as_mainfile(filepath=OUT_HIGH_BLEND)
        high_mb = export_obj(OUT_HIGH_OBJ, export_normals=False)
        print(f"[gen_blender_hero] Exported {OUT_HIGH_OBJ} ({high_mb:.2f} MB)")


if __name__ == "__main__":
    main()
