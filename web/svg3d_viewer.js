(() => {
  "use strict";

  const V3D_MAGIC = 0x31443356; // "V3D1" little-endian
  const Z1 = Math.sqrt(3.0) - 2.0; // -0.2679491924311227

  const MATERIALS = [
    { id: 0, name: "Forged Gold", short: "Gold" },
    { id: 1, name: "Carrara Marble SSS", short: "Marble" },
    { id: 2, name: "Brushed Titanium", short: "Titanium" },
    { id: 3, name: "Iridescent Porcelain", short: "Porcelain" },
    { id: 4, name: "Class-A Zebra Curvature", short: "Zebra C2" },
  ];

  const COMPARE_MODES = [
    { id: 0, name: "SVG-3D (C\u00b2 Infinite)", short: "C\u00b2 Infinite" },
    { id: 1, name: "Trilinear Voxel (C\u2070)", short: "Voxel C\u2070" },
    { id: 2, name: "Split: C\u00b2 | Voxel C\u2070", short: "Split C\u00b2/C\u2070" },
  ];

  // -------------------------------------------------------------------------
  // IEEE 754 float32 -> float16 encoder (R16F upload)
  // -------------------------------------------------------------------------
  const _f32 = new Float32Array(1);
  const _u32 = new Uint32Array(_f32.buffer);

  function floatToHalf(val) {
    if (!Number.isFinite(val)) {
      return val > 0 ? 0x7bff : val < 0 ? 0xfbff : 0;
    }
    if (val > 65504.0) val = 65504.0;
    if (val < -65504.0) val = -65504.0;
    _f32[0] = val;
    const x = _u32[0];
    const sign = (x >>> 16) & 0x8000;
    const exp = (x >>> 23) & 0xff;
    let mant = x & 0x7fffff;
    if (exp === 0) return sign;
    if (exp <= 112) {
      const shift = 113 - exp;
      if (shift > 24) return sign;
      mant |= 0x800000;
      const halfMant = mant >>> shift;
      const round = (mant >>> (shift - 1)) & 1;
      return sign | Math.min(0x03ff, halfMant + round);
    }
    const newExp = exp - 112;
    if (newExp >= 31) return sign | 0x7bff;
    const rounded = ((mant + 0x1000) >>> 13);
    if (rounded >= 0x400) {
      const e2 = newExp + 1;
      if (e2 >= 31) return sign | 0x7bff;
      return sign | (e2 << 10);
    }
    return sign | (newExp << 10) | rounded;
  }

  function floatsToHalfArray(src) {
    const out = new Uint16Array(src.length);
    for (let i = 0; i < src.length; i++) {
      out[i] = floatToHalf(src[i]);
    }
    return out;
  }

  // -------------------------------------------------------------------------
  // Exact Unser-Aldroubi-Eden 3D separable cubic B-Spline IIR prefilter
  //   z1 = sqrt(3) - 2, mirror boundary, gain = 6.0
  // -------------------------------------------------------------------------
  function prefilterLine(buf, n, stride, offset) {
    if (n <= 1) return;
    // Causal initial coefficient for mirror-symmetric boundary (whole-sample symmetry)
    const horizon = Math.min(n, 24);
    const z1 = Z1;
    let sum = buf[offset] * 6.0;
    let zk = z1;
    for (let i = 1; i < horizon; i++) {
      sum += zk * (buf[offset + i * stride] * 6.0);
      zk *= z1;
    }
    let prev = sum;
    buf[offset] = prev;
    for (let i = 1; i < n; i++) {
      const idx = offset + i * stride;
      prev = buf[idx] * 6.0 + z1 * prev;
      buf[idx] = prev;
    }

    // Anti-causal initialization & backward sweep
    const lastIdx = offset + (n - 1) * stride;
    const prevIdx = offset + (n - 2) * stride;
    let next = (z1 / (z1 * z1 - 1.0)) * (buf[lastIdx] + z1 * buf[prevIdx]);
    buf[lastIdx] = next;
    for (let i = n - 2; i >= 0; i--) {
      const idx = offset + i * stride;
      next = z1 * (next - buf[idx]);
      buf[idx] = next;
    }
  }

  function prefilterVolume3D(data, rx, ry, rz) {
    const slice = rx * ry;
    // X passes
    for (let z = 0; z < rz; z++) {
      const zOff = z * slice;
      for (let y = 0; y < ry; y++) {
        prefilterLine(data, rx, 1, zOff + y * rx);
      }
    }
    // Y passes
    for (let z = 0; z < rz; z++) {
      const zOff = z * slice;
      for (let x = 0; x < rx; x++) {
        prefilterLine(data, ry, rx, zOff + x);
      }
    }
    // Z passes
    for (let y = 0; y < ry; y++) {
      for (let x = 0; x < rx; x++) {
        prefilterLine(data, rz, slice, y * rx + x);
      }
    }
    return data;
  }

  // Exact forward cubic B-Spline filter [1/6, 4/6, 1/6] to recover raw SDF
  // samples from prefiltered coefficients (for authentic C0 trilinear comparison).
  function coeffsToRawSdf3D(coeffs, rx, ry, rz) {
    const n = rx * ry * rz;
    const tmpA = new Float32Array(n);
    const tmpB = new Float32Array(n);
    const slice = rx * ry;
    const inv6 = 1.0 / 6.0;

    // X pass
    for (let z = 0; z < rz; z++) {
      const zOff = z * slice;
      for (let y = 0; y < ry; y++) {
        const row = zOff + y * rx;
        for (let x = 0; x < rx; x++) {
          const xm = x === 0 ? Math.min(1, rx - 1) : x - 1;
          const xp = x === rx - 1 ? Math.max(0, rx - 2) : x + 1;
          tmpA[row + x] = (coeffs[row + xm] + 4.0 * coeffs[row + x] + coeffs[row + xp]) * inv6;
        }
      }
    }
    // Y pass
    for (let z = 0; z < rz; z++) {
      const zOff = z * slice;
      for (let y = 0; y < ry; y++) {
        const ym = y === 0 ? Math.min(1, ry - 1) : y - 1;
        const yp = y === ry - 1 ? Math.max(0, ry - 2) : y + 1;
        const r0 = zOff + y * rx;
        const rm = zOff + ym * rx;
        const rp = zOff + yp * rx;
        for (let x = 0; x < rx; x++) {
          tmpB[r0 + x] = (tmpA[rm + x] + 4.0 * tmpA[r0 + x] + tmpA[rp + x]) * inv6;
        }
      }
    }
    // Z pass
    for (let z = 0; z < rz; z++) {
      const zm = z === 0 ? Math.min(1, rz - 1) : z - 1;
      const zp = z === rz - 1 ? Math.max(0, rz - 2) : z + 1;
      const s0 = z * slice;
      const sm = zm * slice;
      const sp = zp * slice;
      for (let i = 0; i < slice; i++) {
        tmpA[s0 + i] = (tmpB[sm + i] + 4.0 * tmpB[s0 + i] + tmpB[sp + i]) * inv6;
      }
    }
    return tmpA;
  }

  // Scan raw SDF grid to find exact pedestal floor (minY) and an attractive
  // front-facing high-curvature macroAnchor for zoom / showcase dives.
  function analyzeVolume(rawSdf, rx, ry, rz, bboxMin, bboxMax) {
    const sx = bboxMax[0] - bboxMin[0];
    const sy = bboxMax[1] - bboxMin[1];
    const sz = bboxMax[2] - bboxMin[2];
    const slice = rx * ry;

    let minY = bboxMax[1];
    let maxY = bboxMin[1];
    let bestScore = -1e9;
    let anchorX = 0.0;
    let anchorY = 0.12;
    let anchorZ = 0.55;
    let anchorNX = 0.0;
    let anchorNY = 0.25;
    let anchorNZ = 0.96;

    const step = Math.max(1, Math.floor(Math.min(rx, ry, rz) / 32));
    for (let z = 2; z < rz - 2; z++) {
      const pz = bboxMin[2] + ((z + 0.5) / rz) * sz;
      const zOff = z * slice;
      for (let y = 2; y < ry - 2; y++) {
        const py = bboxMin[1] + ((y + 0.5) / ry) * sy;
        const row = zOff + y * rx;
        for (let x = 2; x < rx - 2; x++) {
          const d = rawSdf[row + x];
          if (d <= 0.0) {
            if (py < minY) minY = py;
            if (py > maxY) maxY = py;
          }
          if (x % step !== 0 || y % step !== 0 || z % step !== 0) continue;
          if (Math.abs(d) > 0.045) continue;

          // Estimate gradient & discrete Laplacian (curvature proxy)
          const dx = rawSdf[row + x + 1] - rawSdf[row + x - 1];
          const dy = rawSdf[row + x + rx] - rawSdf[row + x - rx];
          const dz = rawSdf[row + x + slice] - rawSdf[row + x - slice];
          const gLen = Math.hypot(dx, dy, dz);
          if (gLen < 1e-4) continue;
          const nx = dx / gLen;
          const ny = dy / gLen;
          const nz = dz / gLen;

          const px = bboxMin[0] + ((x + 0.5) / rx) * sx;
          // Prefer a dramatic front-upper-right curved ridge for macro zoom
          const frontBias = nz * 0.65 + nx * 0.25 + ny * 0.30;
          if (frontBias < 0.15) continue;
          const distFromOrigin = Math.hypot(px, py, pz);
          const lap = Math.abs(
            rawSdf[row + x + 1] + rawSdf[row + x - 1] +
            rawSdf[row + x + rx] + rawSdf[row + x - rx] +
            rawSdf[row + x + slice] + rawSdf[row + x - slice] -
            6.0 * d
          );
          const centerVert = 1.0 - Math.min(1.0, Math.abs(py - 0.14) * 1.4);
          const score = frontBias * 0.9 + lap * 14.0 + centerVert * 0.45 + Math.min(0.8, distFromOrigin) * 0.35;
          if (score > bestScore) {
            bestScore = score;
            anchorX = px - nx * d;
            anchorY = py - ny * d;
            anchorZ = pz - nz * d;
            anchorNX = nx;
            anchorNY = ny;
            anchorNZ = nz;
          }
        }
      }
    }

    if (minY > maxY) {
      minY = -0.78;
      maxY = 0.78;
    }
    return {
      minY,
      maxY,
      pedestalY: Math.max(bboxMin[1] + 0.02, minY - 0.012),
      macroAnchor: [anchorX, anchorY, anchorZ],
      macroNormal: [anchorNX, anchorNY, anchorNZ],
    };
  }

  // -------------------------------------------------------------------------
  // V3D1 Binary Codec Parser
  // -------------------------------------------------------------------------
  function parseV3D(buffer) {
    if (!(buffer instanceof ArrayBuffer) || buffer.byteLength < 64) {
      throw new Error("Invalid V3D1 file: smaller than 64-byte header");
    }
    const dv = new DataView(buffer);
    const magic = dv.getUint32(0, true);
    if (magic !== V3D_MAGIC) {
      throw new Error(`Invalid V3D1 magic: 0x${magic.toString(16)}`);
    }
    const version = dv.getUint32(4, true);
    if (version !== 1) {
      throw new Error(`Unsupported V3D1 version: ${version}`);
    }
    const rx = dv.getUint32(8, true);
    const ry = dv.getUint32(12, true);
    const rz = dv.getUint32(16, true);
    if (rx < 4 || ry < 4 || rz < 4 || rx > 512 || ry > 512 || rz > 512) {
      throw new Error(`Invalid V3D1 resolution: ${rx}x${ry}x${rz}`);
    }
    const flags = dv.getUint32(20, true);
    const bandScale = dv.getFloat32(24, true);
    const srcTriangles = dv.getUint32(28, true);
    const srcVertices = dv.getUint32(32, true);
    const bboxMin = [
      dv.getFloat32(36, true),
      dv.getFloat32(40, true),
      dv.getFloat32(44, true),
    ];
    const bboxMax = [
      dv.getFloat32(48, true),
      dv.getFloat32(52, true),
      dv.getFloat32(56, true),
    ];

    const count = rx * ry * rz;
    const expectedBytes = 64 + count * 2;
    if (buffer.byteLength < expectedBytes) {
      throw new Error(`Truncated V3D1 payload: got ${buffer.byteLength}, need ${expectedBytes}`);
    }

    const i16 = new Int16Array(buffer, 64, count);
    const scale = (Number.isFinite(bandScale) && bandScale > 1e-6 ? bandScale : 1.5) / 32767.0;
    const coeffs = new Float32Array(count);
    for (let i = 0; i < count; i++) {
      coeffs[i] = i16[i] * scale;
    }

    let rawSdf;
    if ((flags & 1) !== 0) {
      rawSdf = coeffsToRawSdf3D(coeffs, rx, ry, rz);
    } else {
      rawSdf = new Float32Array(coeffs);
      prefilterVolume3D(coeffs, rx, ry, rz);
    }

    const meta = analyzeVolume(rawSdf, rx, ry, rz, bboxMin, bboxMax);
    return {
      res: [rx, ry, rz],
      bboxMin,
      bboxMax,
      coeffs,
      rawSdf,
      srcTriangles,
      srcVertices,
      byteLength: buffer.byteLength,
      isProcedural: false,
      label: "Blender Hero (.v3d)",
      ...meta,
    };
  }

  // -------------------------------------------------------------------------
  // Fallback Procedural C2 Celestial Gyroscope SDF (96^3 IIR B-Spline)
  // -------------------------------------------------------------------------
  function smin(a, b, k) {
    const h = Math.max(k - Math.abs(a - b), 0.0) / k;
    return Math.min(a, b) - h * h * k * 0.25;
  }

  function sdTorus(x, y, z, majorR, minorR) {
    const q = Math.hypot(x, z) - majorR;
    return Math.hypot(q, y) - minorR;
  }

  function sdRoundBox(x, y, z, bx, by, bz, r) {
    const qx = Math.abs(x) - bx;
    const qy = Math.abs(y) - by;
    const qz = Math.abs(z) - bz;
    const ox = Math.max(qx, 0.0);
    const oy = Math.max(qy, 0.0);
    const oz = Math.max(qz, 0.0);
    return Math.hypot(ox, oy, oz) + Math.min(Math.max(qx, qy, qz), 0.0) - r;
  }

  function evalGyroSdf(px, py, pz) {
    // Subtle vertical centering so pedestal meets bottom cleanly
    const r = Math.hypot(px, py, pz);

    // Outer gimbal ring (horizontal) with precision bevel flutes
    const aOut = Math.atan2(pz, px);
    const fluteOut = 0.010 * Math.cos(aOut * 24.0);
    let d = sdTorus(px, py, pz, 0.68, 0.072 + fluteOut * 0.45);
    // Recessed equatorial bevel band
    const bandOut = Math.abs(py) - 0.015;
    const outerLip = Math.hypot(Math.hypot(px, pz) - 0.752, bandOut) - 0.008;
    d = Math.min(d, sdTorus(px, py, pz, 0.68, 0.062));
    d = Math.max(d, -outerLip * 0.55);

    // 4 cardinal machined clasp lugs on outer ring
    const ax = Math.abs(px);
    const az = Math.abs(pz);
    const lug1 = sdRoundBox(ax - 0.68, py, pz, 0.068, 0.086, 0.074, 0.026);
    const lug2 = sdRoundBox(px, py, az - 0.68, 0.074, 0.086, 0.068, 0.026);
    d = smin(d, Math.min(lug1, lug2), 0.028);

    // Mid tilted gimbal ring (rot X 36 deg, rot Z 24 deg)
    const c1 = 0.809017, s1 = 0.587785; // 36 deg
    const y1 = py * c1 - pz * s1;
    const z1 = py * s1 + pz * c1;
    const c2 = 0.913545, s2 = 0.406737; // 24 deg
    const mx = px * c2 - y1 * s2;
    const my = px * s2 + y1 * c2;
    const aMid = Math.atan2(z1, mx);
    const fluteMid = 0.009 * Math.cos(aMid * 18.0);
    const midRing = sdTorus(mx, my, z1, 0.52, 0.060 + fluteMid * 0.5);
    d = smin(d, midRing, 0.026);

    // Inner counter-tilted ring (rot X -52 deg, rot Y 38 deg)
    const c3 = 0.615661, s3 = -0.788011;
    const iy0 = py * c3 - pz * s3;
    const iz0 = py * s3 + pz * c3;
    const c4 = 0.788011, s4 = 0.615661;
    const ix = px * c4 + iz0 * s4;
    const iz = -px * s4 + iz0 * c4;
    const innerRing = sdTorus(ix, iy0, iz, 0.39, 0.052);
    d = smin(d, innerRing, 0.022);

    // Vertical celestial meridian arch rings
    const vArch = sdTorus(px, pz, py, 0.68, 0.048);
    const vArch2 = sdTorus(pz, px, py, 0.68, 0.048);
    d = smin(d, Math.min(vArch, vArch2), 0.036);

    // Central sculpted spiral-torsion relic core
    const twist = py * 7.8;
    const ct = Math.cos(twist);
    const st = Math.sin(twist);
    const tx = px * ct - pz * st;
    const tz = px * st + pz * ct;
    const corePhi = Math.atan2(tz, tx);
    const coreTheta = Math.acos(Math.max(-1.0, Math.min(1.0, py / Math.max(r, 1e-5))));
    const lobes = 0.042 * Math.cos(corePhi * 6.0) * Math.sin(coreTheta) * Math.sin(coreTheta)
                + 0.016 * Math.cos(coreTheta * 8.0);
    const core = r - (0.245 + lobes);
    d = smin(d, core, 0.034);

    // Central polar spires (smoothly tapered top/bottom finials)
    const spireR = Math.hypot(px, pz);
    const spire = Math.max(
      spireR - Math.max(0.0, 0.088 * (1.0 - Math.abs(py) / 0.76)),
      Math.abs(py) - 0.74
    );
    d = smin(d, spire, 0.038);

    // Smooth chamfered finial crowns
    const crown = Math.hypot(px, Math.abs(py) - 0.70, pz) - 0.082;
    d = smin(d, crown, 0.028);

    return d;
  }

  function buildProceduralGyroVolume(res = 96) {
    const bboxMin = [-1.0, -1.0, -1.0];
    const bboxMax = [1.0, 1.0, 1.0];
    const n = res * res * res;
    const rawSdf = new Float32Array(n);
    const invRes = 2.0 / res;
    const slice = res * res;
    for (let z = 0; z < res; z++) {
      const pz = -1.0 + (z + 0.5) * invRes;
      const zOff = z * slice;
      for (let y = 0; y < res; y++) {
        const py = -1.0 + (y + 0.5) * invRes;
        const row = zOff + y * res;
        for (let x = 0; x < res; x++) {
          const px = -1.0 + (x + 0.5) * invRes;
          rawSdf[row + x] = evalGyroSdf(px, py, pz);
        }
      }
    }
    const coeffs = new Float32Array(rawSdf);
    prefilterVolume3D(coeffs, res, res, res);
    const meta = analyzeVolume(rawSdf, res, res, res, bboxMin, bboxMax);
    return {
      res: [res, res, res],
      bboxMin,
      bboxMax,
      coeffs,
      rawSdf,
      srcTriangles: 0,
      srcVertices: 0,
      byteLength: 64 + n * 2,
      isProcedural: true,
      label: "Procedural B-Spline Gyro",
      ...meta,
    };
  }

  // -------------------------------------------------------------------------
  // Live In-Browser Blender .obj -> C2 SVG-3D Converter (Flat-Array BVH + IIR)
  // -------------------------------------------------------------------------
  function parseObj(text) {
    const lines = text.split(/\r?\n/);
    const verts = [];
    const faces = [];

    for (let i = 0; i < lines.length; i++) {
      const line = lines[i].trim();
      if (line.length < 3 || line[0] === "#") continue;
      if (line[0] === "v" && (line[1] === " " || line[1] === "\t")) {
        const parts = line.split(/\s+/);
        if (parts.length >= 4) {
          verts.push(parseFloat(parts[1]), parseFloat(parts[2]), parseFloat(parts[3]));
        }
      } else if (line[0] === "f" && (line[1] === " " || line[1] === "\t")) {
        const parts = line.split(/\s+/);
        const vertCount = verts.length / 3;
        const poly = [];
        for (let p = 1; p < parts.length; p++) {
          if (!parts[p]) continue;
          const slash = parts[p].indexOf("/");
          let idx = parseInt(slash >= 0 ? parts[p].slice(0, slash) : parts[p], 10);
          if (!Number.isFinite(idx) || idx === 0) continue;
          if (idx < 0) idx = vertCount + idx;
          else idx -= 1;
          if (idx >= 0 && idx < vertCount) poly.push(idx);
        }
        // Fan-triangulate quads / n-gons
        for (let t = 1; t + 1 < poly.length; t++) {
          faces.push(poly[0], poly[t], poly[t + 1]);
        }
      }
    }

    const srcVertices = verts.length / 3;
    const srcTriangles = faces.length / 3;
    if (srcVertices === 0 || srcTriangles === 0) {
      throw new Error("OBJ file contains no valid triangles");
    }

    // Center & uniformly normalize into [-0.78, +0.78]^3
    let minX = Infinity, minY = Infinity, minZ = Infinity;
    let maxX = -Infinity, maxY = -Infinity, maxZ = -Infinity;
    for (let i = 0; i < verts.length; i += 3) {
      const x = verts[i], y = verts[i + 1], z = verts[i + 2];
      if (x < minX) minX = x; if (x > maxX) maxX = x;
      if (y < minY) minY = y; if (y > maxY) maxY = y;
      if (z < minZ) minZ = z; if (z > maxZ) maxZ = z;
    }
    const cx = 0.5 * (minX + maxX);
    const cy = 0.5 * (minY + maxY);
    const cz = 0.5 * (minZ + maxZ);
    const span = Math.max(1e-6, maxX - minX, maxY - minY, maxZ - minZ);
    const scale = 1.56 / span;

    const vArr = new Float32Array(verts.length);
    for (let i = 0; i < verts.length; i += 3) {
      vArr[i] = (verts[i] - cx) * scale;
      vArr[i + 1] = (verts[i + 1] - cy) * scale;
      vArr[i + 2] = (verts[i + 2] - cz) * scale;
    }
    return {
      verts: vArr,
      indices: new Uint32Array(faces),
      srcVertices,
      srcTriangles,
    };
  }

  function buildObjBvh(verts, indices) {
    const triCount = indices.length / 3;
    const triMin = new Float32Array(triCount * 3);
    const triMax = new Float32Array(triCount * 3);
    const triCen = new Float32Array(triCount * 3);
    const triNrm = new Float32Array(triCount * 3);
    const order = new Uint32Array(triCount);

    for (let t = 0; t < triCount; t++) {
      order[t] = t;
      const i0 = indices[t * 3] * 3;
      const i1 = indices[t * 3 + 1] * 3;
      const i2 = indices[t * 3 + 2] * 3;
      const ax = verts[i0], ay = verts[i0 + 1], az = verts[i0 + 2];
      const bx = verts[i1], by = verts[i1 + 1], bz = verts[i1 + 2];
      const cx = verts[i2], cy = verts[i2 + 1], cz = verts[i2 + 2];

      const t3 = t * 3;
      triMin[t3] = Math.min(ax, bx, cx);
      triMin[t3 + 1] = Math.min(ay, by, cy);
      triMin[t3 + 2] = Math.min(az, bz, cz);
      triMax[t3] = Math.max(ax, bx, cx);
      triMax[t3 + 1] = Math.max(ay, by, cy);
      triMax[t3 + 2] = Math.max(az, bz, cz);
      triCen[t3] = (ax + bx + cx) * (1 / 3);
      triCen[t3 + 1] = (ay + by + cy) * (1 / 3);
      triCen[t3 + 2] = (az + bz + cz) * (1 / 3);

      const abx = bx - ax, aby = by - ay, abz = bz - az;
      const acx = cx - ax, acy = cy - ay, acz = cz - az;
      let nx = aby * acz - abz * acy;
      let ny = abz * acx - abx * acz;
      let nz = abx * acy - aby * acx;
      const nl = Math.hypot(nx, ny, nz);
      if (nl > 1e-12) {
        nx /= nl; ny /= nl; nz /= nl;
      } else {
        nx = 0; ny = 1; nz = 0;
      }
      triNrm[t3] = nx; triNrm[t3 + 1] = ny; triNrm[t3 + 2] = nz;
    }

    // Node layout: nodeMin(3), nodeMax(3), leftOrStart(i32), rightOrCount(i32)
    // rightOrCount > 0 => leaf with start=leftOrStart, count=rightOrCount
    // rightOrCount < 0 => internal with left=leftOrStart, right=-rightOrCount
    const maxNodes = Math.max(2, triCount * 2);
    const nodeMin = new Float32Array(maxNodes * 3);
    const nodeMax = new Float32Array(maxNodes * 3);
    const nodeA = new Int32Array(maxNodes);
    const nodeB = new Int32Array(maxNodes);
    let nodeCount = 0;

    function build(start, count) {
      const idx = nodeCount++;
      let bminX = Infinity, bminY = Infinity, bminZ = Infinity;
      let bmaxX = -Infinity, bmaxY = -Infinity, bmaxZ = -Infinity;
      let cminX = Infinity, cminY = Infinity, cminZ = Infinity;
      let cmaxX = -Infinity, cmaxY = -Infinity, cmaxZ = -Infinity;

      const end = start + count;
      for (let i = start; i < end; i++) {
        const t3 = order[i] * 3;
        if (triMin[t3] < bminX) bminX = triMin[t3];
        if (triMin[t3 + 1] < bminY) bminY = triMin[t3 + 1];
        if (triMin[t3 + 2] < bminZ) bminZ = triMin[t3 + 2];
        if (triMax[t3] > bmaxX) bmaxX = triMax[t3];
        if (triMax[t3 + 1] > bmaxY) bmaxY = triMax[t3 + 1];
        if (triMax[t3 + 2] > bmaxZ) bmaxZ = triMax[t3 + 2];

        const cx = triCen[t3], cy = triCen[t3 + 1], cz = triCen[t3 + 2];
        if (cx < cminX) cminX = cx; if (cx > cmaxX) cmaxX = cx;
        if (cy < cminY) cminY = cy; if (cy > cmaxY) cmaxY = cy;
        if (cz < cminZ) cminZ = cz; if (cz > cmaxZ) cmaxZ = cz;
      }

      const i3 = idx * 3;
      nodeMin[i3] = bminX; nodeMin[i3 + 1] = bminY; nodeMin[i3 + 2] = bminZ;
      nodeMax[i3] = bmaxX; nodeMax[i3 + 1] = bmaxY; nodeMax[i3 + 2] = bmaxZ;

      if (count <= 6) {
        nodeA[idx] = start;
        nodeB[idx] = count;
        return idx;
      }

      const ex = cmaxX - cminX, ey = cmaxY - cminY, ez = cmaxZ - cminZ;
      const axis = ex >= ey && ex >= ez ? 0 : ey >= ez ? 1 : 2;
      const pivot = 0.5 * (
        axis === 0 ? cminX + cmaxX :
        axis === 1 ? cminY + cmaxY :
        cminZ + cmaxZ
      );

      let l = start;
      let r = end - 1;
      while (l <= r) {
        if (triCen[order[l] * 3 + axis] <= pivot) {
          l++;
        } else {
          const tmp = order[l];
          order[l] = order[r];
          order[r] = tmp;
          r--;
        }
      }
      let mid = l;
      if (mid === start || mid === end) {
        mid = start + (count >> 1);
      }
      const left = build(start, mid - start);
      const right = build(mid, end - mid);
      nodeA[idx] = left;
      nodeB[idx] = -right;
      return idx;
    }

    build(0, triCount);
    return { nodeMin, nodeMax, nodeA, nodeB, order, triNrm, verts, indices };
  }

  function pointTriDistSq(px, py, pz, ax, ay, az, bx, by, bz, cx, cy, cz) {
    const abx = bx - ax, aby = by - ay, abz = bz - az;
    const acx = cx - ax, acy = cy - ay, acz = cz - az;
    const apx = px - ax, apy = py - ay, apz = pz - az;

    const d1 = abx * apx + aby * apy + abz * apz;
    const d2 = acx * apx + acy * apy + acz * apz;
    if (d1 <= 0 && d2 <= 0) {
      return [apx * apx + apy * apy + apz * apz, ax, ay, az];
    }

    const bpx = px - bx, bpy = py - by, bpz = pz - bz;
    const d3 = abx * bpx + aby * bpy + abz * bpz;
    const d4 = acx * bpx + acy * bpy + acz * bpz;
    if (d3 >= 0 && d4 <= d3) {
      return [bpx * bpx + bpy * bpy + bpz * bpz, bx, by, bz];
    }

    const vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
      const v = d1 / (d1 - d3);
      const qx = ax + v * abx, qy = ay + v * aby, qz = az + v * abz;
      return [(px - qx) ** 2 + (py - qy) ** 2 + (pz - qz) ** 2, qx, qy, qz];
    }

    const cpx = px - cx, cpy = py - cy, cpz = pz - cz;
    const d5 = abx * cpx + aby * cpy + abz * cpz;
    const d6 = acx * cpx + acy * cpy + acz * cpz;
    if (d6 >= 0 && d5 <= d6) {
      return [cpx * cpx + cpy * cpy + cpz * cpz, cx, cy, cz];
    }

    const vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
      const w = d2 / (d2 - d6);
      const qx = ax + w * acx, qy = ay + w * acy, qz = az + w * acz;
      return [(px - qx) ** 2 + (py - qy) ** 2 + (pz - qz) ** 2, qx, qy, qz];
    }

    const va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
      const w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
      const qx = bx + w * (cx - bx), qy = by + w * (cy - by), qz = bz + w * (cz - bz);
      return [(px - qx) ** 2 + (py - qy) ** 2 + (pz - qz) ** 2, qx, qy, qz];
    }

    const denom = 1.0 / (va + vb + vc);
    const v = vb * denom;
    const w = vc * denom;
    const qx = ax + abx * v + acx * w;
    const qy = ay + aby * v + acy * w;
    const qz = az + abz * v + acz * w;
    return [(px - qx) ** 2 + (py - qy) ** 2 + (pz - qz) ** 2, qx, qy, qz];
  }

  function aabbDistSq(px, py, pz, minX, minY, minZ, maxX, maxY, maxZ) {
    let d2 = 0.0;
    if (px < minX) d2 += (minX - px) * (minX - px);
    else if (px > maxX) d2 += (px - maxX) * (px - maxX);
    if (py < minY) d2 += (minY - py) * (minY - py);
    else if (py > maxY) d2 += (py - maxY) * (py - maxY);
    if (pz < minZ) d2 += (minZ - pz) * (minZ - pz);
    else if (pz > maxZ) d2 += (pz - maxZ) * (pz - maxZ);
    return d2;
  }

  async function convertObjToVolume(fileName, text, onProgress) {
    const parsed = parseObj(text);
    const { verts, indices, srcVertices, srcTriangles } = parsed;
    const res = srcTriangles <= 25000 ? 72 : srcTriangles <= 120000 ? 64 : 52;
    if (onProgress) onProgress(`Building BVH (${srcTriangles.toLocaleString()} tris)...`);
    await new Promise((r) => setTimeout(r, 0));

    const bvh = buildObjBvh(verts, indices);
    const { nodeMin, nodeMax, nodeA, nodeB, order, triNrm } = bvh;
    const stack = new Int32Array(128);
    const slice = res * res;
    const rawSdf = new Float32Array(res * res * res);
    const invRes = 2.0 / res;

    for (let z = 0; z < res; z++) {
      const pz = -1.0 + (z + 0.5) * invRes;
      const zOff = z * slice;
      for (let y = 0; y < res; y++) {
        const py = -1.0 + (y + 0.5) * invRes;
        const row = zOff + y * res;
        for (let x = 0; x < res; x++) {
          const px = -1.0 + (x + 0.5) * invRes;
          let bestD2 = Infinity;
          let bestQx = 0, bestQy = 0, bestQz = 0;
          let bestTri = 0;
          let sp = 1;
          stack[0] = 0;

          while (sp > 0) {
            const idx = stack[--sp];
            const i3 = idx * 3;
            const dBox = aabbDistSq(
              px, py, pz,
              nodeMin[i3], nodeMin[i3 + 1], nodeMin[i3 + 2],
              nodeMax[i3], nodeMax[i3 + 1], nodeMax[i3 + 2]
            );
            if (dBox >= bestD2) continue;

            const bVal = nodeB[idx];
            if (bVal > 0) {
              const start = nodeA[idx];
              const end = start + bVal;
              for (let k = start; k < end; k++) {
                const t = order[k];
                const t3 = t * 3;
                const i0 = indices[t3] * 3;
                const i1 = indices[t3 + 1] * 3;
                const i2 = indices[t3 + 2] * 3;
                const hit = pointTriDistSq(
                  px, py, pz,
                  verts[i0], verts[i0 + 1], verts[i0 + 2],
                  verts[i1], verts[i1 + 1], verts[i1 + 2],
                  verts[i2], verts[i2 + 1], verts[i2 + 2]
                );
                if (hit[0] < bestD2) {
                  bestD2 = hit[0];
                  bestQx = hit[1];
                  bestQy = hit[2];
                  bestQz = hit[3];
                  bestTri = t;
                }
              }
            } else {
              const left = nodeA[idx];
              const right = -bVal;
              const l3 = left * 3;
              const r3 = right * 3;
              const dl = aabbDistSq(
                px, py, pz,
                nodeMin[l3], nodeMin[l3 + 1], nodeMin[l3 + 2],
                nodeMax[l3], nodeMax[l3 + 1], nodeMax[l3 + 2]
              );
              const dr = aabbDistSq(
                px, py, pz,
                nodeMin[r3], nodeMin[r3 + 1], nodeMin[r3 + 2],
                nodeMax[r3], nodeMax[r3 + 1], nodeMax[r3 + 2]
              );
              if (dl < dr) {
                if (dr < bestD2) stack[sp++] = right;
                if (dl < bestD2) stack[sp++] = left;
              } else {
                if (dl < bestD2) stack[sp++] = left;
                if (dr < bestD2) stack[sp++] = right;
              }
            }
          }

          const dist = Math.sqrt(bestD2);
          const n3 = bestTri * 3;
          const dot = (px - bestQx) * triNrm[n3] + (py - bestQy) * triNrm[n3 + 1] + (pz - bestQz) * triNrm[n3 + 2];
          rawSdf[row + x] = dot < 0.0 ? -dist : dist;
        }
      }
      if ((z & 3) === 3 || z === res - 1) {
        if (onProgress) {
          onProgress(`Baking C\u00b2 B-Spline (${res}\u00b3) ${Math.round(((z + 1) / res) * 100)}%`);
        }
        await new Promise((r) => setTimeout(r, 0));
      }
    }

    const coeffs = new Float32Array(rawSdf);
    prefilterVolume3D(coeffs, res, res, res);
    const bboxMin = [-1.0, -1.0, -1.0];
    const bboxMax = [1.0, 1.0, 1.0];
    const meta = analyzeVolume(rawSdf, res, res, res, bboxMin, bboxMax);
    return {
      res: [res, res, res],
      bboxMin,
      bboxMax,
      coeffs,
      rawSdf,
      srcTriangles,
      srcVertices,
      byteLength: 64 + res * res * res * 2,
      isProcedural: false,
      label: fileName || "Dropped Blender .obj",
      ...meta,
    };
  }

  // -------------------------------------------------------------------------
  // GLSL ES 3.00 Shaders (Sigg & Hadwiger 8-Tap Fast C^2 Tricubic B-Spline)
  // -------------------------------------------------------------------------
  const VERT_SRC = `#version 300 es
precision highp float;
const vec2 POS[3] = vec2[3](
  vec2(-1.0, -1.0),
  vec2( 3.0, -1.0),
  vec2(-1.0,  3.0)
);
out vec2 vUv;
void main() {
  vec2 p = POS[gl_VertexID];
  vUv = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}
`;

  const FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;
