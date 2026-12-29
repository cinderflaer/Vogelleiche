"""Generate a high-poly (>= 1,000,000 triangle) ornate Celestial Gyroscope /
Bio-Mechanical Relic sculpture in headless Blender and export it to
/tmp/blender_hero.obj (plus /tmp/blender_hero.blend).

Every component is a closed, watertight, outward-oriented manifold exported
as its own OBJ object group (`o <name>`) so mesh2svg3d computes the exact union
signed distance `min_k sdf_k(p)` with zero interior sign flips.

Usage:
    /run/current-system/sw/bin/blender --background --python scripts/gen_blender_hero.py
"""

import math
import os
import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

OUT_OBJ = "/tmp/blender_hero.obj"
OUT_BLEND = "/tmp/blender_hero.blend"
TARGET_MIN_TRIANGLES = 1_000_000


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def ensure_outward_normals(bm: bmesh.types.BMesh):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)


def finish_object(name: str, bm: bmesh.types.BMesh, mat=None, matrix=None):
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
    return obj


def add_subsurf_and_triangulate(obj, levels: int = 0):
    if levels > 0:
        mod = obj.modifiers.new(name="Subsurf", type="SUBSURF")
        mod.levels = levels
        mod.render_levels = levels
        mod.subdivision_type = "CATMULL_CLARK"
    tri = obj.modifiers.new(name="Triangulate", type="TRIANGULATE")
    tri.quad_method = "BEAUTY"
    tri.ngon_method = "BEAUTY"
    bpy.context.view_layer.update()


def build_fluted_core(name: str, radius: float = 0.27):
    """High-resolution closed organic core with 12 helical flutes, waist collar,
    and polar lotus bosses."""
    bm = bmesh.new()
    u_seg = 480
    v_seg = 300
    # North and south poles
    rings = []
    for iv in range(1, v_seg):
        theta = math.pi * iv / v_seg  # 0 (north +Z) -> pi (south -Z)
        st = math.sin(theta)
        ct = math.cos(theta)
        # Subtle elongated relic egg silhouette
        z_base = ct * radius * 1.18
        r_base = st * radius
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            # Deep 12-lobe helical torsion flutes peaking toward equator
            twist = phi + 1.85 * ct
            eq_mask = st ** 1.15
            flute = 0.036 * eq_mask * math.cos(12.0 * twist)
            # Crisp harmonic secondary ribs
            sec_rib = 0.011 * eq_mask * math.cos(24.0 * twist)
            # Equatorial carved collar band
            eq_band = 0.022 * math.exp(-((ct / 0.14) ** 2))
            eq_groove = -0.012 * math.exp(-(((abs(ct) - 0.19) / 0.035) ** 2))
            # Subtle meridian scalloped waist around tropics
            tropic = 0.014 * math.exp(-(((abs(ct) - 0.56) / 0.09) ** 2)) * (
                0.5 + 0.5 * math.cos(6.0 * phi)
            )
            r = max(0.01, r_base + flute + sec_rib + eq_band + eq_groove + tropic)
            # Slight polar dimple -> boss
            z = z_base + 0.026 * (ct ** 3) * (0.5 + 0.5 * math.cos(6.0 * phi)) * (st ** 0.5)
            ring.append(bm.verts.new((r * math.cos(phi), r * math.sin(phi), z)))
        rings.append(ring)

    n_pole = bm.verts.new((0.0, 0.0, radius * 1.24))
    s_pole = bm.verts.new((0.0, 0.0, -radius * 1.24))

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

    obj = finish_object(name, bm)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


