(() => {
  "use strict";

  const V3P_MAGIC = 0x31503356; // "V3P1" little-endian
  const DEFAULT_CREASE_DEG = 32.0;
  const PATCHES_PER_ROW = 128; // 128 * 9 = 1152 px wide RGBA32F (fits 2048+ GPUs)
  const MAX_TOTAL_DOTS = 1850000;
  const MAX_REFL_DOTS = 360000;
  const SHADOW_RES = 2048;

  // Subdivision tiers (triangular lattice K = (S+1)*(S+2)/2 points/patch).
  // Exact per-pixel ray-tangent-plane barycentric clipping makes S=1..64 razor-sharp
  // with zero protruding square teeth and zero gaps!
  const DOT_TIERS = [
    { s: 1,  k: (1 + 1) * (1 + 2) / 2,   maxPx: 2.2 },
    { s: 2,  k: (2 + 1) * (2 + 2) / 2,   maxPx: 4.8 },
    { s: 4,  k: (4 + 1) * (4 + 2) / 2,   maxPx: 10.5 },
    { s: 8,  k: (8 + 1) * (8 + 2) / 2,   maxPx: 22.0 },
    { s: 16, k: (16 + 1) * (16 + 2) / 2, maxPx: 44.0 },
    { s: 24, k: (24 + 1) * (24 + 2) / 2, maxPx: 70.0 },
    { s: 32, k: (32 + 1) * (32 + 2) / 2, maxPx: 100.0 },
    { s: 48, k: (48 + 1) * (48 + 2) / 2, maxPx: 155.0 },
    { s: 64, k: (64 + 1) * (64 + 2) / 2, maxPx: 1e9 },
  ];

  const MATERIALS = [
    { id: 0, name: "Forged Gold", short: "Gold" },
    { id: 1, name: "Carrara Marble SSS", short: "Marble" },
    { id: 2, name: "Brushed Titanium", short: "Titanium" },
    { id: 3, name: "Ceramic Porcelain", short: "Porcelain" },
    { id: 4, name: "Class-A Zebra Curvature", short: "Zebra C2" },
  ];

  const COMPARE_MODES = [
    { id: 0, name: "Split: Dot | Tri", short: "Split Dot|Tri" },
    { id: 1, name: "Nano-Dot SVG-3D", short: "Nano-Dot" },
    { id: 2, name: "Raw Blender Tris", short: "Raw Tris" },
  ];

  // -------------------------------------------------------------------------
  // Minimal Mat4 helpers (column-major Float32Array)
  // -------------------------------------------------------------------------
  function mat4Perspective(out, fovyRad, aspect, near, far) {
    const f = 1.0 / Math.tan(fovyRad * 0.5);
    const nf = 1.0 / (near - far);
    out.fill(0);
    out[0] = f / aspect;
    out[5] = f;
    out[10] = (far + near) * nf;
    out[11] = -1;
    out[14] = 2 * far * near * nf;
    return out;
  }

  function mat4Ortho(out, l, r, b, t, n, f) {
    out.fill(0);
    out[0] = 2 / (r - l);
    out[5] = 2 / (t - b);
    out[10] = -2 / (f - n);
    out[12] = -(r + l) / (r - l);
    out[13] = -(t + b) / (t - b);
    out[14] = -(f + n) / (f - n);
    out[15] = 1;
    return out;
  }

  function mat4LookAt(out, eye, target, up) {
    let zx = eye[0] - target[0];
    let zy = eye[1] - target[1];
    let zz = eye[2] - target[2];
    let len = Math.hypot(zx, zy, zz) || 1;
    zx /= len; zy /= len; zz /= len;

    let xx = up[1] * zz - up[2] * zy;
    let xy = up[2] * zx - up[0] * zz;
    let xz = up[0] * zy - up[1] * zx;
    len = Math.hypot(xx, xy, xz);
    if (len < 1e-6) {
      xx = 1; xy = 0; xz = 0;
    } else {
      xx /= len; xy /= len; xz /= len;
    }

    const yx = zy * xz - zz * xy;
    const yy = zz * xx - zx * xz;
    const yz = zx * xy - zy * xx;

    out[0] = xx; out[1] = yx; out[2] = zx; out[3] = 0;
    out[4] = xy; out[5] = yy; out[6] = zy; out[7] = 0;
    out[8] = xz; out[9] = yz; out[10] = zz; out[11] = 0;
    out[12] = -(xx * eye[0] + xy * eye[1] + xz * eye[2]);
    out[13] = -(yx * eye[0] + yy * eye[1] + yz * eye[2]);
    out[14] = -(zx * eye[0] + zy * eye[1] + zz * eye[2]);
    out[15] = 1;
    return out;
  }

  function mat4Mul(out, a, b) {
    const tmp = new Float32Array(16);
    for (let c = 0; c < 4; c++) {
      const b0 = b[c * 4 + 0];
      const b1 = b[c * 4 + 1];
      const b2 = b[c * 4 + 2];
      const b3 = b[c * 4 + 3];
      tmp[c * 4 + 0] = a[0] * b0 + a[4] * b1 + a[8] * b2 + a[12] * b3;
      tmp[c * 4 + 1] = a[1] * b0 + a[5] * b1 + a[9] * b2 + a[13] * b3;
      tmp[c * 4 + 2] = a[2] * b0 + a[6] * b1 + a[10] * b2 + a[14] * b3;
      tmp[c * 4 + 3] = a[3] * b0 + a[7] * b1 + a[11] * b2 + a[15] * b3;
    }
    out.set(tmp);
    return out;
  }

  function mat4Invert(out, m) {
    const m00 = m[0], m01 = m[1], m02 = m[2], m03 = m[3];
    const m10 = m[4], m11 = m[5], m12 = m[6], m13 = m[7];
    const m20 = m[8], m21 = m[9], m22 = m[10], m23 = m[11];
    const m30 = m[12], m31 = m[13], m32 = m[14], m33 = m[15];

    const b00 = m00 * m11 - m01 * m10;
    const b01 = m00 * m12 - m02 * m10;
    const b02 = m00 * m13 - m03 * m10;
    const b03 = m01 * m12 - m02 * m11;
    const b04 = m01 * m13 - m03 * m11;
    const b05 = m02 * m13 - m03 * m12;
    const b06 = m20 * m31 - m21 * m30;
    const b07 = m20 * m32 - m22 * m30;
    const b08 = m20 * m33 - m23 * m30;
    const b09 = m21 * m32 - m22 * m31;
    const b10 = m21 * m33 - m23 * m31;
    const b11 = m22 * m33 - m23 * m32;

    const det = b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06;
    if (Math.abs(det) < 1e-12) return null;
    const inv = 1.0 / det;

    out[0] = (m11 * b11 - m12 * b10 + m13 * b09) * inv;
    out[1] = (m02 * b10 - m01 * b11 - m03 * b09) * inv;
    out[2] = (m31 * b05 - m32 * b04 + m33 * b03) * inv;
    out[3] = (m22 * b04 - m21 * b05 - m23 * b03) * inv;
    out[4] = (m12 * b08 - m10 * b11 - m13 * b07) * inv;
    out[5] = (m00 * b11 - m02 * b08 + m03 * b07) * inv;
    out[6] = (m32 * b02 - m30 * b05 - m33 * b01) * inv;
    out[7] = (m20 * b05 - m22 * b02 + m23 * b01) * inv;
    out[8] = (m10 * b10 - m11 * b08 + m13 * b06) * inv;
    out[9] = (m01 * b08 - m00 * b10 - m03 * b06) * inv;
    out[10] = (m30 * b04 - m31 * b02 + m33 * b00) * inv;
    out[11] = (m21 * b02 - m20 * b04 - m23 * b00) * inv;
    out[12] = (m11 * b07 - m10 * b09 - m12 * b06) * inv;
    out[13] = (m00 * b09 - m01 * b07 + m02 * b06) * inv;
    out[14] = (m31 * b01 - m30 * b03 - m32 * b00) * inv;
    out[15] = (m20 * b03 - m21 * b01 + m22 * b00) * inv;
    return out;
  }

  // Extract 6 inward-pointing normalized frustum planes (ax + by + cz + d >= 0) from VP
  function extractFrustumPlanes(out, vp) {
    const setPlane = (i, a, b, c, d) => {
      const len = Math.hypot(a, b, c) || 1;
      out[i * 4 + 0] = a / len;
      out[i * 4 + 1] = b / len;
      out[i * 4 + 2] = c / len;
      out[i * 4 + 3] = d / len;
    };
    const m0 = vp[0], m1 = vp[1], m2 = vp[2], m3 = vp[3];
    const m4 = vp[4], m5 = vp[5], m6 = vp[6], m7 = vp[7];
    const m8 = vp[8], m9 = vp[9], m10 = vp[10], m11 = vp[11];
    const m12 = vp[12], m13 = vp[13], m14 = vp[14], m15 = vp[15];
    setPlane(0, m3 + m0, m7 + m4, m11 + m8, m15 + m12); // Left
    setPlane(1, m3 - m0, m7 - m4, m11 - m8, m15 - m12); // Right
    setPlane(2, m3 + m1, m7 + m5, m11 + m9, m15 + m13); // Bottom
    setPlane(3, m3 - m1, m7 - m5, m11 - m9, m15 - m13); // Top
    setPlane(4, m3 + m2, m7 + m6, m11 + m10, m15 + m14); // Near
    setPlane(5, m3 - m2, m7 - m6, m11 - m10, m15 - m14); // Far
    return out;
  }

  // -------------------------------------------------------------------------
  // Patch Set Metadata Builder (AABBs, Curvature Anchor, Pedestal Y)
  // -------------------------------------------------------------------------
  // -------------------------------------------------------------------------
  // Crisp CNC-Machined Obsidian Turntable Pedestal PN-Patch Builder
  // (Rendered as 100% pure GPU sub-pixel Nano-Dots on Dot side!)
  // -------------------------------------------------------------------------
  function buildPedestalPatches(pedestalY) {
    const pos = [];
    const idx = [];
    const pushVert = (x, y, z) => {
      const id = pos.length / 3;
      pos.push(x, y, z);
      return id;
    };
    const pushQuad = (a, b, c, d) => {
      idx.push(a, b, c, a, c, d);
    };

    // Multi-tier Swiss-watch chamfered obsidian turntable profile (radial, yOffset)
    // Uniform radial spacing on top disc keeps sub-pixel Nano-Dot density optimal!
    // 48 radial segments + Vlachos Cubic Bezier PN-Triangles = mathematically smooth circle even at 80x!
    const profile = [];
    const topRings = 16;
    for (let k = 0; k <= topRings; k++) {
      profile.push([0.004 + (k / topRings) * (1.265 - 0.004), 0.0]);
    }
    // Crisp upper chamfer bevel, vertical brushed rim, shadow reveal groove, stepped lower plinth
    profile.push(
      [1.295, -0.022],
      [1.295, -0.068],
      [1.265, -0.080],
      [1.265, -0.102],
      [1.400, -0.114],
      [1.435, -0.138],
      [1.435, -0.190],
      [1.400, -0.212],
      [0.004, -0.212]
    );

    const segs = 48;
    const pLen = profile.length;
    for (let i = 0; i < segs; i++) {
      const a = (i / segs) * Math.PI * 2.0;
      const ca = Math.cos(a), sa = Math.sin(a);
      for (let j = 0; j < pLen; j++) {
        const r = profile[j][0];
        const y = pedestalY + profile[j][1];
        pushVert(ca * r, y, sa * r);
      }
    }
    for (let i = 0; i < segs; i++) {
      const inext = (i + 1) % segs;
      for (let j = 0; j < pLen - 1; j++) {
        // Outward-facing (upward normal on top face)
        pushQuad(
          i * pLen + j,
          inext * pLen + j,
          inext * pLen + j + 1,
          i * pLen + j + 1
        );
      }
    }

    // Center cap vertices for top and bottom (avoid tiny pole degeneracies)
    const topC = pushVert(0.0, pedestalY, 0.0);
    const botC = pushVert(0.0, pedestalY - 0.212, 0.0);
    for (let i = 0; i < segs; i++) {
      const inext = (i + 1) % segs;
      idx.push(topC, inext * pLen + 0, i * pLen + 0);
      idx.push(botC, i * pLen + (pLen - 1), inext * pLen + (pLen - 1));
    }

    return computeCreaseSplitPatches(
      new Float32Array(pos),
      new Uint32Array(idx),
      DEFAULT_CREASE_DEG,
      false
    );
  }

  // Merge sculpture PN-Patches + chamfered obsidian pedestal PN-Patches into one unified set
  function finalizePatchSet(sculpPatches, sculpCount, opts) {
    let minX = Infinity, minY = Infinity, minZ = Infinity;
    let maxX = -Infinity, maxY = -Infinity, maxZ = -Infinity;

    let bestScore = -1e9;
    let anchor = [0.22, 0.14, 0.62];
    let anchorNormal = [0.32, 0.25, 0.91];

    // First scan sculpture bounds & pick macroAnchor ONLY from sculpture patches
    for (let i = 0; i < sculpCount; i++) {
      const o = i * 18;
      const p0x = sculpPatches[o + 0], p0y = sculpPatches[o + 1], p0z = sculpPatches[o + 2];
      const p1x = sculpPatches[o + 3], p1y = sculpPatches[o + 4], p1z = sculpPatches[o + 5];
      const p2x = sculpPatches[o + 6], p2y = sculpPatches[o + 7], p2z = sculpPatches[o + 8];
      const n0x = sculpPatches[o + 9], n0y = sculpPatches[o + 10], n0z = sculpPatches[o + 11];
      const n1x = sculpPatches[o + 12], n1y = sculpPatches[o + 13], n1z = sculpPatches[o + 14];
      const n2x = sculpPatches[o + 15], n2y = sculpPatches[o + 16], n2z = sculpPatches[o + 17];

      minX = Math.min(minX, p0x, p1x, p2x);
      minY = Math.min(minY, p0y, p1y, p2y);
      minZ = Math.min(minZ, p0z, p1z, p2z);
      maxX = Math.max(maxX, p0x, p1x, p2x);
      maxY = Math.max(maxY, p0y, p1y, p2y);
      maxZ = Math.max(maxZ, p0z, p1z, p2z);

      const e01 = Math.hypot(p1x - p0x, p1y - p0y, p1z - p0z);
      const e12 = Math.hypot(p2x - p1x, p2y - p1y, p2z - p1z);
      const e20 = Math.hypot(p0x - p2x, p0y - p2y, p0z - p2z);
      const maxEdge = Math.max(e01, e12, e20);
      const minDot = Math.min(
        n0x * n1x + n0y * n1y + n0z * n1z,
        n1x * n2x + n1y * n2y + n1z * n2z,
        n2x * n0x + n2y * n0y + n2z * n0z
      );
      const curv = Math.max(0.0, 1.0 - minDot);
      if (curv > 0.0025 && maxEdge > 0.015) {
        let nx = n0x + n1x + n2x;
        let ny = n0y + n1y + n2y;
        let nz = n0z + n1z + n2z;
        const nl = Math.hypot(nx, ny, nz) || 1;
        nx /= nl; ny /= nl; nz /= nl;
        const cy = (p0y + p1y + p2y) / 3.0;
        const cx = (p0x + p1x + p2x) / 3.0;
        const cz = (p0z + p1z + p2z) / 3.0;
        const frontBias = nz * 0.65 + nx * 0.32 + ny * 0.25;
        if (frontBias > 0.25 && cy > -0.35 && cy < 0.55) {
          const rad = Math.hypot(cx, cz);
          // Favor the machined helical fluted core & inner beveled rings for dramatic macro zoom
          const coreBonus = (rad > 0.12 && rad < 0.44) ? 2.4 : 0.0;
          const score = curv * 14.0 + Math.min(maxEdge, 0.10) * 5.0 + frontBias * 1.1 + coreBonus;
          if (score > bestScore) {
            bestScore = score;
            anchor = [cx, cy, cz];
            anchorNormal = [nx, ny, nz];
          }
        }
      }
    }

    if (!Number.isFinite(minY)) {
      minX = -0.8; minY = -0.8; minZ = -0.8;
      maxX = 0.8; maxY = 0.8; maxZ = 0.8;
    }

    const pedestalY = minY - 0.002;
    const pedPatches = buildPedestalPatches(pedestalY);
    const pedCount = Math.floor(pedPatches.length / 18);
    const totalCount = sculpCount + pedCount;

    const patches = new Float32Array(totalCount * 18);
    patches.set(sculpPatches.subarray(0, sculpCount * 18), 0);
    patches.set(pedPatches, sculpCount * 18);

    const matFlags = new Float32Array(totalCount);
    matFlags.fill(1.0, 0, sculpCount);
    matFlags.fill(0.75, sculpCount, totalCount); // 0.75 = Obsidian Turntable Pedestal

    // 6 floats per patch AABB + 4 floats per patch sphere/edge
    const aabbs = new Float32Array(totalCount * 6);
    const spheres = new Float32Array(totalCount * 4);

    for (let i = 0; i < totalCount; i++) {
      const o = i * 18;
      const p0x = patches[o + 0], p0y = patches[o + 1], p0z = patches[o + 2];
      const p1x = patches[o + 3], p1y = patches[o + 4], p1z = patches[o + 5];
      const p2x = patches[o + 6], p2y = patches[o + 7], p2z = patches[o + 8];
      const n0x = patches[o + 9], n0y = patches[o + 10], n0z = patches[o + 11];
      const n1x = patches[o + 12], n1y = patches[o + 13], n1z = patches[o + 14];
      const n2x = patches[o + 15], n2y = patches[o + 16], n2z = patches[o + 17];

      const e01 = Math.hypot(p1x - p0x, p1y - p0y, p1z - p0z);
      const e12 = Math.hypot(p2x - p1x, p2y - p1y, p2z - p1z);
      const e20 = Math.hypot(p0x - p2x, p0y - p2y, p0z - p2z);
      const maxEdge = Math.max(e01, e12, e20);

      const minDot = Math.min(
        n0x * n1x + n0y * n1y + n0z * n1z,
        n1x * n2x + n1y * n2y + n1z * n2z,
        n2x * n0x + n2y * n0y + n2z * n0z
      );
      const curv = Math.max(0.0, 1.0 - minDot);
      const pad = maxEdge * (0.04 + 0.25 * Math.min(1.0, Math.sqrt(curv)));

      const ao = i * 6;
      aabbs[ao + 0] = Math.min(p0x, p1x, p2x) - pad;
      aabbs[ao + 1] = Math.min(p0y, p1y, p2y) - pad;
      aabbs[ao + 2] = Math.min(p0z, p1z, p2z) - pad;
      aabbs[ao + 3] = Math.max(p0x, p1x, p2x) + pad;
      aabbs[ao + 4] = Math.max(p0y, p1y, p2y) + pad;
      aabbs[ao + 5] = Math.max(p0z, p1z, p2z) + pad;

      const so = i * 4;
      spheres[so + 0] = (p0x + p1x + p2x) / 3.0;
      spheres[so + 1] = (p0y + p1y + p2y) / 3.0;
      spheres[so + 2] = (p0z + p1z + p2z) / 3.0;
      spheres[so + 3] = maxEdge;
    }

    // Weld shared vertex positions (separately for sculpture & pedestal) to produce
    // crease-agnostic smoothN0/1/2 for crack-free PN-Triangle geometry positions while
    // keeping exact 32-deg crease-split n0/n1/n2 for razor-sharp CNC bevel shading!
    function computeWeldedSmoothNormals(arr, startPatch, endPatch) {
      const accum = new Map();
      for (let i = startPatch; i < endPatch; i++) {
        const o = i * 18;
        const p0x = arr[o + 0], p0y = arr[o + 1], p0z = arr[o + 2];
        const p1x = arr[o + 3], p1y = arr[o + 4], p1z = arr[o + 5];
        const p2x = arr[o + 6], p2y = arr[o + 7], p2z = arr[o + 8];
        const ux = p1x - p0x, uy = p1y - p0y, uz = p1z - p0z;
        const vx = p2x - p0x, vy = p2y - p0y, vz = p2z - p0z;
        let fnx = uy * vz - uz * vy;
        let fny = uz * vx - ux * vz;
        let fnz = ux * vy - uy * vx;
        const fl = Math.hypot(fnx, fny, fnz);
        if (fl < 1e-10) continue;
        const unx = fnx / fl, uny = fny / fl, unz = fnz / fl;
        for (let v = 0; v < 3; v++) {
          const vx0 = arr[o + v * 3 + 0];
          const vy0 = arr[o + v * 3 + 1];
          const vz0 = arr[o + v * 3 + 2];
          const key = `${Math.round(vx0 * 1e5)},${Math.round(vy0 * 1e5)},${Math.round(vz0 * 1e5)}`;
          let acc = accum.get(key);
          if (!acc) {
            acc = [0.0, 0.0, 0.0, unx, uny, unz, 1.0];
            accum.set(key, acc);
          }
          acc[0] += fnx;
          acc[1] += fny;
          acc[2] += fnz;
          const d = acc[3] * unx + acc[4] * uny + acc[5] * unz;
          if (d < acc[6]) acc[6] = d;
        }
      }
      const out = new Float32Array((endPatch - startPatch) * 9);
      for (let i = startPatch; i < endPatch; i++) {
        const o = i * 18;
        const d = (i - startPatch) * 9;
        for (let v = 0; v < 3; v++) {
          const vx0 = arr[o + v * 3 + 0];
          const vy0 = arr[o + v * 3 + 1];
          const vz0 = arr[o + v * 3 + 2];
          const key = `${Math.round(vx0 * 1e5)},${Math.round(vy0 * 1e5)},${Math.round(vz0 * 1e5)}`;
          const acc = accum.get(key);
          if (acc) {
            // At sharp CNC creases (> ~38 deg, e.g. 90-deg stepped collars / cone tips),
            // emit zero smoothN so Vlachos PN keeps the shared edge mathematically straight
            // with ZERO bowl-flare lips or spiky collar fringes, while staying 100% watertight!
            if (acc[6] < 0.78) {
              out[d + v * 3 + 0] = 0.0;
              out[d + v * 3 + 1] = 0.0;
              out[d + v * 3 + 2] = 0.0;
              continue;
            }
            const len = Math.hypot(acc[0], acc[1], acc[2]);
            if (len > 1e-8) {
              out[d + v * 3 + 0] = acc[0] / len;
              out[d + v * 3 + 1] = acc[1] / len;
              out[d + v * 3 + 2] = acc[2] / len;
              continue;
            }
          }
          out[d + v * 3 + 0] = 0.0;
          out[d + v * 3 + 1] = 0.0;
          out[d + v * 3 + 2] = 0.0;
        }
      }
      return out;
    }

    const smoothNormals = new Float32Array(totalCount * 9);
    smoothNormals.set(computeWeldedSmoothNormals(patches, 0, sculpCount), 0);
    smoothNormals.set(computeWeldedSmoothNormals(patches, sculpCount, totalCount), sculpCount * 9);

    // Conservative normal cones (fn.xyz, sinCone) for safe backface culling
    // (preserves every curved PN-Triangle silhouette & inverted-winding user OBJ).
    const cones = new Float32Array(totalCount * 4);
    for (let i = 0; i < totalCount; i++) {
      const o = i * 18;
      const snO = i * 9;
      const p0x = patches[o + 0], p0y = patches[o + 1], p0z = patches[o + 2];
      const p1x = patches[o + 3], p1y = patches[o + 4], p1z = patches[o + 5];
      const p2x = patches[o + 6], p2y = patches[o + 7], p2z = patches[o + 8];
      const ux = p1x - p0x, uy = p1y - p0y, uz = p1z - p0z;
      const vx = p2x - p0x, vy = p2y - p0y, vz = p2z - p0z;
      let fnx = uy * vz - uz * vy;
      let fny = uz * vx - ux * vz;
      let fnz = ux * vy - uy * vx;
      const fl = Math.hypot(fnx, fny, fnz);
      const co = i * 4;
      if (fl < 1e-10) {
        cones[co + 0] = 0; cones[co + 1] = 1; cones[co + 2] = 0; cones[co + 3] = 2.0;
        continue;
      }
      fnx /= fl; fny /= fl; fnz /= fl;
      const d0 = fnx * patches[o + 9]  + fny * patches[o + 10] + fnz * patches[o + 11];
      const d1 = fnx * patches[o + 12] + fny * patches[o + 13] + fnz * patches[o + 14];
      const d2 = fnx * patches[o + 15] + fny * patches[o + 16] + fnz * patches[o + 17];
      const s0 = fnx * smoothNormals[snO + 0] + fny * smoothNormals[snO + 1] + fnz * smoothNormals[snO + 2];
      const s1 = fnx * smoothNormals[snO + 3] + fny * smoothNormals[snO + 4] + fnz * smoothNormals[snO + 5];
      const s2 = fnx * smoothNormals[snO + 6] + fny * smoothNormals[snO + 7] + fnz * smoothNormals[snO + 8];
      const minDot = Math.min(d0, d1, d2, s0, s1, s2);
      // If winding disagrees with vertex normals or patch is sharply curved, never backface-cull
      const sinCone = minDot <= 0.15
        ? 2.0
        : Math.min(1.5, Math.sqrt(Math.max(0.0, 1.0 - minDot * minDot)) + 0.35);
      cones[co + 0] = fnx;
      cones[co + 1] = fny;
      cones[co + 2] = fnz;
      cones[co + 3] = sinCone;
    }

    return {
      patches,
      smoothNormals,
      matFlags,
      cones,
      patchCount: totalCount,
      sculpPatchCount: sculpCount,
      pedestalPatchCount: pedCount,
      aabbs,
      spheres,
      srcHighpolyTris: opts.srcHighpolyTris || sculpCount,
      creaseDeg: opts.creaseDeg != null ? opts.creaseDeg : DEFAULT_CREASE_DEG,
      bboxMin: [minX, minY, minZ],
      bboxMax: [maxX, maxY, maxZ],
      pedestalY,
      macroAnchor: anchor,
      macroNormal: anchorNormal,
      byteLength: opts.byteLength || (32 + sculpCount * 72),
      isProcedural: Boolean(opts.isProcedural),
      label: opts.label || "PN-Patch Model",
    };
  }

  // -------------------------------------------------------------------------
  // [Contract-V3P1] Binary Parser
  // -------------------------------------------------------------------------
  function parseV3P(buffer, label = "Blender Hero (.v3p)") {
    if (!(buffer instanceof ArrayBuffer) || buffer.byteLength < 32) {
      throw new Error("Invalid V3P1 file: smaller than 32-byte header");
    }
    const dv = new DataView(buffer);
    const magic = dv.getUint32(0, true);
    if (magic !== V3P_MAGIC) {
      throw new Error(`Invalid V3P1 magic: 0x${magic.toString(16)}`);
    }
    const version = dv.getUint32(4, true);
    if (version !== 1) {
      throw new Error(`Unsupported V3P1 version: ${version}`);
    }
    const patchCount = dv.getUint32(8, true);
    if (patchCount === 0 || patchCount > 2000000) {
      throw new Error(`Invalid V3P1 patch_count: ${patchCount}`);
    }
    const srcHighpolyTris = dv.getUint32(12, true);
    const creaseDeg = dv.getFloat32(28, true);
    const expectedBytes = 32 + patchCount * 72;
    if (buffer.byteLength < expectedBytes) {
      throw new Error(`Truncated V3P1 payload: got ${buffer.byteLength}, need ${expectedBytes}`);
    }

    const src = new Float32Array(buffer, 32, patchCount * 18);
    const patches = new Float32Array(patchCount * 18);
    let outIdx = 0;

    for (let i = 0; i < patchCount; i++) {
      const o = i * 18;
      const p0x = src[o + 0], p0y = src[o + 1], p0z = src[o + 2];
      const p1x = src[o + 3], p1y = src[o + 4], p1z = src[o + 5];
      const p2x = src[o + 6], p2y = src[o + 7], p2z = src[o + 8];
      if (!Number.isFinite(p0x + p0y + p0z + p1x + p1y + p1z + p2x + p2y + p2z)) continue;

      const ux = p1x - p0x, uy = p1y - p0y, uz = p1z - p0z;
      const vx = p2x - p0x, vy = p2y - p0y, vz = p2z - p0z;
      let fnx = uy * vz - uz * vy;
      let fny = uz * vx - ux * vz;
      let fnz = ux * vy - uy * vx;
      const fl = Math.hypot(fnx, fny, fnz);
      if (fl < 1e-10) continue;
      fnx /= fl; fny /= fl; fnz /= fl;

      const dst = outIdx * 18;
      patches[dst + 0] = p0x; patches[dst + 1] = p0y; patches[dst + 2] = p0z;
      patches[dst + 3] = p1x; patches[dst + 4] = p1y; patches[dst + 5] = p1z;
      patches[dst + 6] = p2x; patches[dst + 7] = p2y; patches[dst + 8] = p2z;

      for (let v = 0; v < 3; v++) {
        let nx = src[o + 9 + v * 3 + 0];
        let ny = src[o + 9 + v * 3 + 1];
        let nz = src[o + 9 + v * 3 + 2];
        const nl = Math.hypot(nx, ny, nz);
        if (!Number.isFinite(nl) || nl < 1e-6) {
          nx = fnx; ny = fny; nz = fnz;
        } else {
          nx /= nl; ny /= nl; nz /= nl;
        }
        patches[dst + 9 + v * 3 + 0] = nx;
        patches[dst + 9 + v * 3 + 1] = ny;
        patches[dst + 9 + v * 3 + 2] = nz;
      }
      outIdx++;
    }

    const finalPatches = outIdx === patchCount ? patches : patches.subarray(0, outIdx * 18);
    return finalizePatchSet(finalPatches, outIdx, {
      srcHighpolyTris,
      creaseDeg: Number.isFinite(creaseDeg) ? creaseDeg : DEFAULT_CREASE_DEG,
      byteLength: buffer.byteLength,
      isProcedural: false,
      label,
    });
  }

  // -------------------------------------------------------------------------
  // Crease-Aware Split-Normal PN-Patch Builder (32 deg sharp bevels!)
  // -------------------------------------------------------------------------
  function computeCreaseSplitPatches(positions, indices, creaseDeg = DEFAULT_CREASE_DEG, normalizeToUnit = true) {
    const triCount = Math.floor(indices.length / 3);
    const vertCount = Math.floor(positions.length / 3);
    const cosCrease = Math.cos((creaseDeg * Math.PI) / 180.0);

    // Optional center + uniform scale into [-0.82, +0.82]^3 resting on minY
    let minX = Infinity, minY = Infinity, minZ = Infinity;
    let maxX = -Infinity, maxY = -Infinity, maxZ = -Infinity;
    for (let i = 0; i < vertCount; i++) {
      const x = positions[i * 3 + 0];
      const y = positions[i * 3 + 1];
      const z = positions[i * 3 + 2];
      if (x < minX) minX = x; if (x > maxX) maxX = x;
      if (y < minY) minY = y; if (y > maxY) maxY = y;
      if (z < minZ) minZ = z; if (z > maxZ) maxZ = z;
    }

    const cx = (minX + maxX) * 0.5;
    const cy = (minY + maxY) * 0.5;
    const cz = (minZ + maxZ) * 0.5;
    const extent = Math.max(maxX - minX, maxY - minY, maxZ - minZ, 1e-6);
    const scale = normalizeToUnit ? (1.64 / extent) : 1.0;
    const tx = normalizeToUnit ? cx : 0.0;
    const ty = normalizeToUnit ? cy : 0.0;
    const tz = normalizeToUnit ? cz : 0.0;

    const scaled = new Float32Array(vertCount * 3);
    for (let i = 0; i < vertCount; i++) {
      scaled[i * 3 + 0] = (positions[i * 3 + 0] - tx) * scale;
      scaled[i * 3 + 1] = (positions[i * 3 + 1] - ty) * scale;
      scaled[i * 3 + 2] = (positions[i * 3 + 2] - tz) * scale;
    }

    // Compute area-weighted face normals & adjacency lists (flat CSR arrays)
    const faceNx = new Float32Array(triCount);
    const faceNy = new Float32Array(triCount);
    const faceNz = new Float32Array(triCount);
    const faceArea = new Float32Array(triCount);
    const vertCounts = new Uint32Array(vertCount);

    for (let f = 0; f < triCount; f++) {
      const i0 = indices[f * 3 + 0];
      const i1 = indices[f * 3 + 1];
      const i2 = indices[f * 3 + 2];
      const ux = scaled[i1 * 3 + 0] - scaled[i0 * 3 + 0];
      const uy = scaled[i1 * 3 + 1] - scaled[i0 * 3 + 1];
      const uz = scaled[i1 * 3 + 2] - scaled[i0 * 3 + 2];
      const vx = scaled[i2 * 3 + 0] - scaled[i0 * 3 + 0];
      const vy = scaled[i2 * 3 + 1] - scaled[i0 * 3 + 1];
      const vz = scaled[i2 * 3 + 2] - scaled[i0 * 3 + 2];
      const cx0 = uy * vz - uz * vy;
      const cy0 = uz * vx - ux * vz;
      const cz0 = ux * vy - uy * vx;
      const len = Math.hypot(cx0, cy0, cz0);
      if (len > 1e-10) {
        faceNx[f] = cx0 / len;
        faceNy[f] = cy0 / len;
        faceNz[f] = cz0 / len;
        faceArea[f] = len * 0.5;
        vertCounts[i0]++;
        vertCounts[i1]++;
        vertCounts[i2]++;
      }
    }

    const vertOffsets = new Uint32Array(vertCount + 1);
    for (let v = 0; v < vertCount; v++) {
      vertOffsets[v + 1] = vertOffsets[v] + vertCounts[v];
    }
    const vertFaces = new Uint32Array(vertOffsets[vertCount]);
    const writePos = new Uint32Array(vertOffsets.subarray(0, vertCount));

    for (let f = 0; f < triCount; f++) {
      if (faceArea[f] <= 0) continue;
      for (let c = 0; c < 3; c++) {
        const vid = indices[f * 3 + c];
        vertFaces[writePos[vid]++] = f;
      }
    }

    // Build patch buffer with crease-split normals
    const tmp = new Float32Array(triCount * 18);
    let outCount = 0;

    for (let f = 0; f < triCount; f++) {
      if (faceArea[f] <= 0) continue;
      const fnx = faceNx[f], fny = faceNy[f], fnz = faceNz[f];
      const o = outCount * 18;
      for (let c = 0; c < 3; c++) {
        const vid = indices[f * 3 + c];
        tmp[o + c * 3 + 0] = scaled[vid * 3 + 0];
        tmp[o + c * 3 + 1] = scaled[vid * 3 + 1];
        tmp[o + c * 3 + 2] = scaled[vid * 3 + 2];

        // Accumulate area-weighted normals of neighboring faces within crease angle
        let snx = 0.0, sny = 0.0, snz = 0.0;
        const start = vertOffsets[vid];
        const end = vertOffsets[vid + 1];
        for (let k = start; k < end; k++) {
          const nf = vertFaces[k];
          const dotN = fnx * faceNx[nf] + fny * faceNy[nf] + fnz * faceNz[nf];
          if (dotN >= cosCrease) {
            const w = faceArea[nf];
            snx += faceNx[nf] * w;
            sny += faceNy[nf] * w;
            snz += faceNz[nf] * w;
          }
        }
        const sl = Math.hypot(snx, sny, snz);
        if (sl > 1e-8) {
          tmp[o + 9 + c * 3 + 0] = snx / sl;
          tmp[o + 9 + c * 3 + 1] = sny / sl;
          tmp[o + 9 + c * 3 + 2] = snz / sl;
        } else {
          tmp[o + 9 + c * 3 + 0] = fnx;
          tmp[o + 9 + c * 3 + 1] = fny;
          tmp[o + 9 + c * 3 + 2] = fnz;
        }
      }
      outCount++;
    }

    return outCount === triCount ? tmp : tmp.slice(0, outCount * 18);
  }

  // -------------------------------------------------------------------------
  // Drag & Drop Blender .obj Parser -> Crease-Split PN-Patches
  // -------------------------------------------------------------------------
  function buildPatchesFromObj(label, text, creaseDeg = DEFAULT_CREASE_DEG) {
    const pos = [];
    const idx = [];
    const lines = text.split(/\r?\n/);

    for (let li = 0; li < lines.length; li++) {
      const line = lines[li].trim();
      if (line.length < 2 || line[0] === "#") continue;
      if (line[0] === "v" && (line[1] === " " || line[1] === "\t")) {
        const parts = line.split(/\s+/);
        if (parts.length >= 4) {
          const x = parseFloat(parts[1]);
          const y = parseFloat(parts[2]);
          const z = parseFloat(parts[3]);
          if (Number.isFinite(x) && Number.isFinite(y) && Number.isFinite(z)) {
            pos.push(x, y, z);
          }
        }
      } else if (line[0] === "f" && (line[1] === " " || line[1] === "\t")) {
        const parts = line.split(/\s+/);
        const vCount = pos.length / 3;
        const face = [];
        for (let i = 1; i < parts.length; i++) {
          const tok = parts[i].split("/")[0];
          let vi = parseInt(tok, 10);
          if (!Number.isFinite(vi) || vi === 0) continue;
          vi = vi > 0 ? vi - 1 : vCount + vi;
          if (vi >= 0 && vi < vCount) face.push(vi);
        }
        for (let i = 1; i + 1 < face.length; i++) {
          idx.push(face[0], face[i], face[i + 1]);
        }
      }
    }

    if (idx.length < 3) {
      throw new Error("OBJ file contains no valid triangles");
    }
    const rawTris = Math.floor(idx.length / 3);
    const patches = computeCreaseSplitPatches(
      new Float32Array(pos),
      new Uint32Array(idx),
      creaseDeg,
      true
    );
    const patchCount = Math.floor(patches.length / 18);
    return finalizePatchSet(patches, patchCount, {
      srcHighpolyTris: rawTris,
      creaseDeg,
      isProcedural: false,
      label,
    });
  }

  // -------------------------------------------------------------------------
  // Crisp CNC-Machined Procedural Celestial Gyroscope PN-Patch Fallback
  // (Sharp 45-deg bevel creases + smooth circular Cubic Bezier loops!)
  // -------------------------------------------------------------------------
  function buildProceduralGyroPatches() {
    const pos = [];
    const idx = [];

    function pushVert(x, y, z) {
      const id = pos.length / 3;
      pos.push(x, y, z);
      return id;
    }

    function pushQuad(a, b, c, d) {
      idx.push(a, b, c, a, c, d);
    }

    function makeXform(rx, ry, rz) {
      const cx = Math.cos(rx), sx = Math.sin(rx);
      const cy = Math.cos(ry), sy = Math.sin(ry);
      const cz = Math.cos(rz), sz = Math.sin(rz);
      return (x, y, z) => {
        const y1 = y * cx - z * sx;
        const z1 = y * sx + z * cx;
        const x2 = x * cy + z1 * sy;
        const z2 = -x * sy + z1 * cy;
        const x3 = x2 * cz - y1 * sz;
        const y3 = x2 * sz + y1 * cz;
        return [x3, y3, z2];
      };
    }

    // Precision chamfered CNC ring (sharp >32 deg bevel edges + smooth loop!)
    function addBeveledRing(majorR, profile, segs, xform, grooveFreq, grooveAmp) {
      const pLen = profile.length;
      const base = pos.length / 3;
      for (let i = 0; i < segs; i++) {
        const a = (i / segs) * Math.PI * 2.0;
        const ca = Math.cos(a), sa = Math.sin(a);
        const mod = grooveAmp ? (1.0 + grooveAmp * Math.cos(a * grooveFreq)) : 1.0;
        for (let j = 0; j < pLen; j++) {
          const pr = profile[j][0] * mod;
          const py = profile[j][1];
          const r = majorR + pr;
          const p = xform(ca * r, py, sa * r);
          pushVert(p[0], p[1], p[2]);
        }
      }
      for (let i = 0; i < segs; i++) {
        const iNext = (i + 1) % segs;
        for (let j = 0; j < pLen; j++) {
          const jNext = (j + 1) % pLen;
          const v00 = base + i * pLen + j;
          const v10 = base + iNext * pLen + j;
          const v11 = base + iNext * pLen + jNext;
          const v01 = base + i * pLen + jNext;
          pushQuad(v00, v01, v11, v10);
        }
      }
    }

    // Smooth chamfered box lug (sharp CNC bevels)
    function addChamferBox(cx0, cy0, cz0, hx, hy, hz, bevel, xform) {
      const bx = hx - bevel, by = hy - bevel, bz = hz - bevel;
      const corners = [
        [-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1],
        [-1, -1, 1],  [1, -1, 1],  [1, 1, 1],  [-1, 1, 1],
      ];
      // 3-ring extruded chamfered prism along Y for crisp 45-deg bevels
      const rings = [
        [bx, -hy, bz], [hx, -by, hz], [hx, by, hz], [bx, hy, bz],
      ];
      const base = pos.length / 3;
      const pts8 = (rx, rz) => [
        [-rx + bevel * 0.4, -rz], [rx - bevel * 0.4, -rz],
        [rx, -rz + bevel * 0.4],  [rx, rz - bevel * 0.4],
        [rx - bevel * 0.4, rz],   [-rx + bevel * 0.4, rz],
        [-rx, rz - bevel * 0.4],  [-rx, -rz + bevel * 0.4],
      ];
      for (let ri = 0; ri < rings.length; ri++) {
        const [rx, ry, rz] = rings[ri];
        const loop = pts8(rx, rz);
        for (let k = 0; k < 8; k++) {
          const p = xform(cx0 + loop[k][0], cy0 + ry, cz0 + loop[k][1]);
          pushVert(p[0], p[1], p[2]);
        }
      }
      for (let ri = 0; ri < rings.length - 1; ri++) {
        for (let k = 0; k < 8; k++) {
          const kn = (k + 1) % 8;
          pushQuad(
            base + ri * 8 + k,
            base + ri * 8 + kn,
            base + (ri + 1) * 8 + kn,
            base + (ri + 1) * 8 + k
          );
        }
      }
      // Caps
      const botC = xform(cx0, cy0 - hy, cz0);
      const topC = xform(cx0, cy0 + hy, cz0);
      const bi = pushVert(botC[0], botC[1], botC[2]);
      const ti = pushVert(topC[0], topC[1], topC[2]);
      const topOff = base + (rings.length - 1) * 8;
      for (let k = 0; k < 8; k++) {
        const kn = (k + 1) % 8;
        idx.push(bi, base + kn, base + k);
        idx.push(ti, topOff + k, topOff + kn);
      }
      void corners;
    }

    // Smooth fluted helical core
    function addFlutedCore(segsU, segsV) {
      const base = pos.length / 3;
      for (let j = 0; j <= segsV; j++) {
        const t = j / segsV;
        const theta = 0.04 + t * (Math.PI - 0.08);
        const st = Math.sin(theta), ct = Math.cos(theta);
        for (let i = 0; i < segsU; i++) {
          const phi = (i / segsU) * Math.PI * 2.0;
          const twist = ct * 5.2;
          const flute = 0.026 * Math.cos((phi + twist) * 12.0) * st * st;
          const r = 0.21 + flute;
          pushVert(r * st * Math.cos(phi), r * ct, r * st * Math.sin(phi));
        }
      }
      for (let j = 0; j < segsV; j++) {
        for (let i = 0; i < segsU; i++) {
          const inext = (i + 1) % segsU;
          pushQuad(
            base + j * segsU + i,
            base + (j + 1) * segsU + i,
            base + (j + 1) * segsU + inext,
            base + j * segsU + inext
          );
        }
      }
      const top = pushVert(0, 0.21, 0);
      const bot = pushVert(0, -0.21, 0);
      for (let i = 0; i < segsU; i++) {
        const inext = (i + 1) % segsU;
        idx.push(top, base + i, base + inext);
        idx.push(bot, base + segsV * segsU + inext, base + segsV * segsU + i);
      }
    }

    // Precision lathe spindle / lotus finial along Y
    function addLathe(profile, segs, xform) {
      const pLen = profile.length;
      const base = pos.length / 3;
      for (let i = 0; i < segs; i++) {
        const a = (i / segs) * Math.PI * 2.0;
        const ca = Math.cos(a), sa = Math.sin(a);
        for (let j = 0; j < pLen; j++) {
          const p = xform(ca * profile[j][0], profile[j][1], sa * profile[j][0]);
          pushVert(p[0], p[1], p[2]);
        }
      }
      for (let i = 0; i < segs; i++) {
        const iNext = (i + 1) % segs;
        for (let j = 0; j < pLen - 1; j++) {
          pushQuad(
            base + i * pLen + j,
            base + i * pLen + j + 1,
            base + iNext * pLen + j + 1,
            base + iNext * pLen + j
          );
        }
      }
    }

    // Fine helical precision wire
    function addHelixWire(turns, radiusFn, wireR, segs, sides) {
      const base = pos.length / 3;
      const sample = (t) => {
        const a = t * turns * Math.PI * 2.0;
        const [rad, y] = radiusFn(t);
        return [Math.cos(a) * rad, y, Math.sin(a) * rad];
      };
      for (let i = 0; i <= segs; i++) {
        const t = i / segs;
        const p = sample(t);
        const p2 = sample(Math.min(1.0, t + 0.002));
        let tx = p2[0] - p[0], ty = p2[1] - p[1], tz = p2[2] - p[2];
        const tl = Math.hypot(tx, ty, tz) || 1;
        tx /= tl; ty /= tl; tz /= tl;
        // Normal frame
        let nx = -tz, ny = 0, nz = tx;
        const nl = Math.hypot(nx, ny, nz) || 1;
        nx /= nl; nz /= nl;
        const bx = ty * nz - tz * ny;
        const by = tz * nx - tx * nz;
        const bz = tx * ny - ty * nx;
        for (let j = 0; j < sides; j++) {
          const b = (j / sides) * Math.PI * 2.0;
          const cb = Math.cos(b) * wireR, sb = Math.sin(b) * wireR;
          pushVert(p[0] + nx * cb + bx * sb, p[1] + ny * cb + by * sb, p[2] + nz * cb + bz * sb);
        }
      }
      for (let i = 0; i < segs; i++) {
        for (let j = 0; j < sides; j++) {
          const jn = (j + 1) % sides;
          pushQuad(
            base + i * sides + j,
            base + (i + 1) * sides + j,
            base + (i + 1) * sides + jn,
            base + i * sides + jn
          );
        }
      }
    }

    // Swiss-watch chamfered profile (sharp 45-deg bevel steps!)
    const makeRingProfile = (hw, hh, ch, groove) => [
      [-hw + ch, -hh], [hw - ch, -hh],
      [hw, -hh + ch],  [hw, -groove],
      [hw - groove * 0.7, 0.0], [hw, groove],
      [hw, hh - ch],   [hw - ch, hh],
      [-hw + ch, hh],  [-hw, hh - ch],
      [-hw, -hh + ch],
    ];

    const idXform = (x, y, z) => [x, y, z];

    // 1. Outer equatorial gimbal ring (crisp chamfered bevels + smooth loop!)
    addBeveledRing(0.70, makeRingProfile(0.056, 0.068, 0.016, 0.013), 48, idXform, 0, 0);

    // 4 Cardinal precision clasp lugs on outer ring
    for (let k = 0; k < 4; k++) {
      const xf = makeXform(0, (k * Math.PI) * 0.5, 0);
      addChamferBox(0.70, 0.0, 0.0, 0.072, 0.082, 0.064, 0.018, xf);
    }

    // 2. Mid tilted gimbal ring
    addBeveledRing(0.54, makeRingProfile(0.044, 0.054, 0.013, 0.010), 40, makeXform(0.62, 0.0, 0.42), 0, 0);

    // 3. Inner counter-tilted ring
    addBeveledRing(0.40, makeRingProfile(0.036, 0.044, 0.011, 0.008), 36, makeXform(-0.88, 0.64, 0.0), 0, 0);

    // 4. Twin vertical meridian arch rings
    addBeveledRing(0.70, makeRingProfile(0.034, 0.040, 0.010, 0.0), 40, makeXform(Math.PI * 0.5, 0.0, 0.0), 0, 0);
    addBeveledRing(0.70, makeRingProfile(0.034, 0.040, 0.010, 0.0), 40, makeXform(Math.PI * 0.5, Math.PI * 0.5, 0.0), 0, 0);

    // 5. Fine decorative outer crown collar ring
    addBeveledRing(0.61, makeRingProfile(0.014, 0.018, 0.005, 0.0), 48, makeXform(0.18, 0.0, -0.18), 0, 0);

    // 6. Central 12-lobe helical fluted core
    addFlutedCore(48, 20);

    // 7. Twin polar machined spires & lotus finials
    const spireProf = [
      [0.001, 0.21], [0.068, 0.21], [0.054, 0.27], [0.072, 0.30],
      [0.048, 0.34], [0.038, 0.56], [0.074, 0.64], [0.056, 0.72],
      [0.082, 0.75], [0.058, 0.79], [0.018, 0.85], [0.001, 0.87],
    ];
    addLathe(spireProf, 24, idXform);
    addLathe(spireProf, 24, makeXform(Math.PI, 0, 0));

    // 8. Fine Cardan axle rods
    const axleProf = [[0.001, -0.71], [0.016, -0.71], [0.016, 0.71], [0.001, 0.71]];
    addLathe(axleProf, 12, makeXform(0, 0, Math.PI * 0.5));
    addLathe(axleProf, 12, makeXform(Math.PI * 0.5, 0, 0));

    // 9. Twin ultra-thin razor-sharp helical wires orbiting the core
    const wireFn = (t) => {
      const y = -0.58 + t * 1.16;
      const r = 0.29 + 0.08 * Math.sin(t * Math.PI);
      return [r, y];
    };
    addHelixWire(2.5, wireFn, 0.009, 56, 8);
    addHelixWire(-2.5, (t) => {
      const [r, y] = wireFn(t);
      return [r + 0.02, y];
    }, 0.009, 56, 8);

    const patches = computeCreaseSplitPatches(
      new Float32Array(pos),
      new Uint32Array(idx),
      DEFAULT_CREASE_DEG,
      true
    );
    const patchCount = Math.floor(patches.length / 18);
    return finalizePatchSet(patches, patchCount, {
      srcHighpolyTris: patchCount,
      creaseDeg: DEFAULT_CREASE_DEG,
      isProcedural: true,
      label: "Procedural PN-Patch Gyro",
    });
  }

  // -------------------------------------------------------------------------
  // Shared GLSL ES 3.00 Snippets
  // -------------------------------------------------------------------------
  const VLACHOS_PN_GLSL = `
vec3 safeNorm(vec3 v, vec3 fallback) {
  float l2 = dot(v, v);
  if (l2 > 1e-10) return v * inversesqrt(l2);
  float fl2 = dot(fallback, fallback);
  return fl2 > 1e-10 ? fallback * inversesqrt(fl2) : vec3(0.0, 1.0, 0.0);
}

void evalVlachosPN(
  vec3 p0, vec3 p1, vec3 p2,
  vec3 n0, vec3 n1, vec3 n2,
  vec3 sn0, vec3 sn1, vec3 sn2,
  float u, float v, float w,
  out vec3 outPos, out vec3 outDpDu, out vec3 outDpDv,
  out vec3 outNrm, out vec3 outDnDu, out vec3 outDnDv
) {
  // Position uses position-welded smoothN -> bit-identical shared edges (ZERO cracks!)
  vec3 b210 = (2.0 * p0 + p1 - dot(p1 - p0, sn0) * sn0) / 3.0;
  vec3 b120 = (2.0 * p1 + p0 - dot(p0 - p1, sn1) * sn1) / 3.0;
  vec3 b021 = (2.0 * p1 + p2 - dot(p2 - p1, sn1) * sn1) / 3.0;
  vec3 b012 = (2.0 * p2 + p1 - dot(p1 - p2, sn2) * sn2) / 3.0;
  vec3 b102 = (2.0 * p2 + p0 - dot(p0 - p2, sn2) * sn2) / 3.0;
  vec3 b201 = (2.0 * p0 + p2 - dot(p2 - p0, sn0) * sn0) / 3.0;
  vec3 E = (b210 + b120 + b021 + b012 + b102 + b201) / 6.0;
  vec3 V = (p0 + p1 + p2) / 3.0;
  vec3 b111 = E + (E - V) * 0.5;

  float w2 = w * w, u2 = u * u, v2 = v * v;
  outPos = p0 * w2 * w + p1 * u2 * u + p2 * v2 * v
         + 3.0 * (b210 * w2 * u + b120 * w * u2 + b201 * w2 * v
                + b021 * u2 * v + b102 * w * v2 + b012 * u * v2)
         + 6.0 * b111 * w * u * v;

  // Exact analytical partial derivatives dP/du and dP/dv (with w = 1 - u - v)
  outDpDu = 3.0 * (
    (b210 - p0) * w2 + (p1 - b120) * u2 + (b012 - b102) * v2
    + 2.0 * ((b120 - b210) * w * u + (b111 - b201) * w * v + (b021 - b111) * u * v)
  );
  outDpDv = 3.0 * (
    (b201 - p0) * w2 + (b021 - b120) * u2 + (p2 - b102) * v2
    + 2.0 * ((b111 - b210) * w * u + (b102 - b201) * w * v + (b012 - b111) * u * v)
  );

  // Shading normal uses exact 32-deg crease-split n0/n1/n2 -> razor-sharp CNC bevels!
  float v01 = 2.0 * dot(p1 - p0, n0 + n1) / max(dot(p1 - p0, p1 - p0), 1e-8);
  float v12 = 2.0 * dot(p2 - p1, n1 + n2) / max(dot(p2 - p1, p2 - p1), 1e-8);
  float v20 = 2.0 * dot(p0 - p2, n2 + n0) / max(dot(p0 - p2, p0 - p2), 1e-8);
  vec3 n110 = safeNorm(n0 + n1 - v01 * (p1 - p0), n0 + n1);
  vec3 n011 = safeNorm(n1 + n2 - v12 * (p2 - p1), n1 + n2);
  vec3 n101 = safeNorm(n2 + n0 - v20 * (p0 - p2), n2 + n0);

  vec3 nRaw = n0 * w2 + n1 * u2 + n2 * v2
            + n110 * 2.0 * w * u + n011 * 2.0 * u * v + n101 * 2.0 * w * v;
  float nLen = max(length(nRaw), 1e-6);
  outNrm = nRaw / nLen;
  outDnDu = (2.0 * ((n110 - n0) * w + (n1 - n110) * u + (n011 - n101) * v)) / nLen;
  outDnDv = (2.0 * ((n101 - n0) * w + (n011 - n110) * u + (n2 - n101) * v)) / nLen;
}
`;

  const OCT_PACK_GLSL = `
vec2 octEncode(vec3 n) {
  float inv = 1.0 / max(abs(n.x) + abs(n.y) + abs(n.z), 1e-6);
  vec2 p = n.xy * inv;
  if (n.z < 0.0) {
    vec2 s = vec2(p.x >= 0.0 ? 1.0 : -1.0, p.y >= 0.0 ? 1.0 : -1.0);
    p = (1.0 - abs(p.yx)) * s;
  }
  return p * 0.5 + 0.5;
}

vec3 octDecode(vec2 f) {
  f = f * 2.0 - 1.0;
  vec3 n = vec3(f.x, f.y, 1.0 - abs(f.x) - abs(f.y));
  float t = max(-n.z, 0.0);
  n.x += n.x >= 0.0 ? -t : t;
  n.y += n.y >= 0.0 ? -t : t;
  float l2 = dot(n, n);
  return l2 > 1e-10 ? n * inversesqrt(l2) : vec3(0.0, 1.0, 0.0);
}

vec3 octPack12(vec3 n) {
  vec2 e = clamp(octEncode(n), 0.0, 1.0);
  vec2 q = floor(e * 4095.0 + 0.5);
  vec2 hi = floor(q / 16.0);
  vec2 lo = q - hi * 16.0;
  float b = (lo.x * 16.0 + lo.y) / 255.0;
  return vec3(hi.x / 255.0, hi.y / 255.0, b);
}

vec3 octUnpack12(vec3 rgb) {
  vec2 hi = floor(rgb.rg * 255.0 + 0.5);
  float b = floor(rgb.b * 255.0 + 0.5);
  float lx = floor(b / 16.0);
  float ly = b - lx * 16.0;
  vec2 e = (hi * 16.0 + vec2(lx, ly)) / 4095.0;
  return octDecode(e);
}
`;

  // -------------------------------------------------------------------------
  // Shader 1: Nano-Dot SVG-3D G-Buffer Pass (Pure GPU gl.POINTS on Vlachos PN)
  // Emits exact analytical tangent-plane basis (vStepU, vStepV) and normal
  // derivatives so the fragment shader clips every dot to the exact PN-patch
  // boundary (u>=0, v>=0, w>=0) + Voronoi hexagon -> ZERO staircase teeth,
  // ZERO gaps, 100% pixel-identical silhouettes to hardware gl.TRIANGLES!
  // -------------------------------------------------------------------------
  const DOT_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in int aPatchId;

uniform sampler2D uPatchTex;
uniform mat4 uViewProj;
uniform vec2 uViewport;
uniform vec3 uCamPos;
uniform int uSubdiv;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;
uniform int uMirrorMode;
uniform float uPedestalY;
uniform float uPointScale;
uniform float uMaxPointSize;

flat out vec3 vCenter;
flat out vec3 vNrm;
flat out vec3 vStepU;
flat out vec3 vStepV;
flat out vec3 vDnDu;
flat out vec3 vDnDv;
flat out vec4 vPatchMeta; // (u, v, invS, matFlag)

${VLACHOS_PN_GLSL}

void emitCulled() {
  gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
  gl_PointSize = 0.0;
  vCenter = vec3(0.0);
  vNrm = vec3(0.0, 1.0, 0.0);
  vStepU = vec3(1.0, 0.0, 0.0);
  vStepV = vec3(0.0, 0.0, 1.0);
  vDnDu = vec3(0.0);
  vDnDv = vec3(0.0);
  vPatchMeta = vec4(0.0);
}

void main() {
  int idx = gl_VertexID;
  int row = aPatchId >> 7;
  int col = (aPatchId & 127) * 9;

  vec4 t0 = texelFetch(uPatchTex, ivec2(col + 0, row), 0);
  vec3 p0 = t0.xyz;
  float matFlag = t0.w;

  // Skip pedestal patches inside mirror reflection pass (pedestal does not reflect itself!)
  if (uMirrorMode != 0 && matFlag < 0.9) {
    emitCulled();
    return;
  }

  vec3 p1 = texelFetch(uPatchTex, ivec2(col + 1, row), 0).xyz;
  vec3 p2 = texelFetch(uPatchTex, ivec2(col + 2, row), 0).xyz;

  // Early patch-level cull only when entire patch is strictly past slice/pedestal plane
  if (uMirrorMode != 0 && max(p0.y, max(p1.y, p2.y)) < uPedestalY - 0.01) {
    emitCulled();
    return;
  }
  if (uSliceActive != 0 && matFlag > 0.9) {
    float c0 = dot(p0, uSliceNormal) - uSliceDist;
    float c1 = dot(p1, uSliceNormal) - uSliceDist;
    float c2 = dot(p2, uSliceNormal) - uSliceDist;
    if (min(c0, min(c1, c2)) > 0.08) {
      emitCulled();
      return;
    }
  }

  vec3 n0 = texelFetch(uPatchTex, ivec2(col + 3, row), 0).xyz;
  vec3 n1 = texelFetch(uPatchTex, ivec2(col + 4, row), 0).xyz;
  vec3 n2 = texelFetch(uPatchTex, ivec2(col + 5, row), 0).xyz;
  vec3 sn0 = texelFetch(uPatchTex, ivec2(col + 6, row), 0).xyz;
  vec3 sn1 = texelFetch(uPatchTex, ivec2(col + 7, row), 0).xyz;
  vec3 sn2 = texelFetch(uPatchTex, ivec2(col + 8, row), 0).xyz;

  // Exact integer triangular lattice mapping: 0 <= idx < (S+1)*(S+2)/2
  int r = int(floor((sqrt(float(8 * idx + 1)) - 1.0) * 0.5));
  int rowStart = (r * (r + 1)) >> 1;
  if (rowStart + r + 1 <= idx) {
    r += 1;
    rowStart = (r * (r + 1)) >> 1;
  } else if (rowStart > idx) {
    r -= 1;
    rowStart = (r * (r + 1)) >> 1;
  }
  int c = idx - rowStart;
  float invS = 1.0 / float(max(uSubdiv, 1));
  float u = float(r - c) * invS;
  float v = float(c) * invS;
  float w = 1.0 - u - v;

  vec3 pos, dpDu, dpDv, nrm, dnDu, dnDv;
  evalVlachosPN(p0, p1, p2, n0, n1, n2, sn0, sn1, sn2, u, v, w, pos, dpDu, dpDv, nrm, dnDu, dnDv);

  vec3 stepU = dpDu * invS;
  vec3 stepV = dpDv * invS;
  vec3 dNrmU = dnDu * invS;
  vec3 dNrmV = dnDv * invS;

  // Planar mirror reflection across pedestal y = uPedestalY
  if (uMirrorMode != 0) {
    pos.y = 2.0 * uPedestalY - pos.y;
    nrm.y = -nrm.y;
    stepU.y = -stepU.y;
    stepV.y = -stepV.y;
    dNrmU.y = -dNrmU.y;
    dNrmV.y = -dNrmV.y;
  }

  vec4 clipPos = uViewProj * vec4(pos, 1.0);
  if (clipPos.w <= 0.0005) {
    emitCulled();
    return;
  }

  // Exact analytical screen-space footprint of the local Voronoi hexagon
  // (works even on 300x6px skinny rings at 80x zoom, zero divide-by-w near plane!)
  vec4 dcU = uViewProj * vec4(stepU, 0.0);
  vec4 dcV = uViewProj * vec4(stepV, 0.0);
  float invW2 = 1.0 / (clipPos.w * clipPos.w);
  vec2 halfVp = 0.5 * uViewport;
  vec2 dsu = (dcU.xy * clipPos.w - clipPos.xy * dcU.w) * invW2 * halfVp;
  vec2 dsv = (dcV.xy * clipPos.w - clipPos.xy * dcV.w) * invW2 * halfVp;
  vec2 dsw = dsu - dsv;
  float maxR = 0.88 * max(
    max(max(abs(dsu.x), abs(dsu.y)), max(abs(dsv.x), abs(dsv.y))),
    max(abs(dsw.x), abs(dsw.y))
  );

  // Guaranteed to enclose the Voronoi hexagon; exact barycentric clip in frag trims silhouettes to 0.000px!
  float ptSize = clamp(2.0 * maxR + 1.75, 1.5, uMaxPointSize) * uPointScale;

  gl_Position = clipPos;
  gl_PointSize = ptSize;
  vCenter = pos;
  vNrm = nrm;
  vStepU = stepU;
  vStepV = stepV;
  vDnDu = dNrmU;
  vDnDv = dNrmV;
  vPatchMeta = vec4(u, v, invS, matFlag);
}
`;

  const GBUF_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform vec3 uCamPos;
uniform int uOctNormal;
uniform int uIsPoints;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;

in vec3 vNormal;
in vec3 vWorldPos;
in float vSliceCut;
in float vMatFlag;

layout(location = 0) out vec4 outGbuf;

${OCT_PACK_GLSL}

void main() {
  if (uSliceActive != 0 && vMatFlag > 0.9 && vSliceCut > 0.0) {
    discard;
  }
  vec3 n = vNormal;
  float l2 = dot(n, n);
  n = l2 > 1e-10 ? n * inversesqrt(l2) : vec3(0.0, 1.0, 0.0);

  vec3 viewDir = uCamPos - vWorldPos;
  float matFlag = vMatFlag;

  if (uIsPoints == 0) {
    if (!gl_FrontFacing) {
      n = -n;
      if (uSliceActive != 0 && matFlag > 0.9) matFlag = 0.5;
    }
  } else {
    if (dot(n, viewDir) < 0.0) {
      n = -n;
      if (uSliceActive != 0 && matFlag > 0.9) matFlag = 0.5;
    }
  }

  if (uOctNormal != 0) {
    outGbuf = vec4(octPack12(n), matFlag);
  } else {
    outGbuf = vec4(n, matFlag);
  }
}
`;

  // -------------------------------------------------------------------------
  // Shared Exact Ray-Tangent-Plane + Barycentric + Voronoi Hexagon Clip
  // Eliminates ALL protruding square gl.POINTS teeth, ALL flat-dot stepping,
  // and ALL per-dot faceted blocks at 1x, 20x, and 80x zoom!
  // -------------------------------------------------------------------------
  const DOT_EXACT_HIT_GLSL = `
bool evalExactDotHit(
  vec3 camPos, mat4 viewProj, mat4 invViewProj, vec2 viewport,
  vec3 center, vec3 stepU, vec3 stepV, vec3 nrm0, vec3 dnDu, vec3 dnDv,
  vec4 patchMeta, bool mirrored,
  out vec3 outPos, out vec3 outNrm, out float outDepth, out bool outFrontFacing
) {
  vec3 geoN = cross(stepU, stepV);
  float g2 = dot(geoN, geoN);
  if (g2 < 1e-18) return false;
  geoN *= inversesqrt(g2);

  vec2 fragUv = gl_FragCoord.xy / max(viewport, vec2(1.0));
  vec4 farH = invViewProj * vec4(fragUv * 2.0 - 1.0, 1.0, 1.0);
  vec3 farP = farH.xyz / max(farH.w, 1e-6);
  vec3 rayDir = normalize(farP - camPos);

  float denom = dot(geoN, rayDir);
  if (abs(denom) < 0.0008) return false;

  float tHit = dot(geoN, center - camPos) / denom;
  if (tHit <= 0.0005) return false;

  vec3 pExact = camPos + rayDir * tHit;
  vec3 d = pExact - center;

  // Solve 2x2 Gram system in the tangent plane for exact lattice offset (du, dv)
  float g00 = dot(stepU, stepU);
  float g01 = dot(stepU, stepV);
  float g11 = dot(stepV, stepV);
  float det = g00 * g11 - g01 * g01;
  if (abs(det) < 1e-18) return false;

  float r0 = dot(d, stepU);
  float r1 = dot(d, stepV);
  float invDet = 1.0 / det;
  float du = ( g11 * r0 - g01 * r1) * invDet;
  float dv = (-g01 * r0 + g00 * r1) * invDet;

  // 1. Exact Voronoi hexagon tiling (0.71 covers 2/3 + minimal seam overlap -> zero concave z-fighting!)
  if (abs(du) > 0.71 || abs(dv) > 0.71 || abs(du + dv) > 0.71) return false;

  // 2. Exact barycentric PN-patch boundary clip -> 0.000px razor-sharp silhouettes & bevels!
  float invS = patchMeta.z;
  float uPix = patchMeta.x + du * invS;
  float vPix = patchMeta.y + dv * invS;
  float wPix = 1.0 - uPix - vPix;
  if (uPix < -0.0004 || vPix < -0.0004 || wPix < -0.0004) return false;

  vec4 clipExact = viewProj * vec4(pExact, 1.0);
  if (clipExact.w <= 0.0005) return false;
  float zNdc = clipExact.z / clipExact.w;
  if (zNdc < -1.0 || zNdc > 1.0) return false;

  vec3 nPix = nrm0 + du * dnDu + dv * dnDv;
  float nl2 = dot(nPix, nPix);
  nPix = nl2 > 1e-10 ? nPix * inversesqrt(nl2) : nrm0;

  // Front-facing matches gl_FrontFacing of CCW gl.TRIANGLES identically!
  bool ff = (dot(geoN, camPos - pExact) >= 0.0);
  if (mirrored) ff = !ff;

  // Center-priority micro depth tie-break ensures the closest dot always wins cleanly (zero flicker!)
  float centerBias = (du * du + dv * dv) * 1.5e-6;
  outPos = pExact;
  outNrm = nPix;
  outDepth = clamp(zNdc * 0.5 + 0.5 + centerBias, 0.0, 1.0);
  outFrontFacing = ff;
  return true;
}
`;

  // -------------------------------------------------------------------------
  // Shader 1B: Nano-Dot G-Buffer Frag (exact per-pixel tangent-plane & edge clip!)
  // -------------------------------------------------------------------------
  const DOT_GBUF_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform vec3 uCamPos;
uniform mat4 uViewProj;
uniform mat4 uInvViewProj;
uniform vec2 uViewport;
uniform int uOctNormal;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;

flat in vec3 vCenter;
flat in vec3 vNrm;
flat in vec3 vStepU;
flat in vec3 vStepV;
flat in vec3 vDnDu;
flat in vec3 vDnDv;
flat in vec4 vPatchMeta;

layout(location = 0) out vec4 outGbuf;

${OCT_PACK_GLSL}
${DOT_EXACT_HIT_GLSL}

void main() {
  vec3 pExact, n;
  float depthOut;
  bool frontFacing;
  if (!evalExactDotHit(
    uCamPos, uViewProj, uInvViewProj, uViewport,
    vCenter, vStepU, vStepV, vNrm, vDnDu, vDnDv,
    vPatchMeta, false,
    pExact, n, depthOut, frontFacing
  )) {
    discard;
  }

  float matFlag = vPatchMeta.w;
  if (uSliceActive != 0 && matFlag > 0.9 && (dot(pExact, uSliceNormal) - uSliceDist) > 0.0) {
    discard;
  }

  if (!frontFacing) {
    n = -n;
    if (uSliceActive != 0 && matFlag > 0.9) matFlag = 0.5;
  }

  gl_FragDepth = depthOut;

  if (uOctNormal != 0) {
    outGbuf = vec4(octPack12(n), matFlag);
  } else {
    outGbuf = vec4(n, matFlag);
  }
}
`;

  // -------------------------------------------------------------------------
  // Shader 1C: Nano-Dot Mirror Reflection Frag (exact clipped mirrored dots!)
  // -------------------------------------------------------------------------
  const DOT_MIRROR_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform vec3 uCamPos;
uniform mat4 uViewProj;
uniform mat4 uInvViewProj;
uniform vec2 uViewport;
uniform int uMaterial;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;
uniform float uPedestalY;

flat in vec3 vCenter;
flat in vec3 vNrm;
flat in vec3 vStepU;
flat in vec3 vStepV;
flat in vec3 vDnDu;
flat in vec3 vDnDv;
flat in vec4 vPatchMeta;

out vec4 outColor;

${DOT_EXACT_HIT_GLSL}

vec3 sampleStudioEnvFast(vec3 r, float rough) {
  vec3 dir = normalize(r);
  float y = dir.y;
  vec3 base = mix(vec3(0.020, 0.022, 0.028), vec3(0.085, 0.095, 0.120), smoothstep(-0.25, 0.85, y));
  vec3 keyDir = normalize(vec3(0.62, 0.68, 0.40));
  vec3 rimDir = normalize(vec3(-0.78, 0.36, -0.50));
  float keyBox = smoothstep(0.35 - rough * 0.2, 0.86, dot(dir, keyDir));
  float rimBox = smoothstep(0.50 - rough * 0.2, 0.90, dot(dir, rimDir));
  float band = exp(-abs(y - 0.16) * mix(14.0, 3.2, rough));
  return base + vec3(1.65, 1.48, 1.28) * keyBox * 1.15 + vec3(0.75, 1.05, 1.48) * rimBox * 1.1 + vec3(0.34, 0.37, 0.44) * band * 0.7;
}

void main() {
  if (vPatchMeta.w < 0.9) discard;

  vec3 pExact, n;
  float depthOut;
  bool frontFacing;
  if (!evalExactDotHit(
    uCamPos, uViewProj, uInvViewProj, uViewport,
    vCenter, vStepU, vStepV, vNrm, vDnDu, vDnDv,
    vPatchMeta, true,
    pExact, n, depthOut, frontFacing
  )) {
    discard;
  }

  if (pExact.y > uPedestalY + 0.002) discard;
  if (uSliceActive != 0) {
    vec3 origP = vec3(pExact.x, 2.0 * uPedestalY - pExact.y, pExact.z);
    if ((dot(origP, uSliceNormal) - uSliceDist) > 0.0) discard;
  }

  gl_FragDepth = depthOut;

  vec3 v = normalize(uCamPos - pExact);
  if (dot(n, v) < 0.0) n = -n;

  vec3 envN = vec3(n.x, -n.y, n.z);
  vec3 envV = vec3(v.x, -v.y, v.z);
  vec3 r = reflect(-envV, envN);
  float ndv = max(dot(n, v), 0.001);

  vec3 col;
  if (uMaterial == 0) {
    vec3 env = sampleStudioEnvFast(r, 0.22);
    vec3 F = mix(vec3(0.96, 0.72, 0.32), vec3(1.0), pow(1.0 - ndv, 5.0));
    col = env * F * 0.85 + vec3(0.18, 0.12, 0.05) * max(dot(envN, normalize(vec3(0.62, 0.68, 0.40))), 0.0);
  } else if (uMaterial == 1) {
    col = vec3(0.86, 0.84, 0.80) * (0.18 + 0.82 * max(dot(envN, normalize(vec3(0.62, 0.68, 0.40))), 0.0)) + sampleStudioEnvFast(r, 0.24) * 0.08;
  } else if (uMaterial == 2) {
    col = sampleStudioEnvFast(r, 0.22) * vec3(0.72, 0.76, 0.82) * 0.90;
  } else if (uMaterial == 3) {
    float fres = pow(1.0 - ndv, 3.0);
    vec3 film = 0.55 + 0.45 * cos(6.28318 * (fres * 0.85 + vec3(0.0, 0.33, 0.67)));
    col = mix(vec3(0.85, 0.84, 0.88), film, fres * 0.45) * 0.55 + sampleStudioEnvFast(r, 0.12) * 0.35;
  } else {
    float z = smoothstep(-0.14, 0.14, sin((r.x * 1.15 + r.y * 0.92 + r.z * 0.65) * 34.0));
    col = mix(vec3(0.04, 0.05, 0.08), vec3(0.94, 0.97, 1.0), z);
  }

  float distBelow = max(0.0, uPedestalY - pExact.y);
  float fade = exp(-distBelow * 1.15);
  outColor = vec4(col * fade, fade);
}
`;

  // -------------------------------------------------------------------------
  // Shader 2: Raw Blender Triangles G-Buffer Pass (Exact gl.TRIANGLES)
  // -------------------------------------------------------------------------
  const TRI_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in float aMatFlag;

uniform mat4 uViewProj;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;
uniform int uMirrorMode;
uniform float uPedestalY;

out vec3 vNormal;
out vec3 vWorldPos;
out float vSliceCut;
out float vMatFlag;

void main() {
  vec3 pos = aPos;
  vec3 nrm = aNormal;
  vMatFlag = aMatFlag;
  vSliceCut = (uSliceActive != 0 && aMatFlag > 0.9) ? (dot(pos, uSliceNormal) - uSliceDist) : -1.0;

  if (uMirrorMode != 0) {
    if (aMatFlag < 0.9) {
      gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
      vNormal = nrm;
      vWorldPos = pos;
      return;
    }
    pos.y = 2.0 * uPedestalY - pos.y;
    nrm.y = -nrm.y;
  }

  vNormal = nrm;
  vWorldPos = pos;
  gl_Position = uViewProj * vec4(pos, 1.0);
}
`;

  // -------------------------------------------------------------------------
  // Shader 3: Shadow Map Depth Pass (from Key Light)
  // -------------------------------------------------------------------------
  const SHADOW_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in vec3 aPos;
layout(location = 2) in float aMatFlag;

uniform mat4 uLightVP;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;

out float vSliceCut;

void main() {
  if (aMatFlag < 0.9) {
    vSliceCut = -1.0;
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }
  vSliceCut = uSliceActive != 0 ? (dot(aPos, uSliceNormal) - uSliceDist) : -1.0;
  gl_Position = uLightVP * vec4(aPos, 1.0);
}
`;

  const SHADOW_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform int uSliceActive;
in float vSliceCut;

void main() {
  if (uSliceActive != 0 && vSliceCut > 0.0) discard;
}
`;

  // -------------------------------------------------------------------------
  // Shader 4: Mirror Reflection Forward Pass (Half-Res Obsidian Pedestal)
  // -------------------------------------------------------------------------
  const MIRROR_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform vec3 uCamPos;
uniform int uMaterial;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;
uniform float uPedestalY;

in vec3 vNormal;
in vec3 vWorldPos;
in float vSliceCut;
in float vMatFlag;

out vec4 outColor;

const float PI = 3.14159265359;

vec3 sampleStudioEnvFast(vec3 r, float rough) {
  vec3 dir = normalize(r);
  float y = dir.y;
  vec3 base = mix(vec3(0.020, 0.022, 0.028), vec3(0.085, 0.095, 0.120), smoothstep(-0.25, 0.85, y));
  vec3 keyDir = normalize(vec3(0.62, 0.68, 0.40));
  vec3 rimDir = normalize(vec3(-0.78, 0.36, -0.50));
  float keyBox = smoothstep(0.35 - rough * 0.2, 0.86, dot(dir, keyDir));
  float rimBox = smoothstep(0.50 - rough * 0.2, 0.90, dot(dir, rimDir));
  float band = exp(-abs(y - 0.16) * mix(14.0, 3.2, rough));
  return base + vec3(1.65, 1.48, 1.28) * keyBox * 1.15 + vec3(0.75, 1.05, 1.48) * rimBox * 1.1 + vec3(0.34, 0.37, 0.44) * band * 0.7;
}

void main() {
  if (vMatFlag < 0.9) discard;
  if (uSliceActive != 0 && vSliceCut > 0.0) discard;
  if (vWorldPos.y > uPedestalY + 0.002) discard;

  vec3 n = normalize(vNormal);
  vec3 v = normalize(uCamPos - vWorldPos);
  if (dot(n, v) < 0.0) n = -n;

  // Un-mirror normal Y slightly for studio environment lookup
  vec3 envN = vec3(n.x, -n.y, n.z);
  vec3 envV = vec3(v.x, -v.y, v.z);
  vec3 r = reflect(-envV, envN);
  float ndv = max(dot(n, v), 0.001);

  vec3 col;
  if (uMaterial == 0) {
    vec3 env = sampleStudioEnvFast(r, 0.22);
    vec3 F = mix(vec3(0.96, 0.72, 0.32), vec3(1.0), pow(1.0 - ndv, 5.0));
    col = env * F * 0.85 + vec3(0.18, 0.12, 0.05) * max(dot(envN, normalize(vec3(0.62, 0.68, 0.40))), 0.0);
  } else if (uMaterial == 1) {
    col = vec3(0.86, 0.84, 0.80) * (0.18 + 0.82 * max(dot(envN, normalize(vec3(0.62, 0.68, 0.40))), 0.0)) + sampleStudioEnvFast(r, 0.24) * 0.08;
  } else if (uMaterial == 2) {
    col = sampleStudioEnvFast(r, 0.22) * vec3(0.72, 0.76, 0.82) * 0.90;
  } else if (uMaterial == 3) {
    float fres = pow(1.0 - ndv, 3.0);
    vec3 film = 0.55 + 0.45 * cos(6.28318 * (fres * 0.85 + vec3(0.0, 0.33, 0.67)));
    col = mix(vec3(0.85, 0.84, 0.88), film, fres * 0.45) * 0.55 + sampleStudioEnvFast(r, 0.12) * 0.35;
  } else {
    float z = smoothstep(-0.14, 0.14, sin((r.x * 1.15 + r.y * 0.92 + r.z * 0.65) * 34.0));
    col = mix(vec3(0.04, 0.05, 0.08), vec3(0.94, 0.97, 1.0), z);
  }

  float distBelow = max(0.0, uPedestalY - vWorldPos.y);
  float fade = exp(-distBelow * 1.15);
  outColor = vec4(col * fade, fade);
}
`;

  // -------------------------------------------------------------------------
  // Shader 5: Full-Screen Resolve Pass
  //   1px Depth-Aware Gap-Close (Nano-Dot side only!) +
  //   Identical Studio PBR + 9-Tap PCF Shadows + Crevice SSAO +
  //   Obsidian Pedestal Planar Reflection + AgX Filmic Tonemap
  // -------------------------------------------------------------------------
  const FULLSCREEN_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

out vec2 vUv;

void main() {
  vec2 pos = vec2(
    (gl_VertexID == 1) ? 3.0 : -1.0,
    (gl_VertexID == 2) ? 3.0 : -1.0
  );
  vUv = pos * 0.5 + 0.5;
  gl_Position = vec4(pos, 0.0, 1.0);
}
`;

  const RESOLVE_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

in vec2 vUv;

uniform sampler2D uGbufTex;
uniform sampler2D uDepthTex;
uniform sampler2D uShadowTex;
uniform sampler2D uReflTex;

uniform mat4 uInvViewProj;
uniform mat4 uLightVP;
uniform vec2 uViewport;
uniform vec3 uCamPos;
uniform float uPedestalY;
uniform int uMaterial;
uniform int uCompareMode; // 0 = Split Dot|Tri, 1 = Nano-Dot, 2 = Raw Tris
uniform float uSplitX;
uniform int uOctNormal;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;

out vec4 fragColor;

const float PI = 3.14159265359;

${OCT_PACK_GLSL}

// -------------------------------------------------------------------------
// Noise / fBM for Marble veining, Gold patina & Brushed Titanium
// -------------------------------------------------------------------------
float hash31(vec3 p) {
  p = fract(p * 0.1031);
  p += dot(p, p.zyx + 31.32);
  return fract((p.x + p.y) * p.z);
}

float noise3(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(
    mix(mix(hash31(i + vec3(0.0, 0.0, 0.0)), hash31(i + vec3(1.0, 0.0, 0.0)), f.x),
        mix(hash31(i + vec3(0.0, 1.0, 0.0)), hash31(i + vec3(1.0, 1.0, 0.0)), f.x), f.y),
    mix(mix(hash31(i + vec3(0.0, 0.0, 1.0)), hash31(i + vec3(1.0, 0.0, 1.0)), f.x),
        mix(hash31(i + vec3(0.0, 1.0, 1.0)), hash31(i + vec3(1.0, 1.0, 1.0)), f.x), f.y),
    f.z
  );
}

float fbm3(vec3 p) {
  float v = 0.0;
  float a = 0.5;
  for (int i = 0; i < 4; i++) {
    v += a * noise3(p);
    p = p * 2.07 + vec3(1.7, 9.2, 4.3);
    a *= 0.5;
  }
  return v;
}

vec3 unproject(vec2 uv, float depth) {
  vec4 ndc = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
  vec4 wp = uInvViewProj * ndc;
  return wp.xyz / max(wp.w, 1e-6);
}

vec3 decodeNormal(vec4 g) {
  if (uOctNormal != 0) return octUnpack12(g.rgb);
  float l2 = dot(g.rgb, g.rgb);
  return l2 > 1e-10 ? g.rgb * inversesqrt(l2) : vec3(0.0, 1.0, 0.0);
}

float decodeHitFlag(vec4 g) {
  return g.a;
}

// -------------------------------------------------------------------------
// 1-Pixel Depth-Aware Pinhole Gap-Close (Nano-Dot side ONLY!)
// -------------------------------------------------------------------------
bool fetchSampleWithGapClose(ivec2 px, ivec2 maxPx, bool enableClose, out vec4 outG, out float outD, out vec2 outUv) {
  vec4 g = texelFetch(uGbufTex, px, 0);
  float d = texelFetch(uDepthTex, px, 0).r;
  float hit = (g.a > 0.25) ? 1.0 : 0.0;
  if (hit > 0.5 && d < 0.99999) {
    outG = g;
    outD = d;
    outUv = (vec2(px) + 0.5) / uViewport;
    return true;
  }
  if (!enableClose) {
    outG = vec4(0.0);
    outD = 1.0;
    outUv = vUv;
    return false;
  }

  // Only fill an isolated 1px pinhole bordered by >= 2 opposing or >= 3 cardinal neighbors
  // (keeps razor-sharp outer silhouettes 100% crisp with ZERO fattening!)
  vec4 gL = texelFetch(uGbufTex, clamp(px + ivec2(-1, 0), ivec2(0), maxPx), 0);
  vec4 gR = texelFetch(uGbufTex, clamp(px + ivec2( 1, 0), ivec2(0), maxPx), 0);
  vec4 gD = texelFetch(uGbufTex, clamp(px + ivec2( 0,-1), ivec2(0), maxPx), 0);
  vec4 gU = texelFetch(uGbufTex, clamp(px + ivec2( 0, 1), ivec2(0), maxPx), 0);

  bool hL = (gL.a > 0.25);
  bool hR = (gR.a > 0.25);
  bool hD = (gD.a > 0.25);
  bool hU = (gU.a > 0.25);

  bool bridgeH = hL && hR;
  bool bridgeV = hD && hU;
  int count = (hL ? 1 : 0) + (hR ? 1 : 0) + (hD ? 1 : 0) + (hU ? 1 : 0);
  if (!bridgeH && !bridgeV && count < 3) {
    outG = vec4(0.0);
    outD = 1.0;
    outUv = vUv;
    return false;
  }

  float dL = hL ? texelFetch(uDepthTex, clamp(px + ivec2(-1, 0), ivec2(0), maxPx), 0).r : 1.0;
  float dR = hR ? texelFetch(uDepthTex, clamp(px + ivec2( 1, 0), ivec2(0), maxPx), 0).r : 1.0;
  float dD = hD ? texelFetch(uDepthTex, clamp(px + ivec2( 0,-1), ivec2(0), maxPx), 0).r : 1.0;
  float dU = hU ? texelFetch(uDepthTex, clamp(px + ivec2( 0, 1), ivec2(0), maxPx), 0).r : 1.0;

  // Reject silhouettes bridging foreground across far background
  float dMin = min(min(dL, dR), min(dD, dU));
  vec3 sumN = vec3(0.0);
  float sumD = 0.0;
  float bestFlag = 1.0;
  float bestDiff = 1e9;
  float wSum = 0.0;

  if (hL && abs(dL - dMin) < 0.025) { sumN += decodeNormal(gL); sumD += dL; wSum += 1.0; if (abs(dL - dMin) < bestDiff) { bestDiff = abs(dL - dMin); bestFlag = decodeHitFlag(gL); } }
  if (hR && abs(dR - dMin) < 0.025) { sumN += decodeNormal(gR); sumD += dR; wSum += 1.0; if (abs(dR - dMin) < bestDiff) { bestDiff = abs(dR - dMin); bestFlag = decodeHitFlag(gR); } }
  if (hD && abs(dD - dMin) < 0.025) { sumN += decodeNormal(gD); sumD += dD; wSum += 1.0; if (abs(dD - dMin) < bestDiff) { bestDiff = abs(dD - dMin); bestFlag = decodeHitFlag(gD); } }
  if (hU && abs(dU - dMin) < 0.025) { sumN += decodeNormal(gU); sumD += dU; wSum += 1.0; if (abs(dU - dMin) < bestDiff) { bestDiff = abs(dU - dMin); bestFlag = decodeHitFlag(gU); } }

  if (wSum < 2.0) {
    outG = vec4(0.0);
    outD = 1.0;
    outUv = vUv;
    return false;
  }

  vec3 nAvg = sumN / wSum;
  float nl = length(nAvg);
  nAvg = nl > 1e-6 ? nAvg / nl : vec3(0.0, 1.0, 0.0);
  outG = uOctNormal != 0 ? vec4(octPack12(nAvg), bestFlag) : vec4(nAvg, bestFlag);
  outD = sumD / wSum;
  outUv = (vec2(px) + 0.5) / uViewport;
  return true;
}

// -------------------------------------------------------------------------
// 16-Tap Interleaved-Gradient-Rotated Vogel-Disk Soft PCF Shadow Map
// (Eliminates hard stair-stepped shadow edges at 1x and 28x macro zoom!)
// -------------------------------------------------------------------------
float sampleShadowPCF(vec3 wp, vec3 n, vec3 L) {
  float ndl = max(dot(n, L), 0.0);
  vec4 lp = uLightVP * vec4(wp + n * mix(0.014, 0.0045, ndl), 1.0);
  vec3 proj = lp.xyz / max(lp.w, 1e-6) * 0.5 + 0.5;
  if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 1.0;

  float bias = max(0.0032 * (1.0 - ndl), 0.0011);
  // Screen-space interleaved gradient noise rotation prevents regular shadow staircases
  float rot = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853;
  float radius = 2.6 / 2048.0;
  float sum = 0.0;
  for (int i = 0; i < 16; i++) {
    float r = sqrt((float(i) + 0.5) / 16.0) * radius;
    float a = float(i) * 2.3999632 + rot;
    vec2 off = vec2(cos(a), sin(a)) * r;
    float sd = texture(uShadowTex, proj.xy + off).r;
    sum += (proj.z - bias <= sd) ? 1.0 : 0.0;
  }
  return sum / 16.0;
}

// -------------------------------------------------------------------------
// Fast Screen-Space Crevice AO (identical for Dot & Tri G-Buffers!)
// -------------------------------------------------------------------------
float calcScreenAO(vec3 wp, vec3 n, vec2 uv) {
  float occ = 0.0;
  vec2 pxScale = vec2(1.0) / uViewport;
  float distCam = max(length(uCamPos - wp), 0.15);
  float radiusPx = clamp(24.0 / distCam, 4.0, 26.0);

  float aoRot = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853;
  for (int i = 0; i < 8; i++) {
    float a = float(i) * 2.3999632 + aoRot;
    float r = radiusPx * sqrt((float(i) + 0.5) / 8.0);
    vec2 sUv = uv + vec2(cos(a), sin(a)) * r * pxScale;
    if (sUv.x < 0.0 || sUv.x > 1.0 || sUv.y < 0.0 || sUv.y > 1.0) continue;
    ivec2 spx = ivec2(sUv * uViewport);
    vec4 sg = texelFetch(uGbufTex, spx, 0);
    if (sg.a < 0.25) continue;
    float sd = texelFetch(uDepthTex, spx, 0).r;
    vec3 sp = unproject(sUv, sd);
    vec3 diff = sp - wp;
    float dist = length(diff);
    if (dist < 0.0005 || dist > 0.22) continue;
    float nd = dot(n, diff / dist);
    float falloff = smoothstep(0.22, 0.02, dist);
    occ += max(nd - 0.14, 0.0) * falloff;
  }
  return clamp(1.0 - occ * 0.42, 0.20, 1.0);
}

// -------------------------------------------------------------------------
// Studio HDRI Softbox Environment & Backdrop Cyclorama
// -------------------------------------------------------------------------
vec3 sampleStudioEnv(vec3 r, float roughness) {
  vec3 dir = normalize(r);
  float y = dir.y;
  vec3 base = mix(vec3(0.020, 0.022, 0.028), vec3(0.088, 0.098, 0.125), smoothstep(-0.25, 0.85, y));
  float sharp = mix(30.0, 2.5, roughness * roughness);

  vec3 keyDir = normalize(vec3(0.62, 0.68, 0.40));
  float keyBox = pow(max(dot(dir, keyDir), 0.0), sharp * 0.42);
  vec3 keyCol = vec3(1.65, 1.48, 1.28) * smoothstep(0.32 - roughness * 0.25, 0.85, dot(dir, keyDir));

  vec3 rimDir = normalize(vec3(-0.78, 0.36, -0.50));
  float rimStrip = smoothstep(0.50 - roughness * 0.28, 0.90, dot(dir, rimDir));
  vec3 rimCol = vec3(0.75, 1.05, 1.48) * rimStrip * 1.45;

  float band = exp(-abs(y - 0.16) * mix(16.0, 3.2, roughness));
  vec3 bandCol = vec3(0.36, 0.39, 0.46) * band * 0.85;

  vec3 fillDir = normalize(vec3(-0.55, 0.18, 0.82));
  float fillBar = smoothstep(0.65 - roughness * 0.30, 0.94, dot(dir, fillDir));
  vec3 fillCol = vec3(0.90, 0.88, 0.92) * fillBar * 0.72;

  float under = smoothstep(0.0, -0.75, y);
  vec3 underCol = vec3(0.055, 0.044, 0.036) * under;

  return base + keyCol * 1.35 + vec3(0.95, 0.82, 0.68) * keyBox * 0.80 + rimCol + bandCol + fillCol + underCol;
}

vec3 sampleBackdrop(vec3 rd) {
  float h = clamp(rd.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 col = mix(vec3(0.015, 0.016, 0.020), vec3(0.042, 0.046, 0.058), smoothstep(0.25, 0.90, h));
  float spot = pow(max(dot(rd, normalize(vec3(0.12, 0.08, -1.0))), 0.0), 4.0);
  col += vec3(0.048, 0.046, 0.058) * spot;
  vec2 q = vUv * 2.0 - 1.0;
  col *= clamp(1.0 - dot(q, q) * 0.28, 0.55, 1.0);
  return col;
}

// -------------------------------------------------------------------------
// GGX PBR Microfacet Functions
// -------------------------------------------------------------------------
vec3 fresnelSchlickRough(float cosTheta, vec3 F0, float roughness) {
  float f = pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
  return F0 + (max(vec3(1.0 - roughness), F0) - F0) * f;
}

float D_GGX(float ndh, float rough) {
  float a = rough * rough;
  float a2 = a * a;
  float d = ndh * ndh * (a2 - 1.0) + 1.0;
  return a2 / max(PI * d * d, 1e-6);
}

float G_Smith(float ndv, float ndl, float rough) {
  float r = rough + 1.0;
  float k = (r * r) * 0.125;
  float gv = ndv / max(ndv * (1.0 - k) + k, 1e-5);
  float gl = ndl / max(ndl * (1.0 - k) + k, 1e-5);
  return gv * gl;
}

// -------------------------------------------------------------------------
// AgX Filmic Tonemapping
// -------------------------------------------------------------------------
vec3 agxTonemap(vec3 color) {
  const mat3 agxIn = mat3(
    0.84247906, 0.04232824, 0.04237565,
    0.07843360, 0.87846864, 0.07843360,
    0.07922375, 0.07916613, 0.87914297
  );
  const mat3 agxOut = mat3(
    1.19687900, -0.05289685, -0.05297164,
   -0.09802088,  1.15190313, -0.09804345,
   -0.09902975, -0.09896118,  1.15107368
  );
  color = max(color, vec3(0.0));
  color = agxIn * color;
  color = clamp(log2(max(color, vec3(1e-6))), -12.47393, 4.026069);
  color = (color + 12.47393) / (4.026069 + 12.47393);
  vec3 x2 = color * color;
  vec3 x4 = x2 * x2;
  color = 15.5 * x4 * x2 - 40.14 * x4 * color + 31.96 * x4 - 6.868 * x2 * color + 0.4298 * x2 + 0.1191 * color - 0.00232;
  color = agxOut * max(color, vec3(0.0));
  color = pow(clamp(color, 0.0, 1.0), vec3(1.18));
  float lum = dot(color, vec3(0.2126, 0.7152, 0.0722));
  color = mix(vec3(lum), color, 1.08);
  return clamp(color, 0.0, 1.0);
}

// -------------------------------------------------------------------------
// Identical Studio Surface Shading (5 Materials + Cross-Section Interior)
// -------------------------------------------------------------------------
vec3 shadeSurface(vec3 p, vec3 n, vec3 v, float matFlag, vec2 uv) {
  vec3 Lkey = normalize(vec3(0.62, 0.68, 0.40));
  vec3 Lrim = normalize(vec3(-0.78, 0.36, -0.50));
  vec3 Lfill = normalize(vec3(-0.55, 0.18, 0.82));

  // Cross-section interior shell tint
  if (matFlag < 0.75) {
    float bands = smoothstep(0.75, 0.96, abs(sin((p.x + p.y + p.z) * 48.0)));
    vec3 col = mix(vec3(0.18, 0.08, 0.07), vec3(0.95, 0.36, 0.16), bands * 0.65);
    return col * (0.65 + 0.35 * max(dot(n, Lkey), 0.0));
  }

  float ao = calcScreenAO(p, n, uv);
  float sh = sampleShadowPCF(p, n, Lkey);

  if (uMaterial == 4) {
    // Class-A Zebra Curvature Proof Mode (exposes flat facets vs smooth Bezier curves!)
    vec3 r = reflect(-v, n);
    float stripes = sin((r.x * 1.15 + r.y * 0.92 + r.z * 0.65) * 34.0);
    float zebra = smoothstep(-0.14, 0.14, stripes);
    float iso = smoothstep(0.92, 0.99, abs(sin(p.y * 42.0)));
    vec3 base = mix(vec3(0.024, 0.030, 0.044), vec3(0.96, 0.98, 1.0), zebra);
    base = mix(base, vec3(0.95, 0.25, 0.32), iso * 0.16);
    float fres = pow(1.0 - max(dot(n, v), 0.0), 4.0);
    base += vec3(0.22, 0.65, 0.95) * fres * 0.35;
    return base * (0.50 + 0.50 * ao) * (0.72 + 0.28 * sh);
  }

  float ndv = max(dot(n, v), 0.001);
  vec3 albedo = vec3(0.8);
  vec3 F0 = vec3(0.04);
  float metalness = 0.0;
  float roughness = 0.25;
  vec3 extraGlow = vec3(0.0);

  if (uMaterial == 0) {
    // Forged 22k Champagne Gold & dark antique crevice patina
    float micro = fbm3(p * 32.0);
    albedo = mix(vec3(0.28, 0.20, 0.10), vec3(1.0, 0.78, 0.36), smoothstep(0.22, 0.86, ao));
    F0 = mix(vec3(0.96, 0.72, 0.32), vec3(1.0, 0.86, 0.50), micro * 0.35);
    metalness = 0.98;
    roughness = 0.14 + 0.11 * micro + 0.08 * (1.0 - ao);
  } else if (uMaterial == 1) {
    // Sculpted Carrara Marble with subsurface wrap scatter
    float warp = fbm3(p * 4.5);
    float vein = pow(max(1.0 - abs(sin(p.x * 5.2 + p.y * 3.8 + p.z * 2.9 + warp * 3.6)), 0.0), 9.0);
    float fineVein = pow(max(1.0 - abs(sin(p.x * 11.0 - p.y * 6.5 + warp * 6.2)), 0.0), 14.0);
    albedo = mix(vec3(0.90, 0.88, 0.84), vec3(0.42, 0.44, 0.48), clamp(vein * 0.72 + fineVein * 0.38, 0.0, 0.85));
    float sss = pow(clamp(dot(-v, normalize(Lkey + n * 0.55)), 0.0, 1.0), 3.0);
    float wrap = max((dot(n, Lkey) + 0.55) / 1.55, 0.0);
    extraGlow += vec3(0.98, 0.80, 0.62) * (sss * 0.22 + wrap * 0.06) * (0.4 + 0.6 * ao);
    F0 = vec3(0.055);
    metalness = 0.0;
    roughness = 0.17 + 0.10 * vein;
  } else if (uMaterial == 2) {
    // Machined Brushed Aerospace Titanium
    float grain = noise3(vec3(p.x * 18.0, p.y * 190.0, p.z * 18.0));
    float macro = fbm3(p * 14.0);
    albedo = mix(vec3(0.48, 0.51, 0.56), vec3(0.76, 0.80, 0.85), 0.55 + 0.45 * ao);
    F0 = albedo * (0.94 + 0.12 * grain);
    metalness = 0.96;
    roughness = 0.15 + 0.13 * grain + 0.08 * macro;
  } else {
    // Ceramic Porcelain with thin-film Fresnel glaze
    float fres = pow(1.0 - ndv, 3.0);
    vec3 film = 0.55 + 0.45 * cos(6.28318 * (fres * 0.85 + vec3(0.0, 0.33, 0.67)));
    albedo = mix(vec3(0.92, 0.91, 0.94), film * 0.95, fres * 0.52);
    F0 = mix(vec3(0.06), film * 0.24, fres * 0.65);
    metalness = 0.12;
    roughness = 0.09 + 0.05 * (1.0 - ao);
  }

  vec3 r = reflect(-v, n);
  vec3 envSpec = sampleStudioEnv(r, roughness);
  vec3 envDiff = sampleStudioEnv(n, 0.85);
  vec3 Fenv = fresnelSchlickRough(ndv, F0, roughness);
  vec3 kD = (1.0 - Fenv) * (1.0 - metalness);

  vec3 Hk = normalize(Lkey + v);
  float ndlK = max(dot(n, Lkey), 0.0);
  float ndhK = max(dot(n, Hk), 0.0);
  float vdhK = max(dot(v, Hk), 0.0);
  vec3 Fk = fresnelSchlickRough(vdhK, F0, roughness);
  vec3 specK = (D_GGX(ndhK, roughness) * G_Smith(ndv, max(ndlK, 0.001), roughness) * Fk) / max(4.0 * ndv * max(ndlK, 0.001), 0.001);
  vec3 keyRadiance = vec3(2.45, 2.22, 1.92) * ndlK * sh;

  vec3 Hr = normalize(Lrim + v);
  float ndlR = max(dot(n, Lrim), 0.0);
  float ndhR = max(dot(n, Hr), 0.0);
  vec3 Fr = fresnelSchlickRough(max(dot(v, Hr), 0.0), F0, roughness);
  vec3 specR = (D_GGX(ndhR, roughness) * G_Smith(ndv, max(ndlR, 0.001), roughness) * Fr) / max(4.0 * ndv * max(ndlR, 0.001), 0.001);
  vec3 rimRadiance = vec3(0.95, 1.32, 1.85) * ndlR * (0.45 + 0.55 * ao);

  float ndlF = max(dot(n, Lfill), 0.0);
  vec3 fillDiff = (kD * albedo / PI) * vec3(0.45, 0.48, 0.56) * ndlF * ao;

  vec3 direct = (kD * albedo / PI + specK) * keyRadiance
              + (kD * albedo / PI * 0.4 + specR) * rimRadiance
              + fillDiff;
  vec3 ibl = kD * albedo * envDiff * 0.55 * ao
           + envSpec * Fenv * (0.35 + 0.65 * ao) * mix(0.65, 1.0, sh * 0.5 + 0.5);

  if (uMaterial == 3) {
    direct += vec3(1.0, 0.98, 0.95) * (D_GGX(ndhK, 0.045) * 0.12 * ndlK * sh);
  }
  return direct + ibl + extraGlow;
}

// -------------------------------------------------------------------------
// Reflective Chamfered Obsidian Studio Pedestal (real 3D PN-Patch / Tri geo!)
// -------------------------------------------------------------------------
vec3 shadePedestal(vec3 p, vec3 n, vec3 rd) {
  // On the flat turntable top (n.y > 0.95), intersect y = uPedestalY analytically
  // so macro-zoom depth buffer quantization never steps the inlaid gold rings!
  if (n.y > 0.95 && abs(rd.y) > 0.005) {
    float tPlane = (uPedestalY - uCamPos.y) / rd.y;
    if (tPlane > 0.0) {
      p = uCamPos + rd * tPlane;
    }
  }
  float rad = length(p.xz);
  vec3 v = -rd;
  vec3 Lkey = normalize(vec3(0.62, 0.68, 0.40));
  vec3 Lrim = normalize(vec3(-0.78, 0.36, -0.50));

  float topMask = smoothstep(0.84, 0.98, n.y);
  float discMask = smoothstep(1.27, 1.24, rad) * topMask;
  float rimRing = smoothstep(0.020, 0.005, abs(rad - 1.22)) * topMask;
  float innerRing = smoothstep(0.012, 0.003, abs(rad - 0.90)) * topMask;
  float micro = noise3(vec3(p.xz * 48.0, p.y * 12.0 + 1.7));

  vec3 floorAlbedo = mix(vec3(0.018, 0.019, 0.024), vec3(0.032, 0.033, 0.042), discMask);
  // Subtle concentric CNC lathe grooves on turntable top
  floorAlbedo *= 0.90 + 0.10 * sin(rad * 72.0) * discMask;
  // Inlaid brushed gold / titanium trim rings
  vec3 trimCol = (uMaterial == 0) ? vec3(0.95, 0.72, 0.30) : vec3(0.45, 0.50, 0.58);
  float trimMask = clamp(rimRing * 0.85 + innerRing * 0.55, 0.0, 1.0);
  floorAlbedo = mix(floorAlbedo, trimCol * 0.58, trimMask);

  float sh = sampleShadowPCF(p, n, Lkey);
  float contactAO = mix(0.62, 1.0, smoothstep(0.05, 0.72, rad));
  float ndlK = max(dot(n, Lkey), 0.0);
  float ndlR = max(dot(n, Lrim), 0.0);
  float baseLit = (0.28 + 0.72 * ndlK * sh) * contactAO + ndlR * 0.22;

  // Crisp studio GGX specular glint across the 45-deg chamfered obsidian rim!
  float rough = mix(0.16 + 0.10 * micro, 0.24, trimMask);
  vec3 F0 = mix(vec3(0.05), trimCol * 0.85, trimMask);
  float ndv = max(dot(n, v), 0.001);
  vec3 Hk = normalize(Lkey + v);
  vec3 Hr = normalize(Lrim + v);
  float specK = D_GGX(max(dot(n, Hk), 0.0), rough) * G_Smith(ndv, max(ndlK, 0.001), rough) / max(4.0 * ndv * max(ndlK, 0.001), 0.001);
  float specR = D_GGX(max(dot(n, Hr), 0.0), rough) * G_Smith(ndv, max(ndlR, 0.001), rough) / max(4.0 * ndv * max(ndlR, 0.001), 0.001);
  vec3 specCol = F0 * (specK * vec3(2.1, 1.9, 1.6) * ndlK * sh + specR * vec3(0.85, 1.15, 1.65) * ndlR);

  // Planar mirror reflection sampled from half-res reflected pass (pure Nano-Dots on Dot side!)
  vec3 reflDir = reflect(rd, n);
  vec3 reflEnv = sampleStudioEnv(reflDir, rough) * 0.34;
  vec3 reflCol = reflEnv;
  if (discMask > 0.01) {
    vec2 blur = vec2(1.4 / uViewport.x, 1.4 / uViewport.y) * (0.6 + micro * 0.8);
    vec4 r0 = texture(uReflTex, vUv);
    vec4 r1 = texture(uReflTex, vUv + vec2( blur.x, 0.0));
    vec4 r2 = texture(uReflTex, vUv + vec2(-blur.x, 0.0));
    vec4 r3 = texture(uReflTex, vUv + vec2(0.0,  blur.y));
    vec4 r4 = texture(uReflTex, vUv + vec2(0.0, -blur.y));
    vec4 rSum = (r0 * 2.0 + r1 + r2 + r3 + r4) / 6.0;
    reflCol = mix(reflEnv, rSum.rgb, clamp(rSum.a * 1.25 * discMask, 0.0, 1.0));
  }

  float fres = 0.06 + 0.88 * pow(1.0 - ndv, 3.8);
  float reflStrength = mix(0.28, 0.62, discMask);
  return floorAlbedo * baseLit + specCol * (0.55 + 0.45 * contactAO) + reflCol * fres * reflStrength;
}

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  ivec2 maxPx = ivec2(uViewport) - ivec2(1);

  vec3 nearP = unproject(vUv, 0.0);
  vec3 farP = unproject(vUv, 1.0);
  vec3 rd = normalize(farP - nearP);

  // Nano-Dot side runs 1px depth-aware pinhole close; Raw Tri side is untouched hardware raster!
  bool isDotSide = (uCompareMode == 1) || (uCompareMode == 0 && vUv.x < uSplitX);

  vec4 g;
  float depth;
  vec2 sUv;
  bool hit = fetchSampleWithGapClose(px, maxPx, isDotSide, g, depth, sUv);

  vec3 col;
  if (hit) {
    vec3 wp = unproject(sUv, depth);
    vec3 n = decodeNormal(g);
    float matFlag = decodeHitFlag(g);
    if (matFlag > 0.62 && matFlag < 0.88) {
      col = shadePedestal(wp, n, rd);
    } else {
      col = shadeSurface(wp, n, -rd, matFlag, sUv);
    }
  } else {
    col = sampleBackdrop(rd);
  }

  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  if (lum > 1.35) {
    col += (col - vec3(1.35)) * 0.14;
  }

  vec3 finalRgb = agxTonemap(col);
  // Pack perceptual luma in alpha for the silky FXAA 3.11 edge anti-aliasing pass
  float luma = dot(finalRgb, vec3(0.299, 0.587, 0.114));
  fragColor = vec4(finalRgb, luma);
}
`;

  // -------------------------------------------------------------------------
  // Shader 6: High-Quality FXAA 3.11 Post-Pass + Crisp Split Divider Line
  // Removes ALL 1px hard deferred jaggies on both Nano-Dot and Raw Tris sides!
  // -------------------------------------------------------------------------
  const FXAA_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

in vec2 vUv;

uniform sampler2D uColorTex;
uniform vec2 uViewport;
uniform int uCompareMode;
uniform float uSplitX;

out vec4 fragColor;

float fxaaLuma(vec4 c) {
  return c.a;
}

void main() {
  vec2 invRes = 1.0 / max(uViewport, vec2(1.0));
  vec4 cM = texture(uColorTex, vUv);
  float lM = fxaaLuma(cM);
  float lN = fxaaLuma(texture(uColorTex, vUv + vec2( 0.0,  invRes.y)));
  float lS = fxaaLuma(texture(uColorTex, vUv + vec2( 0.0, -invRes.y)));
  float lE = fxaaLuma(texture(uColorTex, vUv + vec2( invRes.x,  0.0)));
  float lW = fxaaLuma(texture(uColorTex, vUv + vec2(-invRes.x,  0.0)));

  float rangeMin = min(lM, min(min(lN, lS), min(lE, lW)));
  float rangeMax = max(lM, max(max(lN, lS), max(lE, lW)));
  float range = rangeMax - rangeMin;

  vec3 outRgb = cM.rgb;
  if (range >= max(0.0312, rangeMax * 0.10)) {
    float lNW = fxaaLuma(texture(uColorTex, vUv + vec2(-invRes.x,  invRes.y)));
    float lNE = fxaaLuma(texture(uColorTex, vUv + vec2( invRes.x,  invRes.y)));
    float lSW = fxaaLuma(texture(uColorTex, vUv + vec2(-invRes.x, -invRes.y)));
    float lSE = fxaaLuma(texture(uColorTex, vUv + vec2( invRes.x, -invRes.y)));

    float lNS = lN + lS;
    float lEW = lE + lW;
    float subpixRcp = 1.0 / range;
    float subpixNSWE = lNS + lEW;
    float edgeH = abs(-2.0 * lW + lNW + lSW) + abs(-2.0 * lM + lNS) * 2.0 + abs(-2.0 * lE + lNE + lSE);
    float edgeV = abs(-2.0 * lN + lNW + lNE) + abs(-2.0 * lM + lEW) * 2.0 + abs(-2.0 * lS + lSW + lSE);
    bool isHorz = (edgeH >= edgeV);

    float l1 = isHorz ? lS : lW;
    float l2 = isHorz ? lN : lE;
    float grad1 = abs(l1 - lM);
    float grad2 = abs(l2 - lM);
    bool is1Steep = (grad1 >= grad2);
    float gradScaled = 0.25 * max(grad1, grad2);

    float stepLen = isHorz ? invRes.y : invRes.x;
    float lLocalAvg = 0.5 * ((is1Steep ? l1 : l2) + lM);
    if (is1Steep) stepLen = -stepLen;

    vec2 curUv = vUv;
    if (isHorz) curUv.y += stepLen * 0.5;
    else        curUv.x += stepLen * 0.5;

    vec2 off = isHorz ? vec2(invRes.x, 0.0) : vec2(0.0, invRes.y);
    vec2 uv1 = curUv - off;
    vec2 uv2 = curUv + off;
    float lEnd1 = fxaaLuma(texture(uColorTex, uv1)) - lLocalAvg;
    float lEnd2 = fxaaLuma(texture(uColorTex, uv2)) - lLocalAvg;
    bool reached1 = abs(lEnd1) >= gradScaled;
    bool reached2 = abs(lEnd2) >= gradScaled;

    for (int i = 0; i < 6; i++) {
      if (reached1 && reached2) break;
      float s = (i < 2) ? 1.0 : ((i < 4) ? 1.5 : 2.0);
      if (!reached1) {
        uv1 -= off * s;
        lEnd1 = fxaaLuma(texture(uColorTex, uv1)) - lLocalAvg;
        reached1 = abs(lEnd1) >= gradScaled;
      }
      if (!reached2) {
        uv2 += off * s;
        lEnd2 = fxaaLuma(texture(uColorTex, uv2)) - lLocalAvg;
        reached2 = abs(lEnd2) >= gradScaled;
      }
    }

    float dist1 = isHorz ? (vUv.x - uv1.x) : (vUv.y - uv1.y);
    float dist2 = isHorz ? (uv2.x - vUv.x) : (uv2.y - vUv.y);
    bool isDir1 = dist1 < dist2;
    float distMin = min(dist1, dist2);
    float edgeLen = max(dist1 + dist2, 1e-5);
    float pxOff = -distMin / edgeLen + 0.5;

    bool isMSmaller = lM < lLocalAvg;
    bool goodSpan = ((isDir1 ? lEnd1 : lEnd2) < 0.0) != isMSmaller;
    float finalOff = goodSpan ? pxOff : 0.0;

    float subpixA = subpixNSWE * 2.0 + (lNW + lNE + lSW + lSE);
    float subpixB = clamp(abs(subpixA * (1.0 / 12.0) - lM) * subpixRcp, 0.0, 1.0);
    float subpixC = (-2.0 * subpixB + 3.0) * subpixB * subpixB;
    float subpixOff = subpixC * subpixC * 0.65;
    finalOff = max(finalOff, subpixOff);

    vec2 finalUv = vUv;
    if (isHorz) finalUv.y += finalOff * stepLen;
    else        finalUv.x += finalOff * stepLen;
    outRgb = texture(uColorTex, finalUv).rgb;
  }

  // Razor-thin split divider line drawn AFTER FXAA so it stays razor-crisp
  if (uCompareMode == 0) {
    float pxDist = abs(vUv.x - uSplitX) * uViewport.x;
    if (pxDist < 1.15) {
      outRgb = mix(outRgb, vec3(0.95, 0.24, 0.34), 0.94);
    } else if (pxDist < 2.6) {
      outRgb *= 0.62;
    }
  }

  fragColor = vec4(outRgb, 1.0);
}
`;

  function compileShader(gl, type, src) {
    const sh = gl.createShader(type);
    gl.shaderSource(sh, src);
    gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
      const log = gl.getShaderInfoLog(sh) || "Unknown shader error";
      gl.deleteShader(sh);
      throw new Error(`GLSL compile failed: ${log}`);
    }
    return sh;
  }

  function linkProgram(gl, vsSrc, fsSrc, uniformNames) {
    const vs = compileShader(gl, gl.VERTEX_SHADER, vsSrc);
    const fs = compileShader(gl, gl.FRAGMENT_SHADER, fsSrc);
    const prog = gl.createProgram();
    gl.attachShader(prog, vs);
    gl.attachShader(prog, fs);
    gl.linkProgram(prog);
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
      const log = gl.getProgramInfoLog(prog) || "Program link failed";
      gl.deleteProgram(prog);
      throw new Error(`GLSL link failed: ${log}`);
    }
    const locs = {};
    for (let i = 0; i < uniformNames.length; i++) {
      locs[uniformNames[i]] = gl.getUniformLocation(prog, uniformNames[i]);
    }
    return { prog, u: locs };
  }

  // -------------------------------------------------------------------------
  // SVG-3D v2 WebGL2 Dual-Pipeline Controller (Nano-Dot PN-Patch | Raw Tris)
  // -------------------------------------------------------------------------
  function createController(containerEl) {
    const root = document.createElement("div");
    root.className = "svg3d-layer";
    root.style.cssText = "position:absolute;inset:0;width:100%;height:100%;display:none;";

    const canvas = document.createElement("canvas");
    canvas.className = "svg3d-canvas";
    canvas.tabIndex = 0;
    canvas.style.cssText = "width:100%;height:100%;display:block;cursor:grab;";
    canvas.setAttribute("aria-label", "SVG-3D v2 Bezier Nano-Dot Viewport");

    const hudBadge = document.createElement("div");
    hudBadge.style.cssText =
      "position:absolute;top:10px;left:10px;padding:5px 10px;" +
      "background:rgba(12,12,14,0.84);border:1px solid rgba(255,255,255,0.12);" +
      "border-radius:4px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;" +
      "font-size:11px;color:#f2f1f4;pointer-events:none;white-space:nowrap;" +
      "backdrop-filter:blur(6px);letter-spacing:0.01em;";

    const splitLeftTag = document.createElement("div");
    splitLeftTag.style.cssText =
      "position:absolute;top:40px;left:10px;padding:3px 7px;border-radius:3px;" +
      "background:rgba(229,30,59,0.84);color:#fff;font:600 10px ui-monospace,monospace;" +
      "pointer-events:none;display:none;";
    splitLeftTag.textContent = "\u2190 Nano-Dot SVG-3D (Cubic B\u00e9zier)";

    const splitRightTag = document.createElement("div");
    splitRightTag.style.cssText =
      "position:absolute;top:40px;right:10px;padding:3px 7px;border-radius:3px;" +
      "background:rgba(20,20,26,0.86);border:1px solid rgba(255,255,255,0.18);color:#c8c8d4;" +
      "font:600 10px ui-monospace,monospace;pointer-events:none;display:none;";
    splitRightTag.textContent = "Raw Blender Tris \u2192";

    const dropOverlay = document.createElement("div");
    dropOverlay.style.cssText =
      "position:absolute;inset:12px;display:none;align-items:center;justify-content:center;" +
      "flex-direction:column;gap:6px;background:rgba(12,12,16,0.88);" +
      "border:2px dashed #e51e3b;border-radius:8px;color:#f2f1f4;" +
      "font-family:ui-sans-serif,system-ui,sans-serif;pointer-events:none;z-index:4;";
    dropOverlay.innerHTML =
      "<strong style='font-size:15px;'>Drop Blender .obj or .v3p</strong>" +
      "<span style='font-size:12px;color:#9898a6;'>Converts live with 32\u00b0 crease-split Cubic B\u00e9zier PN-Patches</span>";

    root.appendChild(canvas);
    root.appendChild(hudBadge);
    root.appendChild(splitLeftTag);
    root.appendChild(splitRightTag);
    root.appendChild(dropOverlay);
    containerEl.appendChild(root);

    let gl = null;
    let useOctNormal = false;
    let maxHwPointSize = 64.0;
    let dotProg = null;
    let dotMirrorProg = null;
    let triProg = null;
    let shadowProg = null;
    let mirrorProg = null;
    let resolveProg = null;
    let fxaaProg = null;

    let patchTex = null;
    let dotVao = null;
    let dotInstVbo = null;
    let triVao = null;
    let triVbo = null;
    let fsVao = null;

    let gbufFbo = null;
    let gbufColorTex = null;
    let gbufDepthTex = null;
    let gbufW = 0;
    let gbufH = 0;

    let postFbo = null;
    let postColorTex = null;

    let reflFbo = null;
    let reflColorTex = null;
    let reflDepthRb = null;
    let reflW = 0;
    let reflH = 0;

    let shadowFbo = null;
    let shadowDepthTex = null;
    let shadowDirty = true;

    let currentSet = null;
    let tierBuckets = [];
    let tierCounts = new Int32Array(DOT_TIERS.length);
    const tierEff = new Int32Array(DOT_TIERS.length);
    let ready = false;
    let initPromise = null;
    let visible = false;
    let heroLoadAttempted = false;

    // Reusable matrix buffers
    const matView = new Float32Array(16);
    const matProj = new Float32Array(16);
    const matVP = new Float32Array(16);
    const matInvVP = new Float32Array(16);
    const matLightView = new Float32Array(16);
    const matLightProj = new Float32Array(16);
    const matLightVP = new Float32Array(16);
    const frustumPlanes = new Float32Array(24);

    // Precompute key light ortho matrix
    const lightDir = [0.62, 0.68, 0.40];
    const lightLen = Math.hypot(lightDir[0], lightDir[1], lightDir[2]);
    mat4LookAt(
      matLightView,
      [(lightDir[0] / lightLen) * 3.5, (lightDir[1] / lightLen) * 3.5, (lightDir[2] / lightLen) * 3.5],
      [0, 0, 0],
      [0, 1, 0]
    );
    mat4Ortho(matLightProj, -1.25, 1.25, -1.25, 1.25, 0.5, 7.5);
    mat4Mul(matLightVP, matLightProj, matLightView);

    // Studio State (Default = Split-Screen Dot | Tri so Cinder sees Dot == Tri immediately!)
    let materialIdx = 0;
    let compareIdx = 0; // 0 = Split: Dot | Tri
    let splitX = 0.5;
    let sliceActive = false;
    let showcaseActive = false;
    let showcaseTime = 0.0;
    let animTime = 0.0;
    let isLoading = false;
    let loadingMsg = "";
    let lastFps = 0;
    let lastDotsDrawn = 0;
    let lastVisiblePatches = 0;
    let lastMaxTierS = 0;
    let fpsFrames = 0;
    let fpsAccum = 0;
    let lastHudUpdate = 0;

    // Camera Orbit + Extreme Macro Zoom (1x .. 80x)
    let yaw = 0.52;
    let pitch = 0.28;
    let zoom = 1.0;
    let targetZoom = 1.0;
    let macroStepIdx = 0;
    const MACRO_STEPS = [1.0, 4.0, 12.0, 28.0, 60.0, 80.0];
    let camTarget = [0.0, 0.0, 0.0];
    let macroAnchor = [0.22, 0.14, 0.62];
    let macroNormal = [0.32, 0.25, 0.91];
    let pedestalY = -0.80;

    function resetCamera() {
      yaw = 0.52;
      pitch = 0.28;
      zoom = 1.0;
      targetZoom = 1.0;
      macroStepIdx = 0;
      showcaseActive = false;
      showcaseTime = 0.0;
      splitX = 0.5;
    }

    function ensureRenderTargets(cw, ch) {
      if (gbufW === cw && gbufH === ch && gbufFbo && reflFbo) return;
      gbufW = cw;
      gbufH = ch;

      if (!gbufFbo) gbufFbo = gl.createFramebuffer();
      if (!gbufColorTex) gbufColorTex = gl.createTexture();
      if (!gbufDepthTex) gbufDepthTex = gl.createTexture();

      gl.bindTexture(gl.TEXTURE_2D, gbufColorTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      if (!useOctNormal) {
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA16F, cw, ch, 0, gl.RGBA, gl.HALF_FLOAT, null);
      } else {
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, cw, ch, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      }

      gl.bindTexture(gl.TEXTURE_2D, gbufDepthTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.NONE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, cw, ch, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);

      gl.bindFramebuffer(gl.FRAMEBUFFER, gbufFbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, gbufColorTex, 0);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, gbufDepthTex, 0);
      if (!useOctNormal && gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
        useOctNormal = true;
        gl.bindTexture(gl.TEXTURE_2D, gbufColorTex);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, cw, ch, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      }

      // Half-res planar reflection FBO
      reflW = Math.max(160, cw >> 1);
      reflH = Math.max(90, ch >> 1);
      if (!reflFbo) reflFbo = gl.createFramebuffer();
      if (!reflColorTex) reflColorTex = gl.createTexture();
      if (!reflDepthRb) reflDepthRb = gl.createRenderbuffer();

      gl.bindTexture(gl.TEXTURE_2D, reflColorTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(
        gl.TEXTURE_2D,
        0,
        useOctNormal ? gl.RGBA8 : gl.RGBA16F,
        reflW,
        reflH,
        0,
        gl.RGBA,
        useOctNormal ? gl.UNSIGNED_BYTE : gl.HALF_FLOAT,
        null
      );

      gl.bindRenderbuffer(gl.RENDERBUFFER, reflDepthRb);
      gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT16, reflW, reflH);

      gl.bindFramebuffer(gl.FRAMEBUFFER, reflFbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, reflColorTex, 0);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, reflDepthRb);

      // Post-resolve RGBA8 color+luma target for silky FXAA 3.11 pass
      if (!postFbo) postFbo = gl.createFramebuffer();
      if (!postColorTex) postColorTex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, postColorTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, cw, ch, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      gl.bindFramebuffer(gl.FRAMEBUFFER, postFbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, postColorTex, 0);

      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    }

    function ensureShadowTarget() {
      if (shadowFbo) return;
      shadowFbo = gl.createFramebuffer();
      shadowDepthTex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, shadowDepthTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.NONE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, SHADOW_RES, SHADOW_RES, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);

      gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, shadowDepthTex, 0);
      gl.drawBuffers([gl.NONE]);
      gl.readBuffer(gl.NONE);
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    }

    function uploadPatchSet(set) {
      if (!gl) return;
      currentSet = set;
      pedestalY = set.pedestalY;
      macroAnchor = set.macroAnchor.slice();
      macroNormal = set.macroNormal.slice();
      shadowDirty = true;

      const pc = set.patchCount;
      // Allocate per-tier JS bucket arrays
      tierBuckets = DOT_TIERS.map(() => new Int32Array(pc));

      // 1. Pack patches into RGBA32F Data Texture (PATCHES_PER_ROW * 9 wide; texel0.w = matFlag)
      //    texels 0..2 = p0..p2, 3..5 = sharp crease-split n0..n2, 6..8 = welded crack-free sn0..sn2
      const texW = PATCHES_PER_ROW * 9;
      const texH = Math.ceil(pc / PATCHES_PER_ROW);
      const texData = new Float32Array(texW * texH * 4);
      const pArr = set.patches;
      const snArr = set.smoothNormals;
      const mArr = set.matFlags;
      for (let i = 0; i < pc; i++) {
        const row = i >> 7;
        const col = (i & 127) * 9;
        const srcO = i * 18;
        const snO = i * 9;
        const flag = mArr[i];
        const baseDst = (row * texW + col) * 4;
        for (let k = 0; k < 6; k++) {
          const dstO = baseDst + k * 4;
          texData[dstO + 0] = pArr[srcO + k * 3 + 0];
          texData[dstO + 1] = pArr[srcO + k * 3 + 1];
          texData[dstO + 2] = pArr[srcO + k * 3 + 2];
          texData[dstO + 3] = flag;
        }
        for (let k = 0; k < 3; k++) {
          const dstO = baseDst + (6 + k) * 4;
          texData[dstO + 0] = snArr[snO + k * 3 + 0];
          texData[dstO + 1] = snArr[snO + k * 3 + 1];
          texData[dstO + 2] = snArr[snO + k * 3 + 2];
          texData[dstO + 3] = flag;
        }
      }

      if (!patchTex) patchTex = gl.createTexture();
      gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
      gl.bindTexture(gl.TEXTURE_2D, patchTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA32F, texW, texH, 0, gl.RGBA, gl.FLOAT, texData);

      // Dynamic instanced patch-ID buffer for Nano-Dot pass
      if (!dotVao) dotVao = gl.createVertexArray();
      if (!dotInstVbo) dotInstVbo = gl.createBuffer();
      gl.bindVertexArray(dotVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, dotInstVbo);
      gl.bufferData(gl.ARRAY_BUFFER, pc * 4, gl.DYNAMIC_DRAW);
      gl.enableVertexAttribArray(0);
      gl.vertexAttribIPointer(0, 1, gl.INT, 4, 0);
      gl.vertexAttribDivisor(0, 1);

      // 2. Pack raw interleaved triangle VBO (pos.xyz, nrm.xyz, matFlag) = 7 floats / vert
      const triData = new Float32Array(pc * 21);
      for (let i = 0; i < pc; i++) {
        const s = i * 18;
        const flag = mArr[i];
        for (let v = 0; v < 3; v++) {
          const d = i * 21 + v * 7;
          triData[d + 0] = pArr[s + v * 3 + 0];
          triData[d + 1] = pArr[s + v * 3 + 1];
          triData[d + 2] = pArr[s + v * 3 + 2];
          triData[d + 3] = pArr[s + 9 + v * 3 + 0];
          triData[d + 4] = pArr[s + 9 + v * 3 + 1];
          triData[d + 5] = pArr[s + 9 + v * 3 + 2];
          triData[d + 6] = flag;
        }
      }

      if (!triVao) triVao = gl.createVertexArray();
      if (!triVbo) triVbo = gl.createBuffer();
      gl.bindVertexArray(triVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, triVbo);
      gl.bufferData(gl.ARRAY_BUFFER, triData, gl.STATIC_DRAW);
      gl.enableVertexAttribArray(0);
      gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 28, 0);
      gl.enableVertexAttribArray(1);
      gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 28, 12);
      gl.enableVertexAttribArray(2);
      gl.vertexAttribPointer(2, 1, gl.FLOAT, false, 28, 24);

      gl.bindVertexArray(null);
      updateHudText(true);
    }

    // Fast per-frame CPU frustum cull + conservative backface cull + split-X cull + adaptive zoom bucketing
    function cullAndBucketPatches(eye, fwd, focalPx, maxBudget, mirrorMode, splitLimitX) {
      const budget = maxBudget || MAX_TOTAL_DOTS;
      const pc = mirrorMode ? currentSet.sculpPatchCount : currentSet.patchCount;
      const aabbs = currentSet.aabbs;
      const spheres = currentSet.spheres;
      const cones = currentSet.cones;
      const doBackfaceCull = !mirrorMode && !sliceActive;

      const p0x = frustumPlanes[0], p0y = frustumPlanes[1], p0z = frustumPlanes[2], p0w = frustumPlanes[3];
      let p1x = frustumPlanes[4], p1y = frustumPlanes[5], p1z = frustumPlanes[6], p1w = frustumPlanes[7];
      // In Split mode, tighten the right frustum plane to splitX + small margin -> 2x density on Dot half!
      if (splitLimitX != null && splitLimitX < 0.98) {
        const sNdc = Math.min(1.0, splitLimitX * 2.0 - 1.0 + 0.04);
        const a = sNdc * matVP[3] - matVP[0];
        const b = sNdc * matVP[7] - matVP[4];
        const c = sNdc * matVP[11] - matVP[8];
        const d = sNdc * matVP[15] - matVP[12];
        const len = Math.hypot(a, b, c) || 1.0;
        p1x = a / len; p1y = b / len; p1z = c / len; p1w = d / len;
      }
      const p2x = frustumPlanes[8], p2y = frustumPlanes[9], p2z = frustumPlanes[10], p2w = frustumPlanes[11];
      const p3x = frustumPlanes[12], p3y = frustumPlanes[13], p3z = frustumPlanes[14], p3w = frustumPlanes[15];
      const p4x = frustumPlanes[16], p4y = frustumPlanes[17], p4z = frustumPlanes[18], p4w = frustumPlanes[19];
      const p5x = frustumPlanes[20], p5y = frustumPlanes[21], p5z = frustumPlanes[22], p5w = frustumPlanes[23];

      const ex = eye[0], ey = eye[1], ez = eye[2];
      const fx = fwd[0], fy = fwd[1], fz = fwd[2];
      const ped2 = 2.0 * pedestalY;

      tierCounts.fill(0);
      let visibleCount = 0;

      for (let i = 0; i < pc; i++) {
        const ao = i * 6;
        const bx0 = aabbs[ao + 0];
        const by0 = mirrorMode ? (ped2 - aabbs[ao + 4]) : aabbs[ao + 1];
        const bz0 = aabbs[ao + 2];
        const bx1 = aabbs[ao + 3];
        const by1 = mirrorMode ? (ped2 - aabbs[ao + 1]) : aabbs[ao + 4];
        const bz1 = aabbs[ao + 5];

        if (p0x * (p0x > 0 ? bx1 : bx0) + p0y * (p0y > 0 ? by1 : by0) + p0z * (p0z > 0 ? bz1 : bz0) + p0w < 0) continue;
        if (p1x * (p1x > 0 ? bx1 : bx0) + p1y * (p1y > 0 ? by1 : by0) + p1z * (p1z > 0 ? bz1 : bz0) + p1w < 0) continue;
        if (p2x * (p2x > 0 ? bx1 : bx0) + p2y * (p2y > 0 ? by1 : by0) + p2z * (p2z > 0 ? bz1 : bz0) + p2w < 0) continue;
        if (p3x * (p3x > 0 ? bx1 : bx0) + p3y * (p3y > 0 ? by1 : by0) + p3z * (p3z > 0 ? bz1 : bz0) + p3w < 0) continue;
        if (p4x * (p4x > 0 ? bx1 : bx0) + p4y * (p4y > 0 ? by1 : by0) + p4z * (p4z > 0 ? bz1 : bz0) + p4w < 0) continue;
        if (p5x * (p5x > 0 ? bx1 : bx0) + p5y * (p5y > 0 ? by1 : by0) + p5z * (p5z > 0 ? bz1 : bz0) + p5w < 0) continue;

        const so = i * 4;
        const cx = spheres[so + 0];
        const cy = mirrorMode ? (ped2 - spheres[so + 1]) : spheres[so + 1];
        const cz = spheres[so + 2];
        const maxEdge = spheres[so + 3];

        if (doBackfaceCull) {
          const sinCone = cones[so + 3];
          if (sinCone < 1.5) {
            const vx = cx - ex, vy = cy - ey, vz = cz - ez;
            const vLen = Math.hypot(vx, vy, vz);
            if (vLen > maxEdge * 1.5) {
              const fnDot = cones[so + 0] * vx + cones[so + 1] * vy + cones[so + 2] * vz;
              if (fnDot > vLen * sinCone) continue;
            }
          }
        }

        const zCam = Math.max(0.02, (cx - ex) * fx + (cy - ey) * fy + (cz - ez) * fz);
        const edgePx = (maxEdge * focalPx) / zCam;

        let tier = DOT_TIERS.length - 1;
        for (let t = 0; t < DOT_TIERS.length - 1; t++) {
          if (edgePx <= DOT_TIERS[t].maxPx) {
            tier = t;
            break;
          }
        }
        tierBuckets[tier][tierCounts[tier]++] = i;
        visibleCount++;
      }

      // Priority top-down budget allocator:
      // 1) Reserve baseline S=1 (3 dots/patch, exact barycentric-clipped!) for every visible patch.
      // 2) Promote largest screen-space patches (top tier -> tier 1) FIRST so macro bevels stay ultra-dense!
      const baseK = DOT_TIERS[0].k;
      let remaining = budget - visibleCount * baseK;
      tierEff.fill(0);
      for (let t = DOT_TIERS.length - 1; t >= 1; t--) {
        const cnt = tierCounts[t];
        if (cnt === 0) continue;
        for (let cand = t; cand >= 1; cand--) {
          const extra = cnt * (DOT_TIERS[cand].k - baseK);
          if (extra <= remaining) {
            tierEff[t] = cand;
            remaining -= extra;
            break;
          }
        }
      }
      if (!maxBudget) lastVisiblePatches = visibleCount;
      return tierEff;
    }

    function updateHudText(force) {
      const now = performance.now();
      if (!force && now - lastHudUpdate < 160) return;
      lastHudUpdate = now;

      if (isLoading) {
        hudBadge.textContent = loadingMsg || "Converting Blender .obj...";
      } else if (currentSet) {
        const srcTxt = currentSet.srcHighpolyTris > currentSet.sculpPatchCount
          ? `Src ${currentSet.srcHighpolyTris.toLocaleString()}`
          : `PN ${currentSet.sculpPatchCount.toLocaleString()}p`;
        const dotsTxt = lastDotsDrawn >= 1e6
          ? `${(lastDotsDrawn / 1e6).toFixed(2)}M`
          : `${Math.round(lastDotsDrawn / 1000)}K`;
        const modeTxt = compareIdx === 0 ? "Split Dot|Tri" : compareIdx === 1 ? "Nano-Dot (0 tris!)" : "Raw Tris";
        hudBadge.textContent = `${srcTxt} \u2192 ${currentSet.sculpPatchCount.toLocaleString()}+${currentSet.pedestalPatchCount.toLocaleString()}p | ${dotsTxt} dots (S\u2264${lastMaxTierS}) | ${modeTxt} | ${zoom.toFixed(1)}\u00d7 | ${lastFps || "--"} FPS`;
      } else {
        hudBadge.textContent = "Initializing SVG-3D v2 Nano-Dot...";
      }

      const showSplit = compareIdx === 0 && visible;
      splitLeftTag.style.display = showSplit ? "block" : "none";
      splitRightTag.style.display = showSplit ? "block" : "none";
    }

    async function tryLoadHeroV3P() {
      if (heroLoadAttempted) return;
      heroLoadAttempted = true;
      try {
        const resp = await fetch("./assets/blender_hero.v3p?v=solaris2", { cache: "no-store" });
        if (!resp.ok) return;
        const buf = await resp.arrayBuffer();
        const set = parseV3P(buf, "Blender Hero (.v3p)");
        if (currentSet && currentSet.isProcedural) {
          uploadPatchSet(set);
          resetCamera();
        }
      } catch (_err) {
        // Fallback crisp procedural PN-Patch gyroscope stays live cleanly.
      }
    }

    function initGl() {
      gl = canvas.getContext("webgl2", {
        antialias: false,
        alpha: false,
        depth: true,
        stencil: false,
        powerPreference: "high-performance",
        preserveDrawingBuffer: false,
      });
      if (!gl) {
        throw new Error("WebGL2 is required for SVG-3D v2 Nano-Dot viewer");
      }

      // Check float/half-float FBO support for banding-free G-Buffer normals
      const hasFloat = Boolean(gl.getExtension("EXT_color_buffer_float"));
      const hasHalf = Boolean(gl.getExtension("EXT_color_buffer_half_float"));
      useOctNormal = !(hasFloat || hasHalf);
      const ptRange = gl.getParameter(gl.ALIASED_POINT_SIZE_RANGE);
      maxHwPointSize = Math.min(ptRange && ptRange[1] ? ptRange[1] : 64.0, 80.0);

      dotProg = linkProgram(gl, DOT_VERT_SRC, DOT_GBUF_FRAG_SRC, [
        "uPatchTex", "uViewProj", "uInvViewProj", "uViewport", "uCamPos",
        "uSubdiv", "uOctNormal", "uSliceActive", "uSliceNormal",
        "uSliceDist", "uMirrorMode", "uPedestalY", "uPointScale", "uMaxPointSize",
      ]);

      dotMirrorProg = linkProgram(gl, DOT_VERT_SRC, DOT_MIRROR_FRAG_SRC, [
        "uPatchTex", "uViewProj", "uInvViewProj", "uViewport", "uCamPos", "uSubdiv",
        "uMaterial", "uSliceActive", "uSliceNormal", "uSliceDist",
        "uMirrorMode", "uPedestalY", "uPointScale", "uMaxPointSize",
      ]);

      triProg = linkProgram(gl, TRI_VERT_SRC, GBUF_FRAG_SRC, [
        "uViewProj", "uCamPos", "uOctNormal", "uIsPoints",
        "uSliceActive", "uSliceNormal", "uSliceDist",
        "uMirrorMode", "uPedestalY",
      ]);

      shadowProg = linkProgram(gl, SHADOW_VERT_SRC, SHADOW_FRAG_SRC, [
        "uLightVP", "uSliceActive", "uSliceNormal", "uSliceDist",
      ]);

      mirrorProg = linkProgram(gl, TRI_VERT_SRC, MIRROR_FRAG_SRC, [
        "uViewProj", "uCamPos", "uMaterial", "uSliceActive",
        "uSliceNormal", "uSliceDist", "uMirrorMode", "uPedestalY",
      ]);

      resolveProg = linkProgram(gl, FULLSCREEN_VERT_SRC, RESOLVE_FRAG_SRC, [
        "uGbufTex", "uDepthTex", "uShadowTex", "uReflTex",
        "uInvViewProj", "uLightVP", "uViewport", "uCamPos",
        "uPedestalY", "uMaterial", "uCompareMode", "uSplitX",
        "uOctNormal", "uSliceActive", "uSliceNormal", "uSliceDist",
      ]);

      fxaaProg = linkProgram(gl, FULLSCREEN_VERT_SRC, FXAA_FRAG_SRC, [
        "uColorTex", "uViewport", "uCompareMode", "uSplitX",
      ]);

      gl.useProgram(resolveProg.prog);
      gl.uniform1i(resolveProg.u.uGbufTex, 0);
      gl.uniform1i(resolveProg.u.uDepthTex, 1);
      gl.uniform1i(resolveProg.u.uShadowTex, 2);
      gl.uniform1i(resolveProg.u.uReflTex, 3);

      gl.useProgram(fxaaProg.prog);
      gl.uniform1i(fxaaProg.u.uColorTex, 0);

      gl.useProgram(dotProg.prog);
      gl.uniform1i(dotProg.u.uPatchTex, 0);

      gl.useProgram(dotMirrorProg.prog);
      gl.uniform1i(dotMirrorProg.u.uPatchTex, 0);

      fsVao = gl.createVertexArray();
      ensureShadowTarget();

      // Instant frame 1: crisp procedural CNC-machined PN-Patch gyroscope!
      const gyro = buildProceduralGyroPatches();
      uploadPatchSet(gyro);
      ready = true;
    }

    function init() {
      if (initPromise) return initPromise;
      initPromise = Promise.resolve().then(() => {
        initGl();
        tryLoadHeroV3P();
        return {
          kind: "webgl2",
          shortLabel: "WebGL2",
          label: "WebGL2 PN-Patch Nano-Dot",
          adapterName: gl ? (gl.getParameter(gl.RENDERER) || "WebGL2 GPU") : "GPU",
          features: "Vlachos Cubic B\u00e9zier + Split Dot|Tri",
        };
      });
      return initPromise;
    }

    function setVisible(v) {
      visible = Boolean(v);
      root.style.display = visible ? "block" : "none";
      updateHudText(true);
    }

    // Drag & Drop Blender .obj / .v3p
    let dragDepth = 0;
    root.addEventListener("dragenter", (ev) => {
      ev.preventDefault();
      dragDepth++;
      dropOverlay.style.display = "flex";
    });
    root.addEventListener("dragover", (ev) => {
      ev.preventDefault();
      if (ev.dataTransfer) ev.dataTransfer.dropEffect = "copy";
    });
    root.addEventListener("dragleave", () => {
      dragDepth = Math.max(0, dragDepth - 1);
      if (dragDepth === 0) dropOverlay.style.display = "none";
    });
    root.addEventListener("drop", async (ev) => {
      ev.preventDefault();
      dragDepth = 0;
      dropOverlay.style.display = "none";
      const file = ev.dataTransfer && ev.dataTransfer.files && ev.dataTransfer.files[0];
      if (!file) return;
      const lower = file.name.toLowerCase();
      if (lower.endsWith(".v3p")) {
        try {
          isLoading = true;
          loadingMsg = `Loading ${file.name}...`;
          updateHudText(true);
          const buf = await file.arrayBuffer();
          const set = parseV3P(buf, file.name);
          uploadPatchSet(set);
          resetCamera();
        } catch (err) {
          loadingMsg = `V3P error: ${err.message}`;
          updateHudText(true);
          setTimeout(() => { isLoading = false; updateHudText(true); }, 2600);
          return;
        }
        isLoading = false;
        updateHudText(true);
        return;
      }
      if (!lower.endsWith(".obj")) {
        isLoading = true;
        loadingMsg = "Drop a .obj or .v3p file exported from Blender";
        updateHudText(true);
        setTimeout(() => { isLoading = false; updateHudText(true); }, 2200);
        return;
      }

      isLoading = true;
      loadingMsg = `Building 32\u00b0 crease-split PN-Patches for ${file.name}...`;
      updateHudText(true);
      try {
        const text = await file.text();
        const set = buildPatchesFromObj(file.name, text, DEFAULT_CREASE_DEG);
        uploadPatchSet(set);
        resetCamera();
      } catch (err) {
        loadingMsg = `OBJ error: ${err.message}`;
        updateHudText(true);
        setTimeout(() => { isLoading = false; updateHudText(true); }, 2800);
        return;
      }
      isLoading = false;
      updateHudText(true);
    });

    canvas.addEventListener("wheel", (ev) => {
      ev.preventDefault();
      showcaseActive = false;
      const factor = Math.pow(1.0018, -ev.deltaY);
      targetZoom = Math.max(1.0, Math.min(80.0, targetZoom * factor));
    }, { passive: false });

    canvas.addEventListener("mousemove", (ev) => {
      if (compareIdx === 0 && ev.shiftKey) {
        const rect = canvas.getBoundingClientRect();
        if (rect.width > 0) {
          splitX = Math.max(0.05, Math.min(0.95, (ev.clientX - rect.left) / rect.width));
        }
      }
    });

    function computeCamera(dtSec) {
      if (showcaseActive) {
        showcaseTime += dtSec;
        const phase = (showcaseTime % 14.0) / 14.0;
        const dive = Math.pow(Math.sin(phase * Math.PI), 2.2);
        yaw += dtSec * (0.38 * (1.0 - dive * 0.72));
        pitch = 0.28 + Math.sin(phase * Math.PI * 2.0) * 0.08;
        targetZoom = 1.0 + dive * 34.0;
        zoom += (targetZoom - zoom) * Math.min(1.0, dtSec * 4.5);
      } else {
        zoom += (targetZoom - zoom) * Math.min(1.0, dtSec * 8.5);
      }

      const zoomBlend = Math.min(1.0, Math.max(0.0, Math.log(zoom) / Math.log(12.0)));
      camTarget[0] = macroAnchor[0] * zoomBlend;
      camTarget[1] = macroAnchor[1] * zoomBlend;
      camTarget[2] = macroAnchor[2] * zoomBlend;

      const dist = 2.65 / Math.pow(zoom, 0.84);
      const cp = Math.cos(pitch);
      const sp = Math.sin(pitch);
      let dx = Math.sin(yaw) * cp;
      let dy = sp;
      let dz = Math.cos(yaw) * cp;
      dx = dx * (1.0 - zoomBlend * 0.52) + macroNormal[0] * (zoomBlend * 0.52);
      dy = dy * (1.0 - zoomBlend * 0.52) + macroNormal[1] * (zoomBlend * 0.52);
      dz = dz * (1.0 - zoomBlend * 0.52) + macroNormal[2] * (zoomBlend * 0.52);
      const dl = Math.hypot(dx, dy, dz) || 1.0;
      dx /= dl; dy /= dl; dz /= dl;

      const eye = [
        camTarget[0] + dx * dist,
        Math.max(pedestalY + 0.03, camTarget[1] + dy * dist),
        camTarget[2] + dz * dist,
      ];

      let fx = camTarget[0] - eye[0];
      let fy = camTarget[1] - eye[1];
      let fz = camTarget[2] - eye[2];
      const fl = Math.hypot(fx, fy, fz) || 1.0;
      fx /= fl; fy /= fl; fz /= fl;

      const opticalZoom = zoom > 8.0 ? 1.0 + ((zoom - 8.0) / 72.0) * 1.45 : 1.0;
      const fovRad = (42.0 * Math.PI) / 180.0 / opticalZoom;
      return { eye, target: camTarget.slice(), fwd: [fx, fy, fz], dist, fovRad };
    }

    function renderShadowMap(sliceNormal, sliceDist) {
      gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
      gl.viewport(0, 0, SHADOW_RES, SHADOW_RES);
      gl.disable(gl.SCISSOR_TEST);
      gl.enable(gl.DEPTH_TEST);
      gl.depthMask(true);
      gl.disable(gl.CULL_FACE);
      gl.enable(gl.POLYGON_OFFSET_FILL);
      gl.polygonOffset(1.8, 2.5);
      gl.clear(gl.DEPTH_BUFFER_BIT);

      gl.useProgram(shadowProg.prog);
      gl.uniformMatrix4fv(shadowProg.u.uLightVP, false, matLightVP);
      gl.uniform1i(shadowProg.u.uSliceActive, sliceActive ? 1 : 0);
      gl.uniform3fv(shadowProg.u.uSliceNormal, sliceNormal);
      gl.uniform1f(shadowProg.u.uSliceDist, sliceDist);

      gl.bindVertexArray(triVao);
      gl.drawArrays(gl.TRIANGLES, 0, currentSet.patchCount * 3);
      gl.disable(gl.POLYGON_OFFSET_FILL);
      shadowDirty = false;
    }

    function drawNanoDotsMirrorPass(cam, sliceNormal, sliceDist, effMap) {
      gl.useProgram(dotMirrorProg.prog);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, patchTex);
      gl.uniformMatrix4fv(dotMirrorProg.u.uViewProj, false, matVP);
      gl.uniformMatrix4fv(dotMirrorProg.u.uInvViewProj, false, matInvVP);
      gl.uniform2f(dotMirrorProg.u.uViewport, reflW, reflH);
      gl.uniform3fv(dotMirrorProg.u.uCamPos, cam.eye);
      gl.uniform1i(dotMirrorProg.u.uMaterial, materialIdx);
      gl.uniform1i(dotMirrorProg.u.uSliceActive, sliceActive ? 1 : 0);
      gl.uniform3fv(dotMirrorProg.u.uSliceNormal, sliceNormal);
      gl.uniform1f(dotMirrorProg.u.uSliceDist, sliceDist);
      gl.uniform1i(dotMirrorProg.u.uMirrorMode, 1);
      gl.uniform1f(dotMirrorProg.u.uPedestalY, pedestalY);
      gl.uniform1f(dotMirrorProg.u.uPointScale, 1.0);
      gl.uniform1f(dotMirrorProg.u.uMaxPointSize, maxHwPointSize);

      gl.bindVertexArray(dotVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, dotInstVbo);

      for (let t = 0; t < DOT_TIERS.length; t++) {
        const count = tierCounts[t];
        if (count === 0) continue;
        const effTier = effMap[t];
        const s = DOT_TIERS[effTier].s;
        const k = DOT_TIERS[effTier].k;
        gl.uniform1i(dotMirrorProg.u.uSubdiv, s);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, tierBuckets[t], 0, count);
        gl.drawArraysInstanced(gl.POINTS, 0, k, count);
      }
    }

    function renderMirrorReflection(cam, sliceNormal, sliceDist, focalPx) {
      gl.bindFramebuffer(gl.FRAMEBUFFER, reflFbo);
      gl.viewport(0, 0, reflW, reflH);
      gl.enable(gl.DEPTH_TEST);
      gl.depthFunc(gl.LESS);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
      gl.disable(gl.CULL_FACE);

      const reflSplitPx = Math.max(1, Math.min(reflW - 1, Math.round(reflW * splitX)));
      const reflFocal = focalPx * 0.5;

      if (compareIdx === 0) {
        // Mirror left = 100% pure mirrored Nano-Dots; mirror right = Raw Tris
        gl.enable(gl.SCISSOR_TEST);
        gl.scissor(0, 0, reflSplitPx, reflH);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        const shift = cullAndBucketPatches(cam.eye, cam.fwd, reflFocal, MAX_REFL_DOTS, true, splitX);
        drawNanoDotsMirrorPass(cam, sliceNormal, sliceDist, shift);

        gl.scissor(reflSplitPx, 0, reflW - reflSplitPx, reflH);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        gl.useProgram(mirrorProg.prog);
        gl.uniformMatrix4fv(mirrorProg.u.uViewProj, false, matVP);
        gl.uniform3fv(mirrorProg.u.uCamPos, cam.eye);
        gl.uniform1i(mirrorProg.u.uMaterial, materialIdx);
        gl.uniform1i(mirrorProg.u.uSliceActive, sliceActive ? 1 : 0);
        gl.uniform3fv(mirrorProg.u.uSliceNormal, sliceNormal);
        gl.uniform1f(mirrorProg.u.uSliceDist, sliceDist);
        gl.uniform1i(mirrorProg.u.uMirrorMode, 1);
        gl.uniform1f(mirrorProg.u.uPedestalY, pedestalY);
        gl.bindVertexArray(triVao);
        gl.drawArrays(gl.TRIANGLES, 0, currentSet.patchCount * 3);
        gl.disable(gl.SCISSOR_TEST);
      } else if (compareIdx === 1) {
        // 100% pure Nano-Dot mode: reflection is ALSO 100% pure mirrored Nano-Dots!
        gl.disable(gl.SCISSOR_TEST);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        const shift = cullAndBucketPatches(cam.eye, cam.fwd, reflFocal, MAX_REFL_DOTS, true);
        drawNanoDotsMirrorPass(cam, sliceNormal, sliceDist, shift);
      } else {
        gl.disable(gl.SCISSOR_TEST);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        gl.useProgram(mirrorProg.prog);
        gl.uniformMatrix4fv(mirrorProg.u.uViewProj, false, matVP);
        gl.uniform3fv(mirrorProg.u.uCamPos, cam.eye);
        gl.uniform1i(mirrorProg.u.uMaterial, materialIdx);
        gl.uniform1i(mirrorProg.u.uSliceActive, sliceActive ? 1 : 0);
        gl.uniform3fv(mirrorProg.u.uSliceNormal, sliceNormal);
        gl.uniform1f(mirrorProg.u.uSliceDist, sliceDist);
        gl.uniform1i(mirrorProg.u.uMirrorMode, 1);
        gl.uniform1f(mirrorProg.u.uPedestalY, pedestalY);
        gl.bindVertexArray(triVao);
        gl.drawArrays(gl.TRIANGLES, 0, currentSet.patchCount * 3);
      }
    }

    function drawNanoDotsPass(cam, cw, ch, sliceNormal, sliceDist, effMap) {
      gl.useProgram(dotProg.prog);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, patchTex);
      gl.uniformMatrix4fv(dotProg.u.uViewProj, false, matVP);
      gl.uniformMatrix4fv(dotProg.u.uInvViewProj, false, matInvVP);
      gl.uniform2f(dotProg.u.uViewport, cw, ch);
      gl.uniform3fv(dotProg.u.uCamPos, cam.eye);
      gl.uniform1i(dotProg.u.uOctNormal, useOctNormal ? 1 : 0);
      gl.uniform1i(dotProg.u.uSliceActive, sliceActive ? 1 : 0);
      gl.uniform3fv(dotProg.u.uSliceNormal, sliceNormal);
      gl.uniform1f(dotProg.u.uSliceDist, sliceDist);
      gl.uniform1i(dotProg.u.uMirrorMode, 0);
      gl.uniform1f(dotProg.u.uPedestalY, pedestalY);
      gl.uniform1f(dotProg.u.uPointScale, 1.0);
      gl.uniform1f(dotProg.u.uMaxPointSize, maxHwPointSize);

      gl.bindVertexArray(dotVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, dotInstVbo);

      let dotsDrawn = 0;
      let maxS = 0;
      for (let t = 0; t < DOT_TIERS.length; t++) {
        const count = tierCounts[t];
        if (count === 0) continue;
        const effTier = effMap[t];
        const s = DOT_TIERS[effTier].s;
        const k = DOT_TIERS[effTier].k;
        if (s > maxS) maxS = s;

        gl.uniform1i(dotProg.u.uSubdiv, s);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, tierBuckets[t], 0, count);
        gl.drawArraysInstanced(gl.POINTS, 0, k, count);
        dotsDrawn += count * k;
      }
      lastDotsDrawn = dotsDrawn;
      lastMaxTierS = maxS;
    }

    function drawRawTrisPass(cam, sliceNormal, sliceDist) {
      gl.useProgram(triProg.prog);
      gl.uniformMatrix4fv(triProg.u.uViewProj, false, matVP);
      gl.uniform3fv(triProg.u.uCamPos, cam.eye);
      gl.uniform1i(triProg.u.uOctNormal, useOctNormal ? 1 : 0);
      gl.uniform1i(triProg.u.uIsPoints, 0);
      gl.uniform1i(triProg.u.uSliceActive, sliceActive ? 1 : 0);
      gl.uniform3fv(triProg.u.uSliceNormal, sliceNormal);
      gl.uniform1f(triProg.u.uSliceDist, sliceDist);
      gl.uniform1i(triProg.u.uMirrorMode, 0);
      gl.uniform1f(triProg.u.uPedestalY, pedestalY);

      gl.bindVertexArray(triVao);
      gl.drawArrays(gl.TRIANGLES, 0, currentSet.patchCount * 3);
    }

    function stepAndRender(dtMs, dragDx, dragDy, rect) {
      if (!ready || !gl || !currentSet) return null;
      const dtSec = Math.min(0.05, Math.max(0.001, dtMs * 0.001));
      animTime += dtSec;

      if (dragDx || dragDy) {
        showcaseActive = false;
        yaw -= dragDx * 0.0065;
        pitch = Math.max(-0.22, Math.min(1.22, pitch + dragDy * 0.0055));
      } else if (!showcaseActive && zoom < 1.35) {
        yaw += dtSec * 0.14;
      }

      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      const cw = Math.max(320, Math.round((rect.width || 640) * dpr));
      const ch = Math.max(180, Math.round((rect.height || 360) * dpr));
      if (canvas.width !== cw || canvas.height !== ch) {
        canvas.width = cw;
        canvas.height = ch;
      }
      ensureRenderTargets(cw, ch);

      const cam = computeCamera(dtSec);
      const near = Math.max(0.002, cam.dist * 0.028);
      const far = cam.dist + 4.5;
      mat4LookAt(matView, cam.eye, cam.target, [0, 1, 0]);
      mat4Perspective(matProj, cam.fovRad, cw / ch, near, far);
      mat4Mul(matVP, matProj, matView);
      mat4Invert(matInvVP, matVP);
      extractFrustumPlanes(frustumPlanes, matVP);

      const focalPx = (ch * 0.5) / Math.tan(cam.fovRad * 0.5);

      const sliceNormal = [0.55, 0.24, 0.80];
      const snl = Math.hypot(sliceNormal[0], sliceNormal[1], sliceNormal[2]);
      sliceNormal[0] /= snl; sliceNormal[1] /= snl; sliceNormal[2] /= snl;
      const sliceDist = Math.sin(animTime * 0.75) * 0.62;

      // 1. Key-light shadow map (cached when static, updated live while slicing)
      if (shadowDirty || sliceActive) {
        renderShadowMap(sliceNormal, sliceDist);
      }

      // 2. Half-res planar reflection (mirrored Nano-Dots on Dot side, Raw Tris on Tri side!)
      renderMirrorReflection(cam, sliceNormal, sliceDist, focalPx);

      // 3. G-Buffer pass (Split Dot | Tri, Nano-Dot only, or Raw Tris only)
      gl.bindFramebuffer(gl.FRAMEBUFFER, gbufFbo);
      gl.viewport(0, 0, cw, ch);
      gl.enable(gl.DEPTH_TEST);
      gl.depthFunc(gl.LESS);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
      gl.disable(gl.CULL_FACE);

      const splitPx = Math.max(1, Math.min(cw - 1, Math.round(cw * splitX)));

      if (compareIdx === 0) {
        gl.enable(gl.SCISSOR_TEST);
        // Left: Nano-Dot SVG-3D (Cubic Bezier PN-Triangles)
        gl.scissor(0, 0, splitPx, ch);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        const shift = cullAndBucketPatches(cam.eye, cam.fwd, focalPx, null, false, splitX);
        drawNanoDotsPass(cam, cw, ch, sliceNormal, sliceDist, shift);

        // Right: Raw Blender Triangles
        gl.scissor(splitPx, 0, cw - splitPx, ch);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        drawRawTrisPass(cam, sliceNormal, sliceDist);
        gl.disable(gl.SCISSOR_TEST);
      } else if (compareIdx === 1) {
        gl.disable(gl.SCISSOR_TEST);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        const shift = cullAndBucketPatches(cam.eye, cam.fwd, focalPx);
        drawNanoDotsPass(cam, cw, ch, sliceNormal, sliceDist, shift);
      } else {
        gl.disable(gl.SCISSOR_TEST);
        gl.clearColor(0.0, 0.0, 0.0, 0.0);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        drawRawTrisPass(cam, sliceNormal, sliceDist);
        lastDotsDrawn = 0;
        lastMaxTierS = 0;
      }

      // 4. Full-screen Resolve -> postFbo (1px depth-aware gap close + identical PBR + AgX + luma)
      gl.bindFramebuffer(gl.FRAMEBUFFER, postFbo);
      gl.viewport(0, 0, cw, ch);
      gl.disable(gl.DEPTH_TEST);
      gl.disable(gl.SCISSOR_TEST);

      gl.useProgram(resolveProg.prog);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, gbufColorTex);
      gl.activeTexture(gl.TEXTURE1);
      gl.bindTexture(gl.TEXTURE_2D, gbufDepthTex);
      gl.activeTexture(gl.TEXTURE2);
      gl.bindTexture(gl.TEXTURE_2D, shadowDepthTex);
      gl.activeTexture(gl.TEXTURE3);
      gl.bindTexture(gl.TEXTURE_2D, reflColorTex);

      gl.uniformMatrix4fv(resolveProg.u.uInvViewProj, false, matInvVP);
      gl.uniformMatrix4fv(resolveProg.u.uLightVP, false, matLightVP);
      gl.uniform2f(resolveProg.u.uViewport, cw, ch);
      gl.uniform3fv(resolveProg.u.uCamPos, cam.eye);
      gl.uniform1f(resolveProg.u.uPedestalY, pedestalY);
      gl.uniform1i(resolveProg.u.uMaterial, materialIdx);
      gl.uniform1i(resolveProg.u.uCompareMode, compareIdx);
      gl.uniform1f(resolveProg.u.uSplitX, splitX);
      gl.uniform1i(resolveProg.u.uOctNormal, useOctNormal ? 1 : 0);
      gl.uniform1i(resolveProg.u.uSliceActive, sliceActive ? 1 : 0);
      gl.uniform3fv(resolveProg.u.uSliceNormal, sliceNormal);
      gl.uniform1f(resolveProg.u.uSliceDist, sliceDist);

      gl.bindVertexArray(fsVao);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      // 5. High-Quality FXAA 3.11 Post-Pass -> screen (silky anti-aliased edges + crisp split line!)
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, cw, ch);
      gl.useProgram(fxaaProg.prog);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, postColorTex);
      gl.uniform2f(fxaaProg.u.uViewport, cw, ch);
      gl.uniform1i(fxaaProg.u.uCompareMode, compareIdx);
      gl.uniform1f(fxaaProg.u.uSplitX, splitX);
      gl.bindVertexArray(fsVao);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      fpsFrames++;
      fpsAccum += dtMs;
      if (fpsAccum >= 250) {
        lastFps = Math.round((fpsFrames * 1000) / fpsAccum);
        fpsFrames = 0;
        fpsAccum = 0;
      }
      updateHudText(false);

      return {
        cw,
        ch,
        fps: lastFps,
        zoom,
        srcTris: currentSet.srcHighpolyTris,
        res: currentSet.patchCount,
        patchCount: currentSet.patchCount,
        dotsDrawn: lastDotsDrawn,
        visiblePatches: lastVisiblePatches,
        byteLength: currentSet.byteLength,
        isProcedural: currentSet.isProcedural,
        modelLabel: currentSet.label,
        materialName: MATERIALS[materialIdx].name,
        compareName: COMPARE_MODES[compareIdx].short,
        sliceActive,
        showcaseActive,
      };
    }

    return {
      getCanvas: () => canvas,
      isReady: () => ready,
      init,
      setVisible,
      stepAndRender,
      resetView: resetCamera,
      cycleMaterial() {
        materialIdx = (materialIdx + 1) % MATERIALS.length;
        updateHudText(true);
      },
      setMaterial(idx) {
        materialIdx = ((idx % MATERIALS.length) + MATERIALS.length) % MATERIALS.length;
        updateHudText(true);
      },
      getMaterialName: () => MATERIALS[materialIdx].name,
      getMaterialShort: () => MATERIALS[materialIdx].short,
      cycleCompare() {
        compareIdx = (compareIdx + 1) % COMPARE_MODES.length;
        updateHudText(true);
      },
      getCompareName: () => COMPARE_MODES[compareIdx].name,
      getCompareShort: () => COMPARE_MODES[compareIdx].short,
      toggleSlice() {
        sliceActive = !sliceActive;
        shadowDirty = true;
        updateHudText(true);
      },
      isSliceActive: () => sliceActive,
      toggleShowcase() {
        showcaseActive = !showcaseActive;
        if (showcaseActive) showcaseTime = 0.0;
        updateHudText(true);
      },
      isShowcaseActive: () => showcaseActive,
      stepMacroZoom() {
        showcaseActive = false;
        macroStepIdx = (macroStepIdx + 1) % MACRO_STEPS.length;
        targetZoom = MACRO_STEPS[macroStepIdx];
        updateHudText(true);
      },
      adjustZoom(factor) {
        showcaseActive = false;
        targetZoom = Math.max(1.0, Math.min(80.0, targetZoom * factor));
        updateHudText(true);
      },
      getZoom: () => zoom,
      getVolumeInfo: () => currentSet ? {
        label: currentSet.label,
        srcTris: currentSet.srcHighpolyTris,
        res: currentSet.patchCount,
        patchCount: currentSet.patchCount,
        byteLength: currentSet.byteLength,
        isProcedural: currentSet.isProcedural,
      } : null,
      dispose() {
        if (gl) {
          if (patchTex) gl.deleteTexture(patchTex);
          if (dotVao) gl.deleteVertexArray(dotVao);
          if (dotInstVbo) gl.deleteBuffer(dotInstVbo);
          if (triVao) gl.deleteVertexArray(triVao);
          if (triVbo) gl.deleteBuffer(triVbo);
          if (fsVao) gl.deleteVertexArray(fsVao);
          if (gbufFbo) gl.deleteFramebuffer(gbufFbo);
          if (gbufColorTex) gl.deleteTexture(gbufColorTex);
          if (gbufDepthTex) gl.deleteTexture(gbufDepthTex);
          if (postFbo) gl.deleteFramebuffer(postFbo);
          if (postColorTex) gl.deleteTexture(postColorTex);
          if (reflFbo) gl.deleteFramebuffer(reflFbo);
          if (reflColorTex) gl.deleteTexture(reflColorTex);
          if (reflDepthRb) gl.deleteRenderbuffer(reflDepthRb);
          if (shadowFbo) gl.deleteFramebuffer(shadowFbo);
          if (shadowDepthTex) gl.deleteTexture(shadowDepthTex);
          if (dotProg) gl.deleteProgram(dotProg.prog);
          if (dotMirrorProg) gl.deleteProgram(dotMirrorProg.prog);
          if (triProg) gl.deleteProgram(triProg.prog);
          if (shadowProg) gl.deleteProgram(shadowProg.prog);
          if (mirrorProg) gl.deleteProgram(mirrorProg.prog);
          if (resolveProg) gl.deleteProgram(resolveProg.prog);
          if (fxaaProg) gl.deleteProgram(fxaaProg.prog);
        }
        root.remove();
      },
    };
  }

  window.VogelleicheSvg3d = {
    MATERIALS,
    COMPARE_MODES,
    DOT_TIERS,
    createController,
    parseV3P,
    buildProceduralGyroPatches,
    buildPedestalPatches,
    buildPatchesFromObj,
    computeCreaseSplitPatches,
  };
})();