precision highp sampler3D;

uniform sampler3D uVolTex;
uniform sampler3D uRawVolTex;
uniform vec3 uRes;
uniform vec3 uBboxMin;
uniform vec3 uBboxMax;
uniform vec2 uViewport;
uniform vec3 uCamPos;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform vec3 uCamFwd;
uniform float uFocal;
uniform float uPedestalY;
uniform float uTime;
uniform int uMaterial;
uniform int uCompareMode;
uniform float uSplitX;
uniform int uSliceActive;
uniform vec3 uSliceNormal;
uniform float uSliceDist;

in vec2 vUv;
out vec4 fragColor;

const float PI = 3.14159265359;

// -------------------------------------------------------------------------
// World <-> Texture UVW mapping
// -------------------------------------------------------------------------
vec3 worldToUvw(vec3 p) {
  return (p - uBboxMin) / (uBboxMax - uBboxMin);
}

// -------------------------------------------------------------------------
// Sigg & Hadwiger 8-Tap Fast Hardware-Trilinear Tricubic B-Spline (C^2)
// -------------------------------------------------------------------------
float sampleTricubic(vec3 uvw) {
  vec3 coord = uvw * uRes - 0.5;
  vec3 index = floor(coord);
  vec3 f = coord - index;
  vec3 f2 = f * f;
  vec3 f3 = f2 * f;

  vec3 w0 = (1.0 / 6.0) * (-f3 + 3.0 * f2 - 3.0 * f + 1.0);
  vec3 w1 = (1.0 / 6.0) * ( 3.0 * f3 - 6.0 * f2 + 4.0);
  vec3 w2 = (1.0 / 6.0) * (-3.0 * f3 + 3.0 * f2 + 3.0 * f + 1.0);
  vec3 w3 = (1.0 / 6.0) * f3;

  vec3 g0 = w0 + w1;
  vec3 g1 = w2 + w3;
  vec3 h0 = ((w1 / max(g0, vec3(1e-6))) - 0.5 + index) / uRes;
  vec3 h1 = ((w3 / max(g1, vec3(1e-6))) + 1.5 + index) / uRes;

  float t000 = texture(uVolTex, vec3(h0.x, h0.y, h0.z)).r;
  float t100 = texture(uVolTex, vec3(h1.x, h0.y, h0.z)).r;
  float t010 = texture(uVolTex, vec3(h0.x, h1.y, h0.z)).r;
  float t110 = texture(uVolTex, vec3(h1.x, h1.y, h0.z)).r;
  float t001 = texture(uVolTex, vec3(h0.x, h0.y, h1.z)).r;
  float t101 = texture(uVolTex, vec3(h1.x, h0.y, h1.z)).r;
  float t011 = texture(uVolTex, vec3(h0.x, h1.y, h1.z)).r;
  float t111 = texture(uVolTex, vec3(h1.x, h1.y, h1.z)).r;

  float t00 = mix(t001, t000, g0.z);
  float t10 = mix(t101, t100, g0.z);
  float t01 = mix(t011, t010, g0.z);
  float t11 = mix(t111, t110, g0.z);
  float t0  = mix(t01,  t00,  g0.y);
  float t1  = mix(t11,  t10,  g0.y);
  return mix(t1, t0, g0.x);
}