def build_ornate_ring(
    name: str,
    major_r: float,
    width: float,
    thickness: float,
    u_seg: int,
    v_seg: int,
    flute_count: int = 24,
    ridge_amp: float = 0.012,
    matrix=None,
):
    """Closed toroidal gimbal ring with a precision-chamfered stepped profile
    and carved radial flutes/scallops around the circumference."""
    bm = bmesh.new()
    rings = []
    for iu in range(u_seg):
        u = 2.0 * math.pi * iu / u_seg
        cu = math.cos(u)
        su = math.sin(u)
        # Carved architectural ribs around the ring perimeter
        flute = math.cos(flute_count * u)
        scallop = 0.5 + 0.5 * math.cos(flute_count * 0.5 * u)
        ring = []
        for iv in range(v_seg):
            v = 2.0 * math.pi * iv / v_seg
            cv = math.cos(v)
            sv = math.sin(v)
            # Superellipse (squircle-chamfered rectangular bar with bevel corners)
            pow_e = 0.48
            sc = math.copysign(abs(cv) ** pow_e, cv)
            ss = math.copysign(abs(sv) ** pow_e, sv)
            # Stepped central meridian crest on outer and inner faces
            crest = ridge_amp * math.exp(-((sv / 0.24) ** 2))
            # Shallow beveled side channels along top & bottom edges
            channel = -ridge_amp * 0.55 * math.exp(-(((abs(sv) - 0.58) / 0.14) ** 2))
            # Radial carved notches on outer edge only
            outer_mask = max(0.0, cv) ** 1.6
            notch = ridge_amp * 0.85 * outer_mask * flute
            # Secondary beading wave along the inner edge
            inner_mask = max(0.0, -cv) ** 2.0
            bead = ridge_amp * 0.42 * inner_mask * (scallop - 0.5)
            # Profile local radial offset (dr) and axial offset (dz)
            dr = (thickness * 0.5) * sc + math.copysign(crest + channel, cv) + notch + bead
            dz = (width * 0.5) * ss + 0.004 * ridge_amp * 40.0 * math.sin(4.0 * v) * outer_mask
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

    obj = finish_object(name, bm, matrix=matrix)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


def build_flying_arch(
    name: str,
    start_angle: float,
    eq_r: float = 0.88,
    pole_z: float = 0.90,
    pole_r: float = 0.075,
    u_seg: int = 128,
    v_seg: int = 48,
):
    """Closed tapered Gothic flying buttress arch rising from the outer ring
    equator smoothly to both polar crowns (+Z and -Z)."""
    bm = bmesh.new()
    ca = math.cos(start_angle)
    sa = math.sin(start_angle)
    radial = Vector((ca, sa, 0.0))
    tangent = Vector((-sa, ca, 0.0))
    up = Vector((0.0, 0.0, 1.0))

    # Build arch from -pi/2 to +pi/2 as a smooth vaulted curve
    # with closed hemispherical caps at both ends
    rings = []
    centers = []
    for iu in range(u_seg + 1):
        t = iu / u_seg  # 0 (south pole) -> 1 (north pole)
        ang = -math.pi * 0.5 + math.pi * t
        ct = math.cos(ang)
        st = math.sin(ang)
        # Slightly pointed cathedral profile pushed gracefully outward
        r_curve = pole_r + (eq_r - pole_r) * (ct ** 0.72) + 0.08 * math.sin(math.pi * t) ** 2
        z_curve = pole_z * math.copysign(abs(st) ** 0.92, st)
        center = radial * r_curve + up * z_curve
        centers.append(center)

    for iu in range(u_seg + 1):
        t = iu / u_seg
        if iu == 0:
            dir_v = (centers[1] - centers[0]).normalized()
        elif iu == u_seg:
            dir_v = (centers[u_seg] - centers[u_seg - 1]).normalized()
        else:
            dir_v = (centers[iu + 1] - centers[iu - 1]).normalized()
        n_v = dir_v.cross(tangent).normalized()
        # Tapering profile: broad and bold at equator, slender toward finials
        bulge = 0.55 + 0.45 * math.sin(math.pi * t)
        rx = 0.056 * bulge
        ry = 0.038 * bulge
        ring = []
        for iv in range(v_seg):
            v = 2.0 * math.pi * iv / v_seg
            cv = math.cos(v)
            sv = math.sin(v)
            # Chamfered fluted arch cross-section
            flute = 1.0 + 0.14 * math.cos(6.0 * v)
            sc = math.copysign(abs(cv) ** 0.62, cv) * flute
            ss = math.copysign(abs(sv) ** 0.62, sv) * flute
            pt = centers[iu] + n_v * (rx * sc) + tangent * (ry * ss)
            ring.append(bm.verts.new(pt))
        rings.append(ring)

    for iu in range(u_seg):
        r0 = rings[iu]
        r1 = rings[iu + 1]
        for iv in range(v_seg):
            iv1 = (iv + 1) % v_seg
            bm.faces.new((r0[iv], r1[iv], r1[iv1], r0[iv1]))

    # Cap both ends
    c_bot = bm.verts.new(centers[0] - (centers[1] - centers[0]).normalized() * 0.015)
    c_top = bm.verts.new(centers[-1] + (centers[-1] - centers[-2]).normalized() * 0.015)
    for iv in range(v_seg):
        iv1 = (iv + 1) % v_seg
        bm.faces.new((c_bot, rings[0][iv1], rings[0][iv]))
        bm.faces.new((c_top, rings[-1][iv], rings[-1][iv1]))

    obj = finish_object(name, bm)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


def build_polar_finial(name: str, sign_z: float = 1.0, h_seg: int = 96, u_seg: int = 128):
    """Turned-lathe multi-tiered lotus crown and beveled spire at +/-Z pole."""
    bm = bmesh.new()
    z_start = 0.78 * sign_z
    z_end = 1.04 * sign_z
    rings = []
    for ih in range(1, h_seg):
        t = ih / h_seg
        z = z_start + (z_end - z_start) * t
        # Multi-tiered architectural finial silhouette
        base_crown = 0.135 * math.exp(-(((t - 0.16) / 0.16) ** 2))
        waist = 0.032
        orb = 0.072 * math.exp(-(((t - 0.56) / 0.14) ** 2))
        collar = 0.048 * math.exp(-(((t - 0.36) / 0.05) ** 2))
        spire = 0.058 * max(0.0, 1.0 - t) ** 0.75 * (1.0 - 0.4 * max(0.0, (t - 0.75) / 0.25))
        r_base = max(0.008, waist + base_crown + orb + collar + spire * 0.25)
        if t > 0.78:
            tip_u = (t - 0.78) / 0.22
            r_base *= math.sqrt(max(0.0, 1.0 - tip_u * tip_u))
        r_base = max(0.003, r_base)
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            # 8-petal lotus fluting peaking on crown and orb
            petal = 0.012 * math.sin(math.pi * t) * math.cos(8.0 * phi)
            r = max(0.003, r_base + petal)
            ring.append(bm.verts.new((r * math.cos(phi), r * math.sin(phi), z)))
        rings.append(ring)

    cap0 = bm.verts.new((0.0, 0.0, z_start - 0.01 * sign_z))
    cap1 = bm.verts.new((0.0, 0.0, z_end + 0.008 * sign_z))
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

    obj = finish_object(name, bm)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


def build_pivot_axle(
    name: str,
    p0: Vector,
    p1: Vector,
    base_r: float = 0.032,
    h_seg: int = 40,
    u_seg: int = 64,
):
    """Turned beveled pivot bearing connecting two concentric gimbal rings."""
    bm = bmesh.new()
    axis = p1 - p0
    length = axis.length
    z_dir = axis.normalized()
    ref = Vector((0.0, 0.0, 1.0)) if abs(z_dir.z) < 0.9 else Vector((1.0, 0.0, 0.0))
    x_dir = ref.cross(z_dir).normalized()
    y_dir = z_dir.cross(x_dir).normalized()

    rings = []
    for ih in range(h_seg + 1):
        t = ih / h_seg
        c = p0 + z_dir * (length * t)
        # Flared thrust collars at ends and center ring
        end_flare = 0.018 * (math.exp(-((t / 0.14) ** 2)) + math.exp(-(((1.0 - t) / 0.14) ** 2)))
        mid_bead = 0.014 * math.exp(-(((t - 0.5) / 0.12) ** 2))
        r_base = base_r + end_flare + mid_bead
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            flute = 0.004 * math.cos(8.0 * phi)
            r = r_base + flute
            pt = c + x_dir * (r * math.cos(phi)) + y_dir * (r * math.sin(phi))
            ring.append(bm.verts.new(pt))
        rings.append(ring)

    cap0 = bm.verts.new(p0 - z_dir * 0.01)
    cap1 = bm.verts.new(p1 + z_dir * 0.01)
    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        bm.faces.new((cap0, rings[0][iu1], rings[0][iu]))
        bm.faces.new((cap1, rings[-1][iu], rings[-1][iu1]))
    for ih in range(h_seg):
        r0 = rings[ih]
        r1 = rings[ih + 1]
        for iu in range(u_seg):
            iu1 = (iu + 1) % u_seg
            bm.faces.new((r0[iu], r0[iu1], r1[iu1], r1[iu]))

    obj = finish_object(name, bm)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