// -------------------------------------------------------------------------
// Exact Analytical Tricubic B-Spline Value + Gradient (4x4x4 texelFetch)
// Called ONCE at the hit point -> zero finite-difference noise at 80x zoom!
// -------------------------------------------------------------------------
vec4 evalTricubicValGrad(vec3 p) {
  vec3 uvw = worldToUvw(p);
  vec3 coord = uvw * uRes - 0.5;
  vec3 idxf = floor(coord);
  vec3 f = coord - idxf;
  vec3 f2 = f * f;
  vec3 f3 = f2 * f;

  vec3 w0 = (1.0 / 6.0) * (-f3 + 3.0 * f2 - 3.0 * f + 1.0);
  vec3 w1 = (1.0 / 6.0) * ( 3.0 * f3 - 6.0 * f2 + 4.0);
  vec3 w2 = (1.0 / 6.0) * (-3.0 * f3 + 3.0 * f2 + 3.0 * f + 1.0);
  vec3 w3 = (1.0 / 6.0) * f3;

  vec3 omf = 1.0 - f;
  vec3 dw0 = -0.5 * omf * omf;
  vec3 dw1 =  0.5 * (3.0 * f2 - 4.0 * f);
  vec3 dw2 =  0.5 * (-3.0 * f2 + 2.0 * f + 1.0);
  vec3 dw3 =  0.5 * f2;

  vec4 wx  = vec4(w0.x, w1.x, w2.x, w3.x);
  vec4 wy  = vec4(w0.y, w1.y, w2.y, w3.y);
  vec4 wz  = vec4(w0.z, w1.z, w2.z, w3.z);
  vec4 dwx = vec4(dw0.x, dw1.x, dw2.x, dw3.x);
  vec4 dwy = vec4(dw0.y, dw1.y, dw2.y, dw3.y);
  vec4 dwz = vec4(dw0.z, dw1.z, dw2.z, dw3.z);

  ivec3 resI = ivec3(uRes) - ivec3(1);
  ivec3 base = ivec3(idxf) - ivec3(1);
  ivec4 xs = clamp(base.x + ivec4(0, 1, 2, 3), 0, resI.x);
  ivec4 ys = clamp(base.y + ivec4(0, 1, 2, 3), 0, resI.y);
  ivec4 zs = clamp(base.z + ivec4(0, 1, 2, 3), 0, resI.z);

  vec4 vz   = vec4(0.0);
  vec4 gx_z = vec4(0.0);
  vec4 gy_z = vec4(0.0);

  for (int k = 0; k < 4; k++) {
    int kz = (k == 0) ? zs.x : (k == 1) ? zs.y : (k == 2) ? zs.z : zs.w;
    vec4 vy   = vec4(0.0);
    vec4 gx_y = vec4(0.0);
    for (int j = 0; j < 4; j++) {
      int jy = (j == 0) ? ys.x : (j == 1) ? ys.y : (j == 2) ? ys.z : ys.w;
      vec4 row = vec4(
        texelFetch(uVolTex, ivec3(xs.x, jy, kz), 0).r,
        texelFetch(uVolTex, ivec3(xs.y, jy, kz), 0).r,
        texelFetch(uVolTex, ivec3(xs.z, jy, kz), 0).r,
        texelFetch(uVolTex, ivec3(xs.w, jy, kz), 0).r
      );
      float rVal = dot(wx, row);
      float rDx  = dot(dwx, row);
      if (j == 0) { vy.x = rVal; gx_y.x = rDx; }
      else if (j == 1) { vy.y = rVal; gx_y.y = rDx; }
      else if (j == 2) { vy.z = rVal; gx_y.z = rDx; }
      else { vy.w = rVal; gx_y.w = rDx; }
    }
    float sVal = dot(wy, vy);
    float sDx  = dot(wy, gx_y);
    float sDy  = dot(dwy, vy);
    if (k == 0) { vz.x = sVal; gx_z.x = sDx; gy_z.x = sDy; }
    else if (k == 1) { vz.y = sVal; gx_z.y = sDx; gy_z.y = sDy; }
    else if (k == 2) { vz.z = sVal; gx_z.z = sDx; gy_z.z = sDy; }
    else { vz.w = sVal; gx_z.w = sDx; gy_z.w = sDy; }
  }

  float val = dot(wz, vz);
  vec3 grad = vec3(dot(wz, gx_z), dot(wz, gy_z), dot(dwz, vz));
  vec3 scale = uRes / (uBboxMax - uBboxMin);
  return vec4(grad * scale, val);
}