def build_helical_tendril(
    name: str,
    phase: float,
    u_seg: int = 128,
    v_seg: int = 40,
):
    """Graceful sweeping helical organic tendril orbiting the inner core."""
    bm = bmesh.new()
    centers = []
    for iu in range(u_seg + 1):
        t = iu / u_seg
        ang = phase + 2.4 * math.pi * t
        env = math.sin(math.pi * t)
        r = 0.31 + 0.075 * env
        z = -0.34 + 0.68 * t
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
        rad = 0.008 + 0.021 * (math.sin(math.pi * t) ** 0.75)
        ring = []
        for iv in range(v_seg):
            v = 2.0 * math.pi * iv / v_seg
            r = rad * (1.0 + 0.14 * math.cos(5.0 * v + 12.0 * t))
            pt = centers[iu] + x_dir * (r * math.cos(v)) + y_dir * (r * math.sin(v))
            ring.append(bm.verts.new(pt))
        rings.append(ring)

    c0 = bm.verts.new(centers[0] - (centers[1] - centers[0]).normalized() * 0.008)
    c1 = bm.verts.new(centers[-1] + (centers[-1] - centers[-2]).normalized() * 0.008)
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

    obj = finish_object(name, bm)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


def build_cabochon(name: str, center: Vector, u_seg: int = 64, v_seg: int = 40):
    """Fluted oblate jewel boss seated into outer ring bezel."""
    bm = bmesh.new()
    rings = []
    for iv in range(1, v_seg):
        theta = math.pi * iv / v_seg
        st = math.sin(theta)
        ct = math.cos(theta)
        ring = []
        for iu in range(u_seg):
            phi = 2.0 * math.pi * iu / u_seg
            flute = 1.0 + 0.09 * (st ** 1.4) * math.cos(10.0 * phi)
            r = 0.056 * st * flute
            z = 0.044 * ct
            ring.append(bm.verts.new((r * math.cos(phi), r * math.sin(phi), z)))
        rings.append(ring)
    np = bm.verts.new((0.0, 0.0, 0.046))
    sp = bm.verts.new((0.0, 0.0, -0.046))
    for iu in range(u_seg):
        iu1 = (iu + 1) % u_seg
        bm.faces.new((np, rings[0][iu], rings[0][iu1]))
        bm.faces.new((sp, rings[-1][iu1], rings[-1][iu]))
    for iv in range(len(rings) - 1):
        r0 = rings[iv]
        r1 = rings[iv + 1]
        for iu in range(u_seg):
            iu1 = (iu + 1) % u_seg
            bm.faces.new((r0[iu], r1[iu], r1[iu1], r0[iu1]))
    mat = Matrix.Translation(center)
    obj = finish_object(name, bm, matrix=mat)
    add_subsurf_and_triangulate(obj, levels=0)
    return obj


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