// -------------------------------------------------------------------------
// Authentic C^0 Trilinear Voxel Value + Exact Piecewise Gradient (2x2x2)
// -------------------------------------------------------------------------
float sampleTrilinear(vec3 uvw) {
  return texture(uRawVolTex, uvw).r;
}

vec4 evalTrilinearValGrad(vec3 p) {
  vec3 uvw = worldToUvw(p);
  vec3 coord = uvw * uRes - 0.5;
  vec3 idxf = floor(coord);
  vec3 f = clamp(coord - idxf, 0.0, 1.0);
  ivec3 resI = ivec3(uRes);
  int x0 = clamp(int(idxf.x), 0, resI.x - 1);
  int y0 = clamp(int(idxf.y), 0, resI.y - 1);
  int z0 = clamp(int(idxf.z), 0, resI.z - 1);
  int x1 = clamp(x0 + 1, 0, resI.x - 1);
  int y1 = clamp(y0 + 1, 0, resI.y - 1);
  int z1 = clamp(z0 + 1, 0, resI.z - 1);

  float c000 = texelFetch(uRawVolTex, ivec3(x0, y0, z0), 0).r;
  float c100 = texelFetch(uRawVolTex, ivec3(x1, y0, z0), 0).r;
  float c010 = texelFetch(uRawVolTex, ivec3(x0, y1, z0), 0).r;
  float c110 = texelFetch(uRawVolTex, ivec3(x1, y1, z0), 0).r;
  float c001 = texelFetch(uRawVolTex, ivec3(x0, y0, z1), 0).r;
  float c101 = texelFetch(uRawVolTex, ivec3(x1, y0, z1), 0).r;
  float c011 = texelFetch(uRawVolTex, ivec3(x0, y1, z1), 0).r;
  float c111 = texelFetch(uRawVolTex, ivec3(x1, y1, z1), 0).r;

  float c00 = mix(c000, c100, f.x);
  float c10 = mix(c010, c110, f.x);
  float c01 = mix(c001, c101, f.x);
  float c11 = mix(c011, c111, f.x);
  float c0  = mix(c00, c10, f.y);
  float c1  = mix(c01, c11, f.y);
  float val = mix(c0, c1, f.z);

  float dx00 = c100 - c000;
  float dx10 = c110 - c010;
  float dx01 = c101 - c001;
  float dx11 = c111 - c011;
  float gx = mix(mix(dx00, dx10, f.y), mix(dx01, dx11, f.y), f.z);
  float gy = mix(c10 - c00, c11 - c01, f.z);
  float gz = c1 - c0;

  vec3 scale = uRes / (uBboxMax - uBboxMin);
  return vec4(vec3(gx, gy, gz) * scale, val);
}

float evalRawField(vec3 p, bool useCubic) {
  vec3 uvw = worldToUvw(p);
  return useCubic ? sampleTricubic(uvw) : sampleTrilinear(uvw);
}

float evalField(vec3 p, bool useCubic) {
  float d = evalRawField(p, useCubic);
  if (uSliceActive != 0) {
    float sd = dot(p, uSliceNormal) - uSliceDist;
    d = max(d, sd);
  }
  return d;
}

// -------------------------------------------------------------------------
// Ray-AABB Intersection
// -------------------------------------------------------------------------
vec2 intersectBox(vec3 ro, vec3 rd, vec3 bmin, vec3 bmax) {
  vec3 invD = 1.0 / (rd + vec3(
    abs(rd.x) < 1e-6 ? 1e-6 : 0.0,
    abs(rd.y) < 1e-6 ? 1e-6 : 0.0,
    abs(rd.z) < 1e-6 ? 1e-6 : 0.0
  ));
  vec3 t0 = (bmin - ro) * invD;
  vec3 t1 = (bmax - ro) * invD;
  vec3 tmin = min(t0, t1);
  vec3 tmax = max(t0, t1);
  float enter = max(max(tmin.x, tmin.y), tmin.z);
  float exitT = min(min(tmax.x, tmax.y), tmax.z);
  return vec2(enter, exitT);
}

// -------------------------------------------------------------------------
// Procedural Noise for Marble Veining & Brushed Titanium Micro-grain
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

// -------------------------------------------------------------------------
// Studio HDRI Softbox Environment
// -------------------------------------------------------------------------
vec3 sampleStudioEnv(vec3 r, float roughness) {
  vec3 dir = normalize(r);
  float y = dir.y;
  // Dark obsidian studio cyclorama dome
  vec3 base = mix(vec3(0.020, 0.022, 0.028), vec3(0.085, 0.095, 0.120), smoothstep(-0.25, 0.85, y));

  float sharp = mix(28.0, 2.5, roughness * roughness);

  // Main warm overhead-right key softbox strip
  vec3 keyDir = normalize(vec3(0.62, 0.68, 0.40));
  float keyBox = pow(max(dot(dir, keyDir), 0.0), sharp * 0.42);
  vec3 keyCol = vec3(1.65, 1.48, 1.28) * smoothstep(0.32 - roughness * 0.25, 0.85, dot(dir, keyDir));

  // Crisp left cool glacier rim strip softbox
  vec3 rimDir = normalize(vec3(-0.78, 0.36, -0.50));
  float rimStrip = smoothstep(0.50 - roughness * 0.28, 0.90, dot(dir, rimDir));
  vec3 rimCol = vec3(0.75, 1.05, 1.48) * rimStrip * 1.45;

  // Overhead horizontal horizon ring band (automotive photography look)
  float band = exp(-abs(y - 0.16) * mix(16.0, 3.2, roughness));
  vec3 bandCol = vec3(0.36, 0.39, 0.46) * band * 0.85;

  // Subtle front-left vertical fill bar
  vec3 fillDir = normalize(vec3(-0.55, 0.18, 0.82));
  float fillBar = smoothstep(0.65 - roughness * 0.30, 0.94, dot(dir, fillDir));
  vec3 fillCol = vec3(0.90, 0.88, 0.92) * fillBar * 0.72;

  // Warm gold under-bounce floor glow
  float under = smoothstep(0.0, -0.75, y);
  vec3 underCol = vec3(0.055, 0.044, 0.036) * under;

  return base + keyCol * 1.35 + vec3(0.95, 0.82, 0.68) * keyBox * 0.8 + rimCol + bandCol + fillCol + underCol;
}

// -------------------------------------------------------------------------
// Studio Backdrop Cyclorama
// -------------------------------------------------------------------------
vec3 sampleBackdrop(vec3 rd) {
  float h = clamp(rd.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 col = mix(vec3(0.015, 0.016, 0.020), vec3(0.040, 0.044, 0.056), smoothstep(0.25, 0.90, h));
  // Subtle behind-subject soft spotlight halo
  float spot = pow(max(dot(rd, normalize(vec3(0.12, 0.08, -1.0))), 0.0), 4.0);
  col += vec3(0.048, 0.046, 0.058) * spot;
  // Subtle vignette
  vec2 q = vUv * 2.0 - 1.0;
  col *= clamp(1.0 - dot(q, q) * 0.28, 0.55, 1.0);
  return col;
}

// -------------------------------------------------------------------------
// Soft Raymarched Shadows & Multi-tap Cavity AO
// -------------------------------------------------------------------------
float calcSoftShadow(vec3 ro, vec3 rd, float maxT, bool useCubic) {
  vec2 box = intersectBox(ro, rd, uBboxMin, uBboxMax);
  float t = max(0.022, box.x);
  float limit = min(maxT, max(box.y, 0.0));
  if (box.x >= box.y || limit <= t) return 1.0;
  float res = 1.0;
  for (int i = 0; i < 28; i++) {
    vec3 p = ro + rd * t;
    float h = evalField(p, useCubic);
    if (h < 0.0012) return 0.0;
    res = min(res, 11.0 * h / t);
    t += clamp(h * 0.85, 0.012, 0.14);
    if (t >= limit) break;
  }
  return clamp(res, 0.0, 1.0);
}

float calcAO(vec3 p, vec3 n, bool useCubic) {
  float occ = 0.0;
  float sca = 1.0;
  for (int i = 1; i <= 5; i++) {
    float h = 0.018 * float(i * i) * 0.45 + 0.012;
    vec3 sp = p + n * h;
    if (any(lessThan(sp, uBboxMin)) || any(greaterThan(sp, uBboxMax))) continue;
    float d = evalField(sp, useCubic);
    occ += (h - d) * sca;
    sca *= 0.62;
  }
  return clamp(1.0 - 2.35 * occ, 0.12, 1.0);
}

// -------------------------------------------------------------------------
// GGX PBR Microfacet Helper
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
// AgX Filmic Tonemapping (clean studio highlight roll-off)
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
  // AgX sigmoid contrast approximation (already display-referred ~gamma 2.2!)
  vec3 x2 = color * color;
  vec3 x4 = x2 * x2;
  color = 15.5 * x4 * x2 - 40.14 * x4 * color + 31.96 * x4 - 6.868 * x2 * color + 0.4298 * x2 + 0.1191 * color - 0.00232;
  color = agxOut * max(color, vec3(0.0));
  // Subtle AgX studio punch look (rich obsidian blacks + vibrant gold highlights)
  color = pow(clamp(color, 0.0, 1.0), vec3(1.18));
  float lum = dot(color, vec3(0.2126, 0.7152, 0.0722));
  color = mix(vec3(lum), color, 1.08);
  return clamp(color, 0.0, 1.0);
}