def main():
    clear_scene()

    # 1. Central fluted spiral-torsion organic relic core (~184K tris)
    build_fluted_core("core_fluted", radius=0.27)

    # 2. Three interlocking precision-beveled gyroscope gimbal rings (~600K tris)
    outer_r = 0.86
    mid_r = 0.66
    inner_r = 0.48

    mat_outer = Matrix.Rotation(math.radians(0.0), 4, "X")
    build_ornate_ring(
        "ring_outer",
        major_r=outer_r,
        width=0.14,
        thickness=0.105,
        u_seg=640,
        v_seg=240,
        flute_count=24,
        ridge_amp=0.014,
        matrix=mat_outer,
    )

    mat_mid = Euler((math.radians(54.0), math.radians(16.0), math.radians(12.0)), "XYZ").to_matrix().to_4x4()
    build_ornate_ring(
        "ring_mid",
        major_r=mid_r,
        width=0.115,
        thickness=0.088,
        u_seg=544,
        v_seg=208,
        flute_count=20,
        ridge_amp=0.012,
        matrix=mat_mid,
    )

    mat_inner = Euler((math.radians(-38.0), math.radians(28.0), math.radians(66.0)), "XYZ").to_matrix().to_4x4()
    build_ornate_ring(
        "ring_inner",
        major_r=inner_r,
        width=0.095,
        thickness=0.072,
        u_seg=448,
        v_seg=176,
        flute_count=16,
        ridge_amp=0.010,
        matrix=mat_inner,
    )

    # 3. Four sweeping Gothic flying buttress arches (~120K tris)
    for k in range(4):
        ang = k * math.pi * 0.5 + math.pi * 0.25
        build_flying_arch(f"arch_{k}", start_angle=ang, eq_r=outer_r, pole_z=0.86, u_seg=160, v_seg=64)

    # 4. Twin polar celestial lotus finials / spires (~60K tris)
    build_polar_finial("finial_north", sign_z=1.0, h_seg=128, u_seg=144)
    build_polar_finial("finial_south", sign_z=-1.0, h_seg=128, u_seg=144)

    # 5. Cardan pivot axles along exact plane-intersection lines with flared thrust collars (~70K tris)
    n_outer = Vector((0.0, 0.0, 1.0))
    n_mid = (mat_mid @ Vector((0.0, 0.0, 1.0))).normalized()
    n_inner = (mat_inner @ Vector((0.0, 0.0, 1.0))).normalized()

    axis_om = n_outer.cross(n_mid).normalized()
    for s_idx, s in enumerate((1.0, -1.0)):
        build_pivot_axle(
            f"axle_om_{s_idx}",
            axis_om * (mid_r - 0.015) * s,
            axis_om * (outer_r + 0.015) * s,
            base_r=0.036,
            h_seg=48,
            u_seg=64,
        )
    axis_mi = n_mid.cross(n_inner).normalized()
    for s_idx, s in enumerate((1.0, -1.0)):
        build_pivot_axle(
            f"axle_mi_{s_idx}",
            axis_mi * (inner_r - 0.015) * s,
            axis_mi * (mid_r + 0.015) * s,
            base_r=0.030,
            h_seg=44,
            u_seg=56,
        )
    for s_idx, s in enumerate((1.0, -1.0)):
        build_pivot_axle(
            f"axle_ic_{s_idx}",
            Vector((0.0, 0.0, 0.24 * s)),
            Vector((0.0, 0.0, 0.80 * s)),
            base_r=0.024,
            h_seg=56,
            u_seg=56,
        )

    # 6. Four helical organic tendrils coiling around the core (~65K tris)
    for k in range(4):
        build_helical_tendril(f"tendril_{k}", phase=k * math.pi * 0.5, u_seg=144, v_seg=48)

    # 7. Eight orbital fluted jewel cabochons mounted cleanly on outer ring (~60K tris)
    for k in range(8):
        ang = k * math.pi * 0.25
        pos = Vector(((outer_r + 0.042) * math.cos(ang), (outer_r + 0.042) * math.sin(ang), 0.0))
        build_cabochon(f"cabochon_{k}", pos, u_seg=72, v_seg=44)

    bpy.context.view_layer.update()
    total_verts, total_tris = count_evaluated_mesh()
    print(f"[gen_blender_hero] Evaluated scene: vertices={total_verts:,} triangles={total_tris:,}")
    if total_tris < TARGET_MIN_TRIANGLES:
        raise RuntimeError(f"Expected >= {TARGET_MIN_TRIANGLES:,} triangles, got {total_tris:,}")

    # Save .blend file (for inspection / provenance)
    bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)
    print(f"[gen_blender_hero] Saved {OUT_BLEND}")

    # Export triangulated Y-up OBJ with object groups and no bloat
    bpy.ops.wm.obj_export(
        filepath=OUT_OBJ,
        export_triangulated_mesh=True,
        export_object_groups=True,
        export_normals=False,
        export_uv=False,
        export_materials=False,
        export_colors=False,
        apply_modifiers=True,
        apply_transform=True,
        forward_axis="NEGATIVE_Z",
        up_axis="Y",
    )
    size_mb = os.path.getsize(OUT_OBJ) / (1024.0 * 1024.0)
    print(f"[gen_blender_hero] Exported {OUT_OBJ} ({size_mb:.2f} MB)")


if __name__ == "__main__":
    main()