// -------------------------------------------------------------------------
// Surface Shading for 5 AAA Studio Materials + Slice Interior Iso-contours
// -------------------------------------------------------------------------
vec3 shadeSurface(vec3 p, vec3 n, vec3 v, bool useCubic, bool onSliceCap) {
  vec3 Lkey = normalize(vec3(0.62, 0.68, 0.40));
  vec3 Lrim = normalize(vec3(-0.78, 0.36, -0.50));
  vec3 Lfill = normalize(vec3(-0.55, 0.18, 0.82));

  // Cross-section volumetric SDF interior cap
  if (onSliceCap) {
    float rawD = evalRawField(p, useCubic);
    float depth = clamp(-rawD * 4.2, 0.0, 1.0);
    float rings = smoothstep(0.72, 0.96, abs(sin(rawD * 105.0)));
    float fineRings = smoothstep(0.86, 0.98, abs(sin(rawD * 315.0)));
    float rimGlow = exp(-max(-rawD, 0.0) * 48.0);
    vec3 coreCol = mix(vec3(0.16, 0.10, 0.09), vec3(0.045, 0.048, 0.062), depth);
    vec3 ringCol = mix(vec3(0.95, 0.42, 0.18), vec3(0.32, 0.78, 0.96), depth);
    vec3 col = coreCol + ringCol * (rings * 0.62 + fineRings * 0.18) + vec3(1.0, 0.84, 0.65) * rimGlow * 1.15;
    float ndl = max(dot(n, Lkey), 0.0);
    col *= 0.72 + 0.38 * ndl;
    return col;
  }

  // Class-A Zebra Curvature Proof Mode (automotive / CAD reflection proof)
  if (uMaterial == 4) {
    vec3 r = reflect(-v, n);
    float stripesA = sin((r.x * 1.15 + r.y * 0.92 + r.z * 0.65) * 34.0);
    float zebra = smoothstep(-0.14, 0.14, stripesA);
    // Crisp high-frequency secondary horizontal curvature bands
    float iso = smoothstep(0.92, 0.99, abs(sin(p.y * 42.0)));
    float ao = calcAO(p, n, useCubic);
    float sh = calcSoftShadow(p + n * 0.008, Lkey, 2.2, useCubic);
    vec3 darkBand = vec3(0.025, 0.032, 0.046);
    vec3 lightBand = vec3(0.96, 0.98, 1.0);
    vec3 base = mix(darkBand, lightBand, zebra);
    base = mix(base, vec3(0.95, 0.25, 0.32), iso * 0.18);
    // Subtle Fresnel rim so silhouette reads vividly
    float fres = pow(1.0 - max(dot(n, v), 0.0), 4.0);
    base += vec3(0.22, 0.65, 0.95) * fres * 0.35;
    return base * (0.48 + 0.52 * ao) * (0.72 + 0.28 * sh);
  }

  float ndv = max(dot(n, v), 0.001);
  float sh = calcSoftShadow(p + n * 0.008, Lkey, 2.4, useCubic);
  float ao = calcAO(p, n, useCubic);

  vec3 albedo = vec3(0.8);
  vec3 F0 = vec3(0.04);
  float metalness = 0.0;
  float roughness = 0.25;
  vec3 extraGlow = vec3(0.0);

  if (uMaterial == 0) {
    // Forged 22k Champagne Gold & dark crevice patina
    float micro = fbm3(p * 32.0);
    albedo = mix(vec3(0.28, 0.20, 0.10), vec3(1.0, 0.78, 0.36), smoothstep(0.20, 0.85, ao));
    F0 = mix(vec3(0.96, 0.72, 0.32), vec3(1.0, 0.86, 0.50), micro * 0.35);
    metalness = 0.98;
    roughness = 0.15 + 0.12 * micro + 0.10 * (1.0 - ao);
  } else if (uMaterial == 1) {
    // Sculpted Carrara Marble with subsurface scattering
    float warp = fbm3(p * 4.5);
    float vein = pow(max(1.0 - abs(sin((p.x * 5.2 + p.y * 3.8 + p.z * 2.9 + warp * 3.6))), 0.0), 9.0);
    float fineVein = pow(max(1.0 - abs(sin((p.x * 11.0 - p.y * 6.5 + warp * 6.2))), 0.0), 14.0);
    albedo = mix(vec3(0.90, 0.88, 0.84), vec3(0.42, 0.44, 0.48), clamp(vein * 0.72 + fineVein * 0.38, 0.0, 0.85));
    // Warm waxy marble subsurface wrap scatter
    float sss = pow(clamp(dot(-v, normalize(Lkey + n * 0.55)), 0.0, 1.0), 3.0);
    float wrap = max((dot(n, Lkey) + 0.55) / 1.55, 0.0);
    extraGlow += vec3(0.98, 0.80, 0.62) * (sss * 0.22 + wrap * 0.06) * (0.4 + 0.6 * ao);
    F0 = vec3(0.055);
    metalness = 0.0;
    roughness = 0.18 + 0.10 * vein;
  } else if (uMaterial == 2) {
    // Machined Brushed Aerospace Titanium
    float grain = noise3(vec3(p.x * 18.0, p.y * 190.0, p.z * 18.0));
    float macro = fbm3(p * 14.0);
    albedo = mix(vec3(0.48, 0.51, 0.56), vec3(0.76, 0.80, 0.85), 0.55 + 0.45 * ao);
    F0 = albedo * (0.94 + 0.12 * grain);
    metalness = 0.96;
    roughness = 0.16 + 0.14 * grain + 0.08 * macro;
  } else {
    // Iridescent Ceramic Porcelain with thin-film Fresnel shift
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

  // Key light GGX
  vec3 Hk = normalize(Lkey + v);
  float ndlK = max(dot(n, Lkey), 0.0);
  float ndhK = max(dot(n, Hk), 0.0);
  float vdhK = max(dot(v, Hk), 0.0);
  vec3 Fk = fresnelSchlickRough(vdhK, F0, roughness);
  vec3 specK = (D_GGX(ndhK, roughness) * G_Smith(ndv, max(ndlK, 0.001), roughness) * Fk) / max(4.0 * ndv * max(ndlK, 0.001), 0.001);
  vec3 keyRadiance = vec3(2.45, 2.22, 1.92) * ndlK * sh;

  // Rim light GGX
  vec3 Hr = normalize(Lrim + v);
  float ndlR = max(dot(n, Lrim), 0.0);
  float ndhR = max(dot(n, Hr), 0.0);
  vec3 Fr = fresnelSchlickRough(max(dot(v, Hr), 0.0), F0, roughness);
  vec3 specR = (D_GGX(ndhR, roughness) * G_Smith(ndv, max(ndlR, 0.001), roughness) * Fr) / max(4.0 * ndv * max(ndlR, 0.001), 0.001);
  vec3 rimRadiance = vec3(0.95, 1.32, 1.85) * ndlR * (0.45 + 0.55 * ao);

  // Fill bounce
  float ndlF = max(dot(n, Lfill), 0.0);
  vec3 fillDiff = (kD * albedo / PI) * vec3(0.45, 0.48, 0.56) * ndlF * ao;

  vec3 direct = (kD * albedo / PI + specK) * keyRadiance
              + (kD * albedo / PI * 0.4 + specR) * rimRadiance
              + fillDiff;

  vec3 ibl = kD * albedo * envDiff * 0.55 * ao
           + envSpec * Fenv * (0.35 + 0.65 * ao) * mix(0.65, 1.0, sh * 0.5 + 0.5);

  // Subtle studio clearcoat glint on Porcelain
  if (uMaterial == 3) {
    float cc = D_GGX(ndhK, 0.045) * 0.12 * ndlK * sh;
    direct += vec3(1.0, 0.98, 0.95) * cc;
  }

  return direct + ibl + extraGlow;
}

// -------------------------------------------------------------------------
// Sphere-Trace Sculpture inside AABB
// -------------------------------------------------------------------------
struct TraceHit {
  bool hit;
  float t;
  vec3 pos;
  vec3 normal;
  bool onSliceCap;
};

TraceHit traceVolume(vec3 ro, vec3 rd, bool useCubic) {
  TraceHit res;
  res.hit = false;
  res.t = 1e9;
  res.pos = vec3(0.0);
  res.normal = vec3(0.0, 1.0, 0.0);
  res.onSliceCap = false;

  vec2 box = intersectBox(ro, rd, uBboxMin, uBboxMax);
  float tStart = max(box.x, 0.0);
  float tEnd = box.y;
  if (tStart >= tEnd) return res;

  // Clip ray interval directly against volumetric slicer plane
  bool startedOnSlice = false;
  if (uSliceActive != 0) {
    float num = uSliceDist - dot(ro, uSliceNormal);
    float den = dot(rd, uSliceNormal);
    if (abs(den) > 1e-6) {
      float tSlice = num / den;
      if (den > 0.0) {
        // Heading from solid-side into cut-air side
        tEnd = min(tEnd, tSlice);
      } else {
        // Heading from cut-air side into solid side
        if (tSlice > tStart) {
          tStart = tSlice;
          startedOnSlice = true;
        }
      }
    } else if (num < 0.0) {
      return res;
    }
    if (tStart >= tEnd) return res;
  }

  // If ray enters the slice plane already inside solid -> crisp cross-section cap!
  if (startedOnSlice) {
    vec3 sp = ro + rd * (tStart + 0.0005);
    float sd = evalRawField(sp, useCubic);
    if (sd <= 0.0) {
      res.hit = true;
      res.t = tStart;
      res.pos = sp;
      res.normal = normalize(uSliceNormal);
      res.onSliceCap = true;
      return res;
    }
  }

  // Adaptive Sphere Tracing (Sigg & Hadwiger 8-tap inside loop!)
  float t = tStart;
  float bestH = 1e9;
  float bestT = t;
  const int MAX_STEPS = 144;
  for (int i = 0; i < MAX_STEPS; i++) {
    vec3 p = ro + rd * t;
    float d = evalRawField(p, useCubic);
    float eps = max(0.00018, 0.00038 * t);
    if (d < bestH) {
      bestH = d;
      bestT = t;
    }
    if (d < eps) {
      // Bisection polish (2 cheap steps) for razor-sharp surface at 80x zoom
      float lo = max(tStart, t - max(0.015, d * 2.0));
      float hi = t;
      for (int b = 0; b < 3; b++) {
        float mid = 0.5 * (lo + hi);
        float dm = evalRawField(ro + rd * mid, useCubic);
        if (dm < 0.0) hi = mid;
        else lo = mid;
      }
      t = hi;
      vec3 hp = ro + rd * t;
      vec4 vg = useCubic ? evalTricubicValGrad(hp) : evalTrilinearValGrad(hp);
      float gl = length(vg.xyz);
      res.hit = true;
      res.t = t;
      res.pos = hp;
      res.normal = gl > 1e-6 ? vg.xyz / gl : -rd;
      return res;
    }
    // Slight conservative step (0.82) handles B-Spline overshoot & thin bevels
    float stepLen = max(d * 0.82, eps * 1.15);
    t += stepLen;
    if (t > tEnd) break;
  }

  // Grazing near-miss snap prevents silhouette pinholes at extreme zoom
  if (bestH < 0.0012 && bestT < tEnd) {
    vec3 hp = ro + rd * bestT;
    vec4 vg = useCubic ? evalTricubicValGrad(hp) : evalTrilinearValGrad(hp);
    float gl = length(vg.xyz);
    res.hit = true;
    res.t = bestT;
    res.pos = hp;
    res.normal = gl > 1e-6 ? vg.xyz / gl : -rd;
  }
  return res;
}

// -------------------------------------------------------------------------
// Obsidian Reflective Studio Pedestal
// -------------------------------------------------------------------------
vec3 shadePedestal(vec3 p, vec3 rd, bool useCubic) {
  float rad = length(p.xz);
  vec3 v = -rd;
  vec3 n = vec3(0.0, 1.0, 0.0);
  vec3 Lkey = normalize(vec3(0.62, 0.68, 0.40));

  // Brushed dark obsidian stone turntable disc (r <= 1.28) with subtle chamfer bezel
  float discMask = smoothstep(1.29, 1.27, rad);
  float rimRing = smoothstep(0.022, 0.006, abs(rad - 1.22));
  float innerRing = smoothstep(0.012, 0.003, abs(rad - 0.90));
  float micro = noise3(vec3(p.xz * 48.0, 1.7));

  vec3 floorAlbedo = mix(vec3(0.014, 0.015, 0.019), vec3(0.028, 0.029, 0.036), discMask);
  // Subtle concentric lathe rings on turntable
  floorAlbedo *= 0.92 + 0.08 * sin(rad * 72.0) * discMask;
  // Subtle brushed gold / obsidian accent trim ring
  vec3 trimCol = (uMaterial == 0) ? vec3(0.75, 0.56, 0.25) : vec3(0.32, 0.36, 0.44);
  floorAlbedo = mix(floorAlbedo, trimCol * 0.45, (rimRing * 0.65 + innerRing * 0.30));

  // Soft contact shadow directly cast by sculpture onto pedestal
  float sh = calcSoftShadow(p + n * 0.01, Lkey, 2.8, useCubic);
  vec3 aoProbe = p + n * 0.02;
  vec3 aoClamped = clamp(aoProbe, uBboxMin, uBboxMax);
  float aoDist = length(aoProbe - aoClamped) + max(0.0, evalField(aoClamped, useCubic));
  float contactAO = smoothstep(0.0, 0.36, aoDist);
  float baseLit = (0.38 + 0.62 * sh) * (0.28 + 0.72 * contactAO);

  // Real raymarched mirror reflection of sculpture in obsidian surface
  vec3 reflDir = reflect(rd, n);
  vec3 reflCol = sampleStudioEnv(reflDir, 0.14 + 0.12 * micro) * 0.35;
  TraceHit rh = traceVolume(p + n * 0.008, reflDir, useCubic);
  if (rh.hit) {
    reflCol = shadeSurface(rh.pos, rh.normal, -reflDir, useCubic, rh.onSliceCap);
    // Soft distance fade on pedestal reflection
    reflCol *= exp(-rh.t * 0.85);
  }

  float fres = 0.04 + 0.88 * pow(1.0 - max(dot(n, v), 0.0), 4.2);
  float reflStrength = mix(0.14, 0.52, discMask);
  vec3 col = floorAlbedo * baseLit + reflCol * fres * reflStrength;

  // Fade outer studio floor seamlessly into dark cyclorama
  float fog = exp(-rad * rad * 0.14);
  vec3 bg = sampleBackdrop(rd);
  return mix(bg, col, clamp(fog, 0.0, 1.0));
}

void main() {
  vec2 ndc = (vUv - 0.5) * uViewport;
  vec3 ro = uCamPos;
  vec3 rd = normalize(uCamFwd * uFocal + uCamRight * ndc.x + uCamUp * ndc.y);

  bool useCubic = (uCompareMode == 0) || (uCompareMode == 2 && vUv.x < uSplitX);

  // Trace sculpture and pedestal plane
  TraceHit hit = traceVolume(ro, rd, useCubic);
  float tPed = 1e9;
  if (rd.y < -1e-4) {
    float tp = (uPedestalY - ro.y) / rd.y;
    if (tp > 0.001) tPed = tp;
  }

  vec3 col;
  if (hit.hit && hit.t <= tPed) {
    col = shadeSurface(hit.pos, hit.normal, -rd, useCubic, hit.onSliceCap);
  } else if (tPed < 1e8) {
    vec3 pp = ro + rd * tPed;
    col = shadePedestal(pp, rd, useCubic);
  } else {
    col = sampleBackdrop(rd);
  }

  // Subtle highlight glow lift before AgX
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  if (lum > 1.35) {
    col += (col - vec3(1.35)) * 0.14;
  }

  vec3 finalRgb = agxTonemap(col);

  // Subtle crisp divider line in Split-Screen comparison mode
  if (uCompareMode == 2) {
    float pxDist = abs(vUv.x - uSplitX) * uViewport.x;
    if (pxDist < 1.25) {
      finalRgb = mix(finalRgb, vec3(0.95, 0.24, 0.34), 0.92);
    } else if (pxDist < 3.0) {
      finalRgb *= 0.65;
    }
  }

  fragColor = vec4(finalRgb, 1.0);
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

  // -------------------------------------------------------------------------
  // SVG-3D WebGL2 Controller
  // -------------------------------------------------------------------------
  function createController(containerEl) {
    const root = document.createElement("div");
    root.className = "svg3d-layer";
    root.style.cssText = "position:absolute;inset:0;width:100%;height:100%;display:none;";

    const canvas = document.createElement("canvas");
    canvas.className = "svg3d-canvas";
    canvas.tabIndex = 0;
    canvas.style.cssText = "width:100%;height:100%;display:block;cursor:grab;";
    canvas.setAttribute("aria-label", "SVG-3D C2 Tricubic B-Spline Studio Viewport");

    // Minimal in-viewport HUD badge (top-left)
    const hudBadge = document.createElement("div");
    hudBadge.style.cssText =
      "position:absolute;top:10px;left:10px;padding:5px 10px;" +
      "background:rgba(12,12,14,0.82);border:1px solid rgba(255,255,255,0.12);" +
      "border-radius:4px;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;" +
      "font-size:11px;color:#f2f1f4;pointer-events:none;white-space:nowrap;" +
      "backdrop-filter:blur(6px);letter-spacing:0.01em;";

    // Split-screen corner tags (shown only when uCompareMode === 2)
    const splitLeftTag = document.createElement("div");
    splitLeftTag.style.cssText =
      "position:absolute;top:40px;left:10px;padding:3px 7px;border-radius:3px;" +
      "background:rgba(229,30,59,0.82);color:#fff;font:600 10px ui-monospace,monospace;" +
      "pointer-events:none;display:none;";
    splitLeftTag.textContent = "\u2190 SVG-3D (C\u00b2 Infinite)";

    const splitRightTag = document.createElement("div");
    splitRightTag.style.cssText =
      "position:absolute;top:40px;right:10px;padding:3px 7px;border-radius:3px;" +
      "background:rgba(20,20,26,0.84);border:1px solid rgba(255,255,255,0.18);color:#c8c8d4;" +
      "font:600 10px ui-monospace,monospace;pointer-events:none;display:none;";
    splitRightTag.textContent = "Trilinear Voxel (C\u2070) \u2192";

    // Drag & Drop Blender .obj overlay
    const dropOverlay = document.createElement("div");
    dropOverlay.style.cssText =
      "position:absolute;inset:12px;display:none;align-items:center;justify-content:center;" +
      "flex-direction:column;gap:6px;background:rgba(12,12,16,0.88);" +
      "border:2px dashed #e51e3b;border-radius:8px;color:#f2f1f4;" +
      "font-family:ui-sans-serif,system-ui,sans-serif;pointer-events:none;z-index:4;";
    dropOverlay.innerHTML =
      "<strong style='font-size:15px;'>Drop Blender .obj</strong>" +
      "<span style='font-size:12px;color:#9898a6;'>Converts live in-browser into C\u00b2 Tricubic B-Spline SVG-3D</span>";

    root.appendChild(canvas);
    root.appendChild(hudBadge);
    root.appendChild(splitLeftTag);
    root.appendChild(splitRightTag);
    root.appendChild(dropOverlay);
    containerEl.appendChild(root);

    let gl = null;
    let program = null;
    let vao = null;
    let volTex = null;
    let rawVolTex = null;
    let uniforms = {};
    let currentVol = null;
    let ready = false;
    let initPromise = null;
    let visible = false;
    let heroLoadAttempted = false;

    // Studio State
    let materialIdx = 0; // Forged Gold & Obsidian
    let compareIdx = 0;  // SVG-3D C^2 Infinite
    let splitX = 0.5;
    let sliceActive = false;
    let showcaseActive = false;
    let showcaseTime = 0.0;
    let animTime = 0.0;
    let isLoadingObj = false;
    let loadingMsg = "";
    let lastFps = 0;
    let fpsFrames = 0;
    let fpsAccum = 0;
    let lastHudUpdate = 0;

    // Camera Orbit + Extreme Macro Zoom (1x .. 80x)
    let yaw = 0.52;
    let pitch = 0.28;
    let zoom = 1.0;        // 1.0 = full hero shot, 80.0 = extreme macro bevel
    let targetZoom = 1.0;
    let macroStepIdx = 0;
    const MACRO_STEPS = [1.0, 4.0, 12.0, 28.0, 60.0];
    let camTarget = [0.0, 0.0, 0.0];
    let macroAnchor = [0.15, 0.22, 0.62];
    let macroNormal = [0.22, 0.30, 0.92];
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

    function uploadVolume(vol) {
      if (!gl) return;
      currentVol = vol;
      pedestalY = vol.pedestalY;
      macroAnchor = vol.macroAnchor.slice();
      macroNormal = vol.macroNormal.slice();

      const [rx, ry, rz] = vol.res;
      gl.pixelStorei(gl.UNPACK_ALIGNMENT, 2);

      // Schoenberg variation-diminishing C^2 cubic B-Spline control points (raw SDF):
      // eliminates Gibbs ringing across thin-tube medial-axis cusps while keeping the
      // exact same Sigg & Hadwiger 8-tap C^2 tricubic B-Spline reconstruction.
      const halfRaw = floatsToHalfArray(vol.rawSdf);

      // 1. Variation-diminishing C^2 B-Spline texture (R16F, GL_LINEAR -> 8-tap Sigg & Hadwiger)
      if (!volTex) volTex = gl.createTexture();
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_3D, volTex);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_WRAP_R, gl.CLAMP_TO_EDGE);
      gl.texImage3D(gl.TEXTURE_3D, 0, gl.R16F, rx, ry, rz, 0, gl.RED, gl.HALF_FLOAT, halfRaw);

      // 2. Raw SDF sample texture (R16F, GL_LINEAR -> authentic C^0 trilinear comparison)
      if (!rawVolTex) rawVolTex = gl.createTexture();
      gl.activeTexture(gl.TEXTURE1);
      gl.bindTexture(gl.TEXTURE_3D, rawVolTex);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_WRAP_R, gl.CLAMP_TO_EDGE);
      gl.texImage3D(gl.TEXTURE_3D, 0, gl.R16F, rx, ry, rz, 0, gl.RED, gl.HALF_FLOAT, halfRaw);

      updateHudText(true);
    }

    function updateHudText(force) {
      const now = performance.now();
      if (!force && now - lastHudUpdate < 160) return;
      lastHudUpdate = now;

      if (isLoadingObj) {
        hudBadge.textContent = loadingMsg || "Converting Blender .obj...";
      } else if (currentVol) {
        const srcText = currentVol.srcTriangles > 0
          ? `Blender Source: ${currentVol.srcTriangles.toLocaleString()} tris`
          : `Procedural ${currentVol.res[0]}\u00b3 B-Spline`;
        const modeTxt = compareIdx === 0 ? "C\u00b2 Infinite" : compareIdx === 1 ? "Voxel C\u2070" : "Split C\u00b2 | C\u2070";
        hudBadge.textContent = `${srcText} \u2192 0 runtime tris (${modeTxt}) | Zoom: ${zoom.toFixed(1)}\u00d7 | FPS: ${lastFps || "--"}`;
      } else {
        hudBadge.textContent = "Initializing WebGL2 SVG-3D...";
      }

      const showSplit = compareIdx === 2 && visible;
      splitLeftTag.style.display = showSplit ? "block" : "none";
      splitRightTag.style.display = showSplit ? "block" : "none";
    }

    async function tryLoadHeroV3D() {
      if (heroLoadAttempted) return;
      heroLoadAttempted = true;
      try {
        const resp = await fetch("./assets/blender_hero.v3d");
        if (!resp.ok) return;
        const buf = await resp.arrayBuffer();
        const vol = parseV3D(buf);
        // Only swap if user hasn't already dragged in a custom .obj
        if (currentVol && currentVol.isProcedural) {
          uploadVolume(vol);
          resetCamera();
        }
      } catch (_err) {
        // Silent fallback: procedural B-Spline gyroscope stays active cleanly.
      }
    }

    function initGl() {
      gl = canvas.getContext("webgl2", {
        antialias: false,
        alpha: false,
        depth: false,
        stencil: false,
        powerPreference: "high-performance",
        preserveDrawingBuffer: false,
      });
      if (!gl) {
        throw new Error("WebGL2 is required for SVG-3D 3D texture raytracing");
      }

      const vs = compileShader(gl, gl.VERTEX_SHADER, VERT_SRC);
      const fs = compileShader(gl, gl.FRAGMENT_SHADER, FRAG_SRC);
      program = gl.createProgram();
      gl.attachShader(program, vs);
      gl.attachShader(program, fs);
      gl.linkProgram(program);
      gl.deleteShader(vs);
      gl.deleteShader(fs);
      if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
        const log = gl.getProgramInfoLog(program) || "Program link failed";
        throw new Error(`SVG-3D shader link error: ${log}`);
      }

      vao = gl.createVertexArray();
      gl.useProgram(program);

      const uNames = [
        "uVolTex", "uRawVolTex", "uRes", "uBboxMin", "uBboxMax", "uViewport",
        "uCamPos", "uCamRight", "uCamUp", "uCamFwd", "uFocal", "uPedestalY",
        "uTime", "uMaterial", "uCompareMode", "uSplitX", "uSliceActive",
        "uSliceNormal", "uSliceDist",
      ];
      uniforms = {};
      for (const name of uNames) {
        uniforms[name] = gl.getUniformLocation(program, name);
      }
      gl.uniform1i(uniforms.uVolTex, 0);
      gl.uniform1i(uniforms.uRawVolTex, 1);

      // Immediately bake and display procedural B-Spline gyroscope so frame 1 is instant
      const gyro = buildProceduralGyroVolume(96);
      uploadVolume(gyro);
      ready = true;
    }

    function init() {
      if (initPromise) return initPromise;
      initPromise = Promise.resolve().then(() => {
        initGl();
        tryLoadHeroV3D();
        return {
          kind: "webgl2",
          shortLabel: "WebGL2",
          label: "WebGL2 R16F TEXTURE_3D",
          adapterName: gl ? (gl.getParameter(gl.RENDERER) || "WebGL2 GPU") : "GPU",
          features: "8-Tap C\u00b2 Tricubic B-Spline",
        };
      });
      return initPromise;
    }

    function setVisible(v) {
      visible = Boolean(v);
      root.style.display = visible ? "block" : "none";
      updateHudText(true);
    }

    // Drag & Drop Blender .obj handlers on viewport root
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
      if (lower.endsWith(".v3d")) {
        try {
          isLoadingObj = true;
          loadingMsg = `Loading ${file.name}...`;
          updateHudText(true);
          const buf = await file.arrayBuffer();
          const vol = parseV3D(buf);
          vol.label = file.name;
          uploadVolume(vol);
          resetCamera();
        } catch (err) {
          loadingMsg = `V3D load error: ${err.message}`;
          updateHudText(true);
          setTimeout(() => { isLoadingObj = false; updateHudText(true); }, 2500);
          return;
        }
        isLoadingObj = false;
        updateHudText(true);
        return;
      }
      if (!lower.endsWith(".obj")) {
        loadingMsg = "Drop a .obj or .v3d file exported from Blender";
        isLoadingObj = true;
        updateHudText(true);
        setTimeout(() => { isLoadingObj = false; updateHudText(true); }, 2200);
        return;
      }

      isLoadingObj = true;
      loadingMsg = `Parsing ${file.name}...`;
      updateHudText(true);
      try {
        const text = await file.text();
        const vol = await convertObjToVolume(file.name, text, (msg) => {
          loadingMsg = msg;
          updateHudText(true);
        });
        uploadVolume(vol);
        resetCamera();
      } catch (err) {
        loadingMsg = `OBJ error: ${err.message}`;
        updateHudText(true);
        setTimeout(() => { isLoadingObj = false; updateHudText(true); }, 2800);
        return;
      }
      isLoadingObj = false;
      updateHudText(true);
    });

    // Mouse wheel macro zoom (1x .. 80x)
    canvas.addEventListener("wheel", (ev) => {
      ev.preventDefault();
      showcaseActive = false;
      const factor = Math.pow(1.0018, -ev.deltaY);
      targetZoom = Math.max(1.0, Math.min(80.0, targetZoom * factor));
    }, { passive: false });

    // Subtle pointer move updates split divider when Shift held in split mode
    canvas.addEventListener("mousemove", (ev) => {
      if (compareIdx === 2 && ev.shiftKey) {
        const rect = canvas.getBoundingClientRect();
        if (rect.width > 0) {
          splitX = Math.max(0.05, Math.min(0.95, (ev.clientX - rect.left) / rect.width));
        }
      }
    });

    function computeCamera(dtSec) {
      if (showcaseActive) {
        showcaseTime += dtSec;
        // 12s cinematic orbit + smooth 28x macro dive onto curved bevel & back
        const phase = (showcaseTime % 12.0) / 12.0;
        const dive = Math.pow(Math.sin(phase * Math.PI), 2.4);
        yaw += dtSec * (0.42 * (1.0 - dive * 0.65));
        pitch = 0.28 + Math.sin(phase * Math.PI * 2.0) * 0.08;
        targetZoom = 1.0 + dive * 27.0;
        zoom += (targetZoom - zoom) * Math.min(1.0, dtSec * 4.5);
      } else {
        zoom += (targetZoom - zoom) * Math.min(1.0, dtSec * 8.5);
      }

      // Smoothly blend camera target from origin (1x hero) to high-curvature bevel macroAnchor (80x)
      const zoomBlend = Math.min(1.0, Math.max(0.0, (Math.log(zoom) / Math.log(12.0))));
      camTarget[0] = macroAnchor[0] * zoomBlend;
      camTarget[1] = macroAnchor[1] * zoomBlend;
      camTarget[2] = macroAnchor[2] * zoomBlend;

      // Combine user orbit angles with macroAnchor surface normal direction when diving close
      const dist = 2.65 / Math.pow(zoom, 0.78);
      const cp = Math.cos(pitch);
      const sp = Math.sin(pitch);
      const orbitDir = [
        Math.sin(yaw) * cp,
        sp,
        Math.cos(yaw) * cp,
      ];
      // Blend slightly toward outward normal at high zoom so we never dive behind the bevel
      const nx = macroNormal[0], ny = macroNormal[1], nz = macroNormal[2];
      let dx = orbitDir[0] * (1.0 - zoomBlend * 0.55) + nx * (zoomBlend * 0.55);
      let dy = orbitDir[1] * (1.0 - zoomBlend * 0.55) + ny * (zoomBlend * 0.55);
      let dz = orbitDir[2] * (1.0 - zoomBlend * 0.55) + nz * (zoomBlend * 0.55);
      const dl = Math.hypot(dx, dy, dz) || 1.0;
      dx /= dl; dy /= dl; dz /= dl;

      const eye = [
        camTarget[0] + dx * dist,
        Math.max(pedestalY + 0.04, camTarget[1] + dy * dist),
        camTarget[2] + dz * dist,
      ];

      // Camera basis
      let fx = camTarget[0] - eye[0];
      let fy = camTarget[1] - eye[1];
      let fz = camTarget[2] - eye[2];
      const fl = Math.hypot(fx, fy, fz) || 1.0;
      fx /= fl; fy /= fl; fz /= fl;

      // right = normalize(cross(fwd, worldUp))
      let rx = -fz;
      let ry = 0.0;
      let rz = fx;
      const rl = Math.hypot(rx, ry, rz) || 1.0;
      rx /= rl; rz /= rl;

      // up = cross(right, fwd)
      const ux = ry * fz - rz * fy;
      const uy = rz * fx - rx * fz;
      const uz = rx * fy - ry * fx;

      // Extra optical focal zoom kicks in gently above 8x so 80x feels microscope-sharp
      const opticalZoom = zoom > 8.0 ? 1.0 + (zoom - 8.0) / 72.0 * 1.15 : 1.0;
      return { eye, fwd: [fx, fy, fz], right: [rx, ry, rz], up: [ux, uy, uz], opticalZoom };
    }

    function stepAndRender(dtMs, dragDx, dragDy, rect) {
      if (!ready || !gl || !currentVol) return null;
      const dtSec = Math.min(0.05, Math.max(0.001, dtMs * 0.001));
      animTime += dtSec;

      if (dragDx || dragDy) {
        showcaseActive = false;
        yaw -= dragDx * 0.0065;
        pitch = Math.max(-0.22, Math.min(1.22, pitch + dragDy * 0.0055));
      } else if (!showcaseActive && zoom < 1.35) {
        // Gentle museum turntable drift at hero distance
        yaw += dtSec * 0.14;
      }

      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      const cw = Math.max(320, Math.round((rect.width || 640) * dpr));
      const ch = Math.max(180, Math.round((rect.height || 360) * dpr));
      if (canvas.width !== cw || canvas.height !== ch) {
        canvas.width = cw;
        canvas.height = ch;
      }

      const cam = computeCamera(dtSec);
      const focal = (ch * 0.5) / Math.tan((42.0 * Math.PI / 180.0) * 0.5) * cam.opticalZoom;

      // Animated diagonal volumetric cross-section slicer
      const sliceNormal = [0.55, 0.24, 0.80];
      const snl = Math.hypot(sliceNormal[0], sliceNormal[1], sliceNormal[2]);
      sliceNormal[0] /= snl; sliceNormal[1] /= snl; sliceNormal[2] /= snl;
      const sliceDist = Math.sin(animTime * 0.75) * 0.62;

      gl.viewport(0, 0, cw, ch);
      gl.useProgram(program);
      gl.bindVertexArray(vao);

      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_3D, volTex);
      gl.activeTexture(gl.TEXTURE1);
      gl.bindTexture(gl.TEXTURE_3D, rawVolTex);

      gl.uniform3f(uniforms.uRes, currentVol.res[0], currentVol.res[1], currentVol.res[2]);
      gl.uniform3fv(uniforms.uBboxMin, currentVol.bboxMin);
      gl.uniform3fv(uniforms.uBboxMax, currentVol.bboxMax);
      gl.uniform2f(uniforms.uViewport, cw, ch);
      gl.uniform3fv(uniforms.uCamPos, cam.eye);
      gl.uniform3fv(uniforms.uCamRight, cam.right);
      gl.uniform3fv(uniforms.uCamUp, cam.up);
      gl.uniform3fv(uniforms.uCamFwd, cam.fwd);
      gl.uniform1f(uniforms.uFocal, focal);
      gl.uniform1f(uniforms.uPedestalY, pedestalY);
      gl.uniform1f(uniforms.uTime, animTime);
      gl.uniform1i(uniforms.uMaterial, materialIdx);
      gl.uniform1i(uniforms.uCompareMode, compareIdx);
      gl.uniform1f(uniforms.uSplitX, splitX);
      gl.uniform1i(uniforms.uSliceActive, sliceActive ? 1 : 0);
      gl.uniform3fv(uniforms.uSliceNormal, sliceNormal);
      gl.uniform1f(uniforms.uSliceDist, sliceDist);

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
        srcTris: currentVol.srcTriangles,
        res: currentVol.res[0],
        byteLength: currentVol.byteLength,
        isProcedural: currentVol.isProcedural,
        modelLabel: currentVol.label,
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
      getVolumeInfo: () => currentVol ? {
        label: currentVol.label,
        srcTris: currentVol.srcTriangles,
        res: currentVol.res[0],
        byteLength: currentVol.byteLength,
        isProcedural: currentVol.isProcedural,
      } : null,
      dispose() {
        if (gl) {
          if (volTex) gl.deleteTexture(volTex);
          if (rawVolTex) gl.deleteTexture(rawVolTex);
          if (vao) gl.deleteVertexArray(vao);
          if (program) gl.deleteProgram(program);
        }
        root.remove();
      },
    };
  }

  window.VogelleicheSvg3d = {
    MATERIALS,
    COMPARE_MODES,
    createController,
    parseV3D,
    buildProceduralGyroVolume,
    prefilterVolume3D,
  };
})();
