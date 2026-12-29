(() => {
  "use strict";

  const AETHER_SCENES = [
    {
      id: 0,
      name: "Aether Caldera",
      eye: [-8.5, 6.4, 26.5],
      target: [0.5, 8.6, -6.0],
      sunDir: [0.58, 0.56, 0.59],
      exposure: 1.15,
      fovDeg: 52,
      waterLevel: 0.0,
      hasWater: true,
      hasCloudSea: false,
      coneK: 0.012,
      farDist: 320.0,
    },
    {
      id: 1,
      name: "Matterhorn Glacier",
      eye: [-16.0, 16.5, 70.0],
      target: [2.0, 26.0, -24.0],
      sunDir: [0.78, 0.42, 0.46],
      exposure: 1.05,
      fovDeg: 50,
      waterLevel: 1.6,
      hasWater: true,
      hasCloudSea: false,
      coneK: 0.014,
      farDist: 380.0,
    },
    {
      id: 2,
      name: "Solitude Red Canyon",
      eye: [-7.0, 7.6, 44.0],
      target: [1.0, 11.4, -12.0],
      sunDir: [-0.76, 0.32, 0.56],
      exposure: 1.1,
      fovDeg: 54,
      waterLevel: -99.0,
      hasWater: false,
      hasCloudSea: false,
      coneK: 0.013,
      farDist: 340.0,
    },
    {
      id: 3,
      name: "Obsidian Archipelago",
      eye: [-22.0, 22.0, 56.0],
      target: [2.0, 15.0, -10.0],
      sunDir: [0.64, 0.24, -0.73],
      exposure: 1.18,
      fovDeg: 54,
      waterLevel: -99.0,
      hasWater: false,
      hasCloudSea: true,
      coneK: 0.013,
      farDist: 360.0,
    },
    {
      id: 4,
      name: "Nordic Basalt Fjord",
      eye: [6.8, 8.6, 48.0],
      target: [-1.0, 12.2, -24.0],
      sunDir: [-0.68, 0.28, 0.68],
      exposure: 1.24,
      fovDeg: 52,
      waterLevel: 0.0,
      hasWater: true,
      hasCloudSea: false,
      coneK: 0.013,
      farDist: 360.0,
    },
  ];

  // Halton (2, 3) sub-pixel jitter sequence centered around (0, 0).
  const HALTON_JITTER = new Float32Array(16 * 2);
  function halton(index, base) {
    let f = 1.0;
    let r = 0.0;
    let i = index;
    while (i > 0) {
      f /= base;
      r += f * (i % base);
      i = Math.floor(i / base);
    }
    return r;
  }
  for (let i = 0; i < 16; i++) {
    HALTON_JITTER[i * 2] = halton(i + 1, 2) - 0.5;
    HALTON_JITTER[i * 2 + 1] = halton(i + 1, 3) - 0.5;
  }

  function norm3(v) {
    const l = Math.hypot(v[0], v[1], v[2]) || 1.0;
    return [v[0] / l, v[1] / l, v[2] / l];
  }

  function cross3(a, b) {
    return [
      a[1] * b[2] - a[2] * b[1],
      a[2] * b[0] - a[0] * b[2],
      a[0] * b[1] - a[1] * b[0],
    ];
  }

  function sub3(a, b) {
    return [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
  }

  function basisFromYawPitch(yaw, pitch) {
    const cp = Math.cos(pitch);
    const ahead = [
      Math.sin(yaw) * cp,
      Math.sin(pitch),
      -Math.cos(yaw) * cp,
    ];
    const right = norm3(cross3(ahead, [0, 1, 0]));
    const up = norm3(cross3(right, ahead));
    return { ahead, right, up };
  }

  function yawPitchFromLook(eye, target) {
    const d = norm3(sub3(target, eye));
    const yaw = Math.atan2(d[0], -d[2]);
    const pitch = Math.asin(Math.max(-0.98, Math.min(0.98, d[1])));
    return { yaw, pitch };
  }

  // =========================================================================
  // Shared GLSL ES 3.00 Core (Scene SDFs, Noise, Sky, Clouds, PBR, Lighting)
  // =========================================================================
  const GLSL_FULLSCREEN_VERT = `#version 300 es
precision highp float;
out vec2 vUv;
void main() {
  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
  vUv = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}
`;

  const GLSL_COMMON = `#version 300 es
precision highp float;
precision highp int;

uniform vec4 u0;  // eye.xyz, time
uniform vec4 u1;  // right.xyz, tanHalfFov
uniform vec4 u2;  // up.xyz, aspect
uniform vec4 u3;  // ahead.xyz, frameIndex
uniform vec4 u4;  // prevEye.xyz, historyValid
uniform vec4 u5;  // prevRight.xyz, prevTanHalfFov
uniform vec4 u6;  // prevUp.xyz, prevAspect
uniform vec4 u7;  // prevAhead.xyz, taaEnabled
uniform vec4 u8;  // sunDir.xyz, exposure
uniform vec4 u9;  // res.xy, coneRes.xy
uniform vec4 u10; // jitter.xy, prevJitter.xy
uniform vec4 u11; // sceneId, qualityMode (0=ultra,1=fast), tonemapMode (0=AgX,1=ACES), godRaysEnabled

#define PI 3.14159265359

float hash21(vec2 p) {
  p = fract(p * vec2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return fract(p.x * p.y);
}

float hash31(vec3 p) {
  p = fract(p * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yxz + 33.33);
  return fract((p.x + p.y) * p.z);
}

float noise2(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  vec2 u = f * f * (3.0 - 2.0 * f);
  float a = hash21(i);
  float b = hash21(i + vec2(1.0, 0.0));
  float c = hash21(i + vec2(0.0, 1.0));
  float d = hash21(i + vec2(1.0, 1.0));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float noise3(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  vec3 u = f * f * (3.0 - 2.0 * f);
  float n000 = hash31(i + vec3(0.0, 0.0, 0.0));
  float n100 = hash31(i + vec3(1.0, 0.0, 0.0));
  float n010 = hash31(i + vec3(0.0, 1.0, 0.0));
  float n110 = hash31(i + vec3(1.0, 1.0, 0.0));
  float n001 = hash31(i + vec3(0.0, 0.0, 1.0));
  float n101 = hash31(i + vec3(1.0, 0.0, 1.0));
  float n011 = hash31(i + vec3(0.0, 1.0, 1.0));
  float n111 = hash31(i + vec3(1.0, 1.0, 1.0));
  return mix(
    mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
    mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y),
    u.z
  );
}

const mat2 ROT2 = mat2(0.80, -0.60, 0.60, 0.80);

float fbm2(vec2 p, int oct) {
  float v = 0.0;
  float a = 0.5;
  for (int i = 0; i < 6; i++) {
    if (i >= oct) break;
    v += a * noise2(p);
    p = ROT2 * p * 2.03 + vec2(17.1, 31.7);
    a *= 0.5;
  }
  return v;
}

float ridged2(vec2 p, int oct) {
  float v = 0.0;
  float a = 0.5;
  float w = 1.0;
  for (int i = 0; i < 6; i++) {
    if (i >= oct) break;
    float n = 1.0 - abs(noise2(p) * 2.0 - 1.0);
    n = n * n * w;
    w = clamp(n * 1.65, 0.2, 1.0);
    v += a * n;
    p = ROT2 * p * 2.11 + vec2(9.3, 21.7);
    a *= 0.48;
  }
  return v;
}

float fbm3(vec3 p, int oct) {
  float v = 0.0;
  float a = 0.5;
  for (int i = 0; i < 4; i++) {
    if (i >= oct) break;
    v += a * noise3(p);
    p = p * 2.04 + vec3(13.1, 7.7, 19.3);
    a *= 0.5;
  }
  return v;
}

float smin(float a, float b, float k) {
  float h = clamp(0.5 + 0.5 * (b - a) / max(k, 1e-4), 0.0, 1.0);
  return mix(b, a, h) - k * h * (1.0 - h);
}

float smax(float a, float b, float k) {
  return -smin(-a, -b, k);
}

float sdTorus(vec3 p, vec2 t) {
  vec2 q = vec2(length(p.xz) - t.x, p.y);
  return length(q) - t.y;
}

float sdEllipsoid(vec3 p, vec3 r) {
  float k0 = length(p / r);
  float k1 = length(p / (r * r));
  return k0 * (k0 - 1.0) / max(k1, 1e-5);
}

float sdRoundBox(vec3 p, vec3 b, float r) {
  vec3 q = abs(p) - b;
  return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r;
}

float sdCapsule(vec3 p, vec3 a, vec3 b, float r) {
  vec3 pa = p - a;
  vec3 ba = b - a;
  float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-5), 0.0, 1.0);
  return length(pa - ba * h) - r;
}

// =========================================================================
// 5 Procedural AAA Worlds (fastMode=true is strictly <= exact for Pass 1)
// Returns vec2(distance, materialId)
//   mat 0 = rock/cliff, 1 = boulder/basalt, 2 = canyon sandstone, 3 = alpine horn
// =========================================================================
vec2 mapCaldera(vec3 p, bool fast, bool conePad) {
  int oct = fast ? 3 : 5;
  vec2 xz = p.xz;
  float r = length(xz);

  // Glacial lagoon floor rising cleanly into amphitheater caldera walls.
  float basin = smoothstep(24.0, 56.0, r) * 24.0;
  float rimPeak = smoothstep(48.0, 120.0, r) * (34.0 + 30.0 * ridged2(xz * 0.015 + vec2(3.1, 1.7), oct));
  float backRange = smoothstep(28.0, 135.0, -p.z) * (46.0 * ridged2(xz * 0.018 + vec2(7.4, -2.3), oct) + 12.0);
  // Keep front camera corridor & front-right sun notch open so golden sunlight pours onto the arch & lagoon.
  float sunNotch = smoothstep(0.0, 28.0, p.x) * smoothstep(-4.0, 32.0, p.z) * 0.88;
  float frontOpen = 1.0 - max(0.80 * smoothstep(20.0, 48.0, p.z) * exp(-(p.x * p.x) * 0.0009), sunNotch);
  float baseH = -3.8 + (basin + rimPeak) * frontOpen + backRange;
  // Soft undulating hills & shoreline ledges.
  baseH += (fbm2(xz * 0.045 + vec2(1.2, 4.1), oct) - 0.35) * (4.0 + 0.14 * r);
  float dTerr = (p.y - baseH) * 0.54;

  // Monumental cathedral stone arch spanning the turquoise lagoon at z = -6.
  vec3 ap = p - vec3(0.0, 0.8, -6.0);
  float warp = fast ? 0.0 : (fbm3(ap * 0.11, 3) - 0.5) * 3.1 + sin(ap.y * 0.72) * 0.42;
  vec3 arcP = vec3(ap.x * 0.88, (ap.y - 1.5) * 0.82, ap.z * 1.15);
  float dArch = sdTorus(vec3(arcP.x, arcP.z, arcP.y), vec2(16.2, 5.4));
  // Cut arch lower feet below water and sculpt ragged vaulted underside.
  float dUnder = 1.0 - smoothstep(-10.0, 12.0, ap.y);
  float archStrata = fast ? 0.0 : (sin(ap.y * 1.65 + noise2(ap.xz * 0.16) * 2.2) * 0.28);
  dArch = dArch * 0.72 + warp * 0.55 + archStrata;
  // Conservative lower bound ONLY in conePad mode so Pass 1 never misses arch displacement.
  if (conePad) dArch -= 2.4;
  // Anchor twin rocky buttresses dipping cleanly into the lagoon.
  vec3 bpL = p - vec3(-17.8, 3.0, -6.5);
  vec3 bpR = p - vec3(17.8, 3.5, -5.5);
  float buttL = sdEllipsoid(bpL, vec3(7.5, 11.0, 7.2)) * 0.78;
  float buttR = sdEllipsoid(bpR, vec3(8.0, 12.0, 7.5)) * 0.78;
  float dHero = smin(dArch, smin(buttL, buttR, 3.5), 2.8);
  dHero = max(dHero, -sdEllipsoid(p - vec3(0.0, 3.2, -6.0), vec3(11.8, 10.6, 12.0)) + (conePad ? -1.4 : (fast ? 0.0 : warp * 0.28)));
  if (conePad) dHero -= 0.4 * dUnder;

  // Foreground weathered mossy boulders for depth parallax & lagoon reflections.
  float b1 = sdEllipsoid(p - vec3(-12.5, 0.35, 18.5), vec3(4.2, 2.35, 3.3)) * 0.75;
  float b2 = sdEllipsoid(p - vec3(10.8, 0.5, 16.5), vec3(5.0, 2.8, 3.8)) * 0.75;
  float b3 = sdEllipsoid(p - vec3(15.5, 1.0, 6.0), vec3(6.2, 4.2, 5.0)) * 0.75;
  float b4 = sdEllipsoid(p - vec3(-16.0, 0.1, 10.5), vec3(3.4, 1.65, 2.8)) * 0.75;
  float dBoulders = min(min(b1, b2), min(b3, b4));
  if (!fast) {
    dBoulders += (fbm3(p * 0.35, 2) - 0.5) * 0.95;
  } else if (conePad) {
    dBoulders -= 0.85;
  }

  float d = smin(dTerr, dHero, 2.6);
  float mat = (dBoulders < d) ? 1.0 : 0.0;
  d = smin(d, dBoulders, 1.0);
  if (conePad) d -= 1.35;
  return vec2(d, mat);
}

vec2 mapMatterhorn(vec3 p, bool fast, bool conePad) {
  int oct = fast ? 3 : 6;
  vec2 xz = p.xz;

  // Alpine tarn basin in front foreground.
  float tarn = exp(-dot(xz - vec2(-4.0, 32.0), xz - vec2(-4.0, 32.0)) * 0.0014);
  float valley = smoothstep(10.0, 88.0, abs(xz.x)) * 22.0;
  float base = 4.0 - tarn * 7.8 + valley * 0.85;

  // Iconic pyramidal Matterhorn centerpiece at (3, 0, -24).
  vec2 hp = xz - vec2(3.0, -24.0);
  float hd = length(hp);
  // 4 sculpted sharp arête ridges rotated slightly for dramatic silhouette.
  float ang = atan(hp.y, hp.x) + 0.38;
  float ridgeStar = 0.78 + 0.24 * pow(abs(cos(ang * 2.0)), 1.35);
  float hornH = max(0.0, 72.0 - hd * 1.18 * ridgeStar);
  hornH = pow(max(hornH / 72.0, 0.0), 1.32) * 72.0;
  // Subtle dramatic curved horn hook at summit.
  float hook = smoothstep(28.0, 68.0, hornH) * 10.0;
  hornH += hook * 0.28 * sin(hp.x * 0.07 + 0.5);

  // Flanking glaciated alpine peaks.
  float pL = max(0.0, 56.0 - length(xz - vec2(-58.0, -56.0)) * 0.88);
  float pR = max(0.0, 52.0 - length(xz - vec2(62.0, -64.0)) * 0.86);
  float pFar = max(0.0, 64.0 - length(xz - vec2(-22.0, -118.0)) * 0.65);

  float peaks = max(max(hornH, pFar), max(pL, pR));
  float crag = ridged2(xz * 0.024 + vec2(2.7, -4.1), oct) * (4.0 + peaks * 0.26);
  float micro = fast ? 0.0 : (fbm2(xz * 0.09, 3) - 0.5) * 3.8;
  float h = base + peaks + crag * (1.0 - tarn * 0.7) + micro * (1.0 - tarn * 0.8);

  float d = (p.y - h) * 0.44;
  // Glacial shoreline boulders.
  float b1 = sdEllipsoid(p - vec3(-16.0, 1.8, 38.0), vec3(4.5, 2.1, 3.4)) * 0.72;
  float b2 = sdEllipsoid(p - vec3(14.0, 1.7, 30.0), vec3(5.2, 2.4, 3.8)) * 0.72;
  float dB = min(b1, b2);
  if (!fast) {
    dB += (fbm3(p * 0.36, 2) - 0.5) * 0.85;
  } else if (conePad) {
    dB -= 1.65;
  }
  float mat = (dB < d) ? 1.0 : 3.0;
  d = smin(d, dB, 0.9);
  if (conePad) d -= 1.1;
  return vec2(d, mat);
}

vec2 mapCanyon(vec3 p, bool fast, bool conePad) {
  int oct = fast ? 3 : 5;
  vec2 xz = p.xz;

  // Sweeping desert dune floor.
  float dune = sin(xz.x * 0.09 + noise2(xz * 0.04) * 3.0) * 1.15 + fbm2(xz * 0.035, oct) * 2.8;
  // Stepped Navajo canyon walls enclosing a central wash.
  float corridor = abs(xz.x + sin(xz.y * 0.032) * 8.0);
  float wall = smoothstep(14.0, 48.0, corridor);
  float terrRaw = wall * (32.0 + 18.0 * fbm2(xz * 0.02 + vec2(4.2, 1.1), oct));
  // Terraced flat-topped sandstone mesas!
  float terrace = floor(terrRaw / 6.5) * 6.5 + smoothstep(0.15, 0.85, fract(terrRaw / 6.5)) * 6.5;
  float h = dune + mix(terrRaw, terrace, 0.68);
  // Distant monumental mesa butte.
  float butteD = length((xz - vec2(12.0, -96.0)) * vec2(0.75, 1.15));
  float butteH = (1.0 - smoothstep(18.0, 32.0, butteD)) * 42.0;
  h = max(h, butteH);

  float d = (p.y - h) * 0.52;

  // Iconic twin carved desert sandstone arch framing the sun corridor.
  vec3 ap = p - vec3(-1.5, 2.2, -10.0);
  float dArch = sdTorus(vec3(ap.x * 0.92, ap.z * 1.25, (ap.y - 2.2) * 0.82), vec2(14.5, 3.8)) * 0.72;
  float pillarL = sdRoundBox(p - vec3(-16.5, 8.0, -10.0), vec3(4.5, 11.0, 5.2), 1.6);
  float pillarR = sdRoundBox(p - vec3(14.5, 7.5, -10.0), vec3(5.0, 10.5, 5.5), 1.8);
  float heroArch = smin(dArch, min(pillarL, pillarR), 2.8);
  if (!fast) {
    float strata = sin(p.y * 2.1 + noise2(p.xz * 0.14) * 2.0) * 0.32;
    heroArch += (fbm3(p * 0.14, 3) - 0.5) * 2.1 + strata;
  } else if (conePad) {
    heroArch -= 1.8;
  }

  // Secondary smaller canyon bridge further back.
  vec3 ap2 = p - vec3(10.0, 5.5, -42.0);
  float arch2 = sdTorus(vec3(ap2.x * 0.85, ap2.z * 1.2, ap2.y * 0.9), vec2(11.5, 2.8)) * 0.75;
  if (conePad) arch2 -= 1.2;

  // Scattered red-rock boulders.
  float rb1 = sdEllipsoid(p - vec3(-9.0, 1.3, 22.0), vec3(3.4, 2.1, 2.8)) * 0.76;
  float rb2 = sdEllipsoid(p - vec3(11.5, 1.8, 16.0), vec3(4.2, 2.6, 3.2)) * 0.76;
  float dRocks = min(rb1, rb2);
  if (!fast) dRocks += (fbm3(p * 0.35, 2) - 0.5) * 0.7; else if (conePad) dRocks -= 0.6;

  d = smin(d, min(heroArch, arch2), 2.2);
  d = smin(d, dRocks, 0.9);
  if (conePad) d -= 1.55;
  return vec2(d, 2.0);
}

float sdFloatingIsland(vec3 p, vec3 center, vec3 rad, float rootLen, bool fast, bool conePad) {
  vec3 q = p - center;
  // Flat mossy crown.
  float top = sdEllipsoid(vec3(q.x, max(q.y, 0.0) * 2.1, q.z), rad);
  // Inverted tapering rocky spire underside.
  float taper = clamp(1.0 + q.y / max(rootLen, 1.0), 0.14, 1.0);
  float body = length(q.xz / (rad.xz * taper)) - 1.0;
  float bottom = max(body * min(rad.x, rad.z) * 0.72, -q.y - rootLen);
  float d = max(top, bottom);
  if (q.y < 0.0) {
    d = smin(top, max(length(q.xz / (rad.xz * taper)) * min(rad.x, rad.z) * 0.7 - min(rad.x, rad.z) * 0.7, -q.y - rootLen), 2.2);
    // Cleanly carve spire silhouette with vertical basalt ridges.
    float ang = atan(q.z, q.x);
    d += sin(ang * 5.0 + center.x) * 0.45 * clamp(-q.y / rootLen, 0.0, 1.0);
  }
  if (!fast) {
    d += (fbm3(p * 0.12, 3) - 0.5) * 2.4;
  } else if (conePad) {
    d -= 1.85;
  }
  return d * 0.68;
}

vec2 mapArchipelago(vec3 p, bool fast, bool conePad) {
  // Main central monolith spire island.
  float i0 = sdFloatingIsland(p, vec3(0.0, 18.0, -8.0), vec3(13.5, 5.5, 11.5), 24.0, fast, conePad);
  // Side sanctuary island linked by a natural basalt arch bridge.
  float i1 = sdFloatingIsland(p, vec3(24.0, 14.5, -2.0), vec3(8.5, 4.2, 7.8), 18.0, fast, conePad);
  float i2 = sdFloatingIsland(p, vec3(-22.0, 22.0, -24.0), vec3(9.5, 4.8, 8.2), 20.0, fast, conePad);
  float i3 = sdFloatingIsland(p, vec3(8.0, 26.0, -48.0), vec3(12.0, 5.5, 10.0), 26.0, fast, conePad);
  // Smaller floating rock shards catching golden rim light.
  float s1 = sdFloatingIsland(p, vec3(-11.0, 13.0, 16.0), vec3(3.4, 2.2, 3.0), 7.5, fast, conePad);
  float s2 = sdFloatingIsland(p, vec3(14.0, 23.0, 10.0), vec3(2.8, 1.8, 2.6), 6.5, fast, conePad);
  float s3 = sdFloatingIsland(p, vec3(-5.0, 29.0, 12.0), vec3(2.2, 1.4, 2.0), 5.0, fast, conePad);
  // Natural basalt arch bridge connecting main island & side sanctuary.
  float brArc = 2.8 * sin(clamp((p.x - 9.5) / 8.0, 0.0, 1.0) * PI);
  float bridge = abs(p.y - (15.2 + brArc * 0.45)) - 1.1;
  bridge = max(bridge, sdCapsule(p, vec3(9.5, 16.2, -5.0), vec3(17.5, 14.2, -2.5), 2.8));
  if (!fast) bridge += (fbm3(p * 0.35, 2) - 0.5) * 0.6; else if (conePad) bridge -= 0.5;

  float d = min(min(min(i0, i1), min(i2, i3)), min(min(s1, s2), s3));
  d = smin(d, bridge, 1.6);
  if (conePad) d -= 0.6;
  return vec2(d, 1.0);
}

vec2 mapFjord(vec3 p, bool fast, bool conePad) {
  int oct = fast ? 3 : 5;
  vec2 xz = p.xz;
  // Winding dramatic fjord channel around x = sin(z * 0.025) * 10.
  float chan = abs(xz.x - sin(xz.y * 0.024) * 9.0);
  float wall = smoothstep(11.0, 28.0, chan);
  float cliffH = wall * (36.0 + 26.0 * ridged2(xz * 0.019 + vec2(5.1, -2.2), oct));
  // Distant misty interlocking headlands framing the horizon.
  float headland = smoothstep(35.0, 110.0, -p.z) * (28.0 + 22.0 * fbm2(xz * 0.025, oct));
  float h = -5.5 + cliffH + headland;
  // Subtle columnar vertical fluting along sheer basalt cliff walls.
  float flute = fast ? 0.0 : sin(xz.x * 1.9 + xz.y * 0.9) * 0.38 * wall * (1.0 - smoothstep(26.0, 42.0, p.y));
  float d = (p.y - h) * 0.48 + flute * 0.35;

  // Dramatic volcanic sea stacks rising straight out of the dark fjord.
  float st1 = sdCapsule(p, vec3(-7.5, -2.0, -10.0), vec3(-7.0, 22.0, -10.5), 4.4);
  float st2 = sdCapsule(p, vec3(10.5, -2.0, -24.0), vec3(10.0, 27.0, -23.0), 5.2);
  float st3 = sdCapsule(p, vec3(-16.0, -2.0, -48.0), vec3(-15.5, 34.0, -47.0), 6.5);
  float st4 = sdCapsule(p, vec3(5.5, -2.0, 14.0), vec3(5.5, 6.2, 14.0), 2.8);
  float dStacks = min(min(st1, st2), min(st3, st4));
  // Taper sea stack tops flat with basalt column grooves.
  if (!fast) {
    dStacks += (fbm3(p * 0.22, 3) - 0.5) * 1.6 + sin(p.x * 2.3 + p.z * 2.3) * 0.34;
  } else if (conePad) {
    dStacks -= 1.45;
  }

  float mat = (dStacks < d) ? 1.0 : 0.0;
  d = smin(d, dStacks, 1.8);
  if (conePad) d -= 1.35;
  return vec2(d, mat);
}

vec2 mapSceneEx(vec3 p, bool fast, bool conePad) {
  int sc = int(u11.x + 0.5);
  if (sc == 1) return mapMatterhorn(p, fast, conePad);
  if (sc == 2) return mapCanyon(p, fast, conePad);
  if (sc == 3) return mapArchipelago(p, fast, conePad);
  if (sc == 4) return mapFjord(p, fast, conePad);
  return mapCaldera(p, fast, conePad);
}

vec2 mapScene(vec3 p, bool fast) {
  return mapSceneEx(p, fast, false);
}

float getWaterLevel() {
  int sc = int(u11.x + 0.5);
  if (sc == 0 || sc == 4) return 0.0;
  if (sc == 1) return 1.6;
  return -999.0;
}

float getFarDist() {
  int sc = int(u11.x + 0.5);
  if (sc == 1) return 380.0;
  if (sc == 3 || sc == 4) return 360.0;
  if (sc == 2) return 340.0;
  return 320.0;
}

// =========================================================================
// Nishita-Style Physically Based Rayleigh + Mie Atmospheric Sky
// =========================================================================
vec3 evalSky(vec3 rd, vec3 sunDir, int sc) {
  float mu = dot(rd, sunDir);
  float elev = clamp(rd.y, -0.05, 1.0);
  float sunElev = clamp(sunDir.y, -0.1, 1.0);
  float golden = 1.0 - smoothstep(0.02, 0.48, sunElev);

  vec3 zenithCol = mix(vec3(0.08, 0.24, 0.62), vec3(0.09, 0.16, 0.44), golden);
  vec3 horizonCol = mix(vec3(0.46, 0.66, 0.90), vec3(1.15, 0.62, 0.30), golden);

  if (sc == 1) {
    zenithCol = vec3(0.06, 0.22, 0.68);
    horizonCol = vec3(0.58, 0.78, 0.98);
  } else if (sc == 2) {
    zenithCol = vec3(0.11, 0.26, 0.60);
    horizonCol = vec3(1.22, 0.72, 0.42);
  } else if (sc == 3) {
    zenithCol = vec3(0.07, 0.10, 0.30);
    horizonCol = vec3(1.45, 0.56, 0.24);
  } else if (sc == 4) {
    zenithCol = vec3(0.05, 0.12, 0.28);
    horizonCol = vec3(0.76, 0.46, 0.38);
  }

  // Optical depth Rayleigh curve from zenith to horizon.
  float hCurve = pow(max(1.0 - max(elev, 0.0), 0.0), 3.4);
  vec3 sky = mix(zenithCol, horizonCol, hCurve);

  // Henyey-Greenstein Mie forward scattering glow around the sun.
  float g = 0.76;
  float mie = (1.0 - g * g) / pow(max(1.0 + g * g - 2.0 * g * mu, 1e-4), 1.5);
  vec3 sunTint = mix(vec3(1.0, 0.94, 0.84), vec3(1.35, 0.68, 0.30), golden);
  sky += sunTint * mie * 0.095 * (0.45 + 0.55 * hCurve);

  // Crisp glowing solar disc with limb softening.
  float sunDisc = smoothstep(0.99915, 0.99968, mu);
  float sunHalo = pow(max(mu, 0.0), 64.0) * 0.9;
  sky += sunTint * (sunDisc * 22.0 + sunHalo);

  // Subtle warm atmospheric belt opposite sun.
  float anti = smoothstep(0.0, 0.5, -mu) * hCurve * golden;
  sky += vec3(0.28, 0.16, 0.24) * anti;
  return max(sky, vec3(0.0));
}

// Crisp fog-scatter color WITHOUT the solar disc blowout (eliminates milky halo washout).
vec3 evalFogSky(vec3 rd, vec3 sunDir, int sc) {
  float mu = max(dot(rd, sunDir), 0.0);
  float elev = clamp(rd.y, 0.0, 1.0);
  float golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, -0.1, 1.0));
  vec3 zenithCol = mix(vec3(0.08, 0.22, 0.56), vec3(0.09, 0.14, 0.36), golden);
  vec3 horizonCol = mix(vec3(0.38, 0.54, 0.78), vec3(0.76, 0.42, 0.24), golden);
  if (sc == 1) {
    zenithCol = vec3(0.06, 0.20, 0.60);
    horizonCol = vec3(0.46, 0.64, 0.86);
  } else if (sc == 2) {
    zenithCol = vec3(0.10, 0.22, 0.50);
    horizonCol = vec3(0.82, 0.46, 0.26);
  } else if (sc == 3) {
    zenithCol = vec3(0.07, 0.10, 0.26);
    horizonCol = vec3(0.95, 0.40, 0.18);
  } else if (sc == 4) {
    zenithCol = vec3(0.05, 0.11, 0.24);
    horizonCol = vec3(0.48, 0.32, 0.30);
  }
  float hCurve = pow(max(1.0 - elev, 0.0), 3.0);
  vec3 fog = mix(zenithCol, horizonCol, hCurve);
  vec3 sunTint = mix(vec3(1.0, 0.92, 0.80), vec3(1.15, 0.58, 0.26), golden);
  fog += sunTint * pow(mu, 6.0) * 0.18 * (0.35 + 0.65 * hCurve);
  return max(fog, vec3(0.0));
}

// Fast 3D Worley/Voronoi F2-F1 cellular angular rock fracture (evaluated ONLY at final surface hit).
vec3 hash33(vec3 p) {
  p = fract(p * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yxz + 33.33);
  return fract((p.xxy + p.yxx) * p.zyx);
}

float voronoiCracks(vec3 p) {
  vec3 n = floor(p);
  vec3 f = fract(p);
  float d1 = 8.0;
  float d2 = 8.0;
  for (int k = 0; k < 2; k++) {
    for (int j = 0; j < 2; j++) {
      for (int i = 0; i < 2; i++) {
        vec3 g = vec3(float(i), float(j), float(k)) - 0.5;
        vec3 o = hash33(n + g + 0.5);
        vec3 r = g + o * 0.88 - f + 0.5;
        float d = dot(r, r);
        if (d < d1) {
          d2 = d1;
          d1 = d;
        } else if (d < d2) {
          d2 = d;
        }
      }
    }
  }
  return clamp(sqrt(max(d2, 0.0)) - sqrt(max(d1, 0.0)), 0.0, 1.0);
}

// =========================================================================
// Volumetric 2-Layer FBM Clouds (Beer-Powder + Silver Lining)
// =========================================================================
float cloudDensity(vec3 p, float time, int sc) {
  vec2 drift = vec2(time * 1.45, time * 0.62);
  vec2 uv = p.xz * 0.0068 + drift * 0.004;
  float base = fbm2(uv, 4);
  float detail = noise2(uv * 3.7 - drift * 0.012);
  float coverage = (sc == 1) ? 0.52 : (sc == 4) ? 0.44 : 0.48;
  float h = clamp((p.y - 48.0) / 34.0, 0.0, 1.0);
  float shape = sin(h * PI);
  float d = smoothstep(coverage, coverage + 0.30, base * 0.78 + detail * 0.26) * shape;
  return d * 1.25;
}

vec4 raymarchClouds(vec3 ro, vec3 rd, vec3 sunDir, float time, int sc, int steps) {
  if (rd.y < 0.025) return vec4(0.0);
  float t0 = (48.0 - ro.y) / rd.y;
  float t1 = (82.0 - ro.y) / rd.y;
  if (t1 < 0.0) return vec4(0.0);
  t0 = max(t0, 0.0);
  t1 = min(t1, 460.0);
  if (t1 <= t0) return vec4(0.0);

  float dt = (t1 - t0) / float(steps);
  float t = t0 + dt * hash21(rd.xz * 811.3 + fract(time));
  float trans = 1.0;
  vec3 accum = vec3(0.0);
  float mu = dot(rd, sunDir);
  float golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  vec3 sunCol = mix(vec3(1.15, 1.04, 0.90), vec3(1.65, 0.78, 0.36), golden);
  vec3 ambCol = mix(vec3(0.30, 0.42, 0.62), vec3(0.38, 0.30, 0.38), golden);

  // Henyey-Greenstein silver lining phase.
  float phase = mix(0.28, 1.35, pow(max(mu * 0.5 + 0.5, 0.0), 4.0));

  for (int i = 0; i < 24; i++) {
    if (i >= steps || trans < 0.03) break;
    vec3 p = ro + rd * t;
    float d = cloudDensity(p, time, sc);
    if (d > 0.01) {
      float ds = cloudDensity(p + sunDir * 12.0, time, sc);
      float ds2 = cloudDensity(p + sunDir * 28.0, time, sc);
      float optical = (ds * 1.4 + ds2 * 0.8);
      // Beer-Powder multiple scattering approximation for bright sunlit cumulus edges.
      float beer = exp(-optical * 2.1);
      float powder = 1.0 - exp(-d * 4.5);
      float light = beer * (0.45 + 0.95 * powder) * phase;
      vec3 c = sunCol * light * 1.6 + ambCol * (0.55 + 0.45 * clamp((p.y - 48.0) / 34.0, 0.0, 1.0));
      float stepTrans = exp(-d * dt * 0.055);
      accum += trans * (1.0 - stepTrans) * c;
      trans *= stepTrans;
    }
    t += dt;
  }
  float fade = smoothstep(0.025, 0.16, rd.y);
  return vec4(accum * fade, (1.0 - trans) * fade);
}

// Golden glowing volumetric cloud sea below the Obsidian Archipelago.
vec4 raymarchCloudSea(vec3 ro, vec3 rd, vec3 sunDir, float time, int steps) {
  if (rd.y >= -0.01) return vec4(0.0);
  float t0 = max((2.0 - ro.y) / rd.y, 0.0);
  float t1 = min((-18.0 - ro.y) / rd.y, 320.0);
  if (t1 <= t0) return vec4(0.0);

  float dt = (t1 - t0) / float(steps);
  float t = t0 + dt * hash21(rd.xz * 419.7 + fract(time));
  float trans = 1.0;
  vec3 accum = vec3(0.0);
  float mu = max(dot(rd, sunDir), 0.0);
  vec3 sunCol = vec3(1.85, 0.88, 0.34);
  vec3 deepCol = vec3(0.22, 0.16, 0.32);

  for (int i = 0; i < 20; i++) {
    if (i >= steps || trans < 0.04) break;
    vec3 p = ro + rd * t;
    vec2 uv = p.xz * 0.011 + vec2(time * 0.012, time * 0.005);
    float n = fbm2(uv, 4);
    float top = -1.5 + n * 5.8;
    float d = (1.0 - smoothstep(top - 3.5, top + 2.5, p.y)) * 0.85;
    if (d > 0.01) {
      float h = clamp((p.y + 12.0) / 16.0, 0.0, 1.0);
      vec3 c = mix(deepCol, sunCol * (0.65 + 1.15 * pow(mu, 4.0)), h * h);
      float st = exp(-d * dt * 0.12);
      accum += trans * (1.0 - st) * c;
      trans *= st;
    }
    t += dt;
  }
  return vec4(accum, 1.0 - trans);
}
`;

  // =========================================================================
  // PASS 1 — Quarter-Res Conservative Cone-March
  // Stores (tSafe, tMax, cloudMask, 1.0)
  // =========================================================================
  const GLSL_PASS1_FRAG = GLSL_COMMON + `
in vec2 vUv;
out vec4 fragColor;

void main() {
  int sc = int(u11.x + 0.5);
  bool isFast = u11.y > 0.5;
  vec2 ndc = (gl_FragCoord.xy / u9.zw) * 2.0 - 1.0;
  vec3 eye = u0.xyz;
  vec3 right = u1.xyz;
  vec3 up = u2.xyz;
  vec3 ahead = u3.xyz;
  float tanHalfFov = u1.w;
  float aspect = u2.w;
  vec3 rd = normalize(ahead + right * (ndc.x * aspect * tanHalfFov) + up * (ndc.y * tanHalfFov));

  float farDist = getFarDist();
  float waterY = getWaterLevel();
  float maxWaterT = (rd.y < -0.001 && waterY > -100.0 && eye.y > waterY)
    ? (waterY - eye.y) / rd.y
    : farDist;
  float marchLimit = min(farDist, maxWaterT + 2.0);

  // Conservative cone angle strictly covers a 4x4 full-res pixel tile!
  float coneK = (2.0 * tanHalfFov / max(u9.w, 1.0)) * 0.92;
  int maxSteps = isFast ? 42 : 68;
  float t = 0.05;
  float tSafe = marchLimit;

  for (int i = 0; i < 68; i++) {
    if (i >= maxSteps || t >= marchLimit) break;
    float d = mapSceneEx(eye + rd * t, true, true).x;
    float coneR = t * coneK + 0.18;
    if (d <= coneR) {
      tSafe = max(0.0, t - coneR * 1.45 - 0.55);
      break;
    }
    t += max(d * 0.70, coneR * 0.45);
  }

  float tWater = (rd.y < -0.001 && waterY > -100.0 && eye.y > waterY)
    ? (waterY - eye.y) / rd.y
    : farDist;
  tSafe = min(tSafe, max(0.0, tWater - 1.0));
  float cloudMask = (rd.y > 0.02 || (sc == 3 && rd.y < -0.01)) ? 1.0 : 0.0;
  fragColor = vec4(tSafe, marchLimit, cloudMask, 1.0);
}
`;

  // =========================================================================
  // PASS 2 — Full-Res Exact Sub-mm SDF Convergence + AAA Photorealistic Shading
  // Outputs linear HDR rgb + camera tHit in alpha
  // =========================================================================
  const GLSL_PASS2_FRAG = GLSL_COMMON + `
uniform sampler2D uConeTex;
in vec2 vUv;
out vec4 fragColor;

vec3 calcNormal(vec3 p, float t) {
  float e = max(0.0012, 0.00055 * t);
  vec2 k = vec2(1.0, -1.0);
  vec3 n = k.xyy * mapScene(p + k.xyy * e, false).x +
           k.yyx * mapScene(p + k.yyx * e, false).x +
           k.yxy * mapScene(p + k.yxy * e, false).x +
           k.xxx * mapScene(p + k.xxx * e, false).x;
  return normalize(n + vec3(1e-7));
}

// Organic geological surface detail: domain-warped fault veins + 70% ridged crags/strata, strictly masked to exposed rock.
vec2 surfaceDetail(vec3 p, int sc, float rockMask) {
  float freq = (sc == 2) ? 0.85 : 1.05;
  vec3 warp = (vec3(
    fbm2(p.yz * 0.45, 2),
    fbm2(p.zx * 0.45 + vec2(3.1, 1.7), 2),
    fbm2(p.xy * 0.45 + vec2(7.4, 2.3), 2)
  ) - 0.5) * 1.45;
  float vc = voronoiCracks((p + warp) * freq);
  float crack = (1.0 - smoothstep(0.0, 0.16, vc)) * 0.30;
  float crag = ridged2(p.xz * 0.92 + vec2(p.y * 0.35, -p.y * 0.25), 3);
  float strata = sin(p.y * ((sc == 2) ? 5.8 : 4.1) + noise2(p.xz * 0.38) * 2.4) * 0.18;
  float rockH = (crag * 0.52 + strata) * 0.70 - crack;
  // Soft organic meadow / wind-sculpted snow micro-drift (zero cracks on vegetation or snow!).
  float softH = (noise2(p.xz * 1.85 + warp.xz * 0.6) - 0.5) * 0.06;
  return vec2(mix(softH, rockH, rockMask), vc);
}

// Distance-attenuated geological normal perturbation (rock veins ONLY on exposed rock!).
vec3 microBump(vec3 p, vec3 n, float t, int sc, float rockMask, out float crackAO) {
  float att = 1.0 - smoothstep(14.0, 90.0, t);
  if (att <= 0.01) {
    crackAO = 1.0;
    return n;
  }
  float e = 0.032 + 0.0005 * t;
  vec2 s0 = surfaceDetail(p, sc, rockMask);
  float subtleCrack = smoothstep(0.0, 0.14, s0.y) * 0.34 + 0.66;
  crackAO = mix(1.0, subtleCrack, clamp(rockMask * att, 0.0, 1.0));
  float hx = surfaceDetail(p + vec3(e, 0.0, 0.0), sc, rockMask).x;
  float hy = surfaceDetail(p + vec3(0.0, e, 0.0), sc, rockMask).x;
  float hz = surfaceDetail(p + vec3(0.0, 0.0, e), sc, rockMask).x;
  vec3 g = (vec3(hx, hy, hz) - s0.x) / e;
  float strength = mix(0.16, (sc == 2) ? 0.42 : 0.38, rockMask);
  return normalize(n - (g - n * dot(g, n)) * (strength * att));
}

// Soft penumbra raymarched sun shadow using coarse 3-octave SDF.
float softShadow(vec3 ro, vec3 rd, float maxT, int steps) {
  float res = 1.0;
  float t = 0.45;
  float ph = 1e10;
  float k = 12.0;
  for (int i = 0; i < 14; i++) {
    if (i >= steps || t > maxT) break;
    float h = mapScene(ro + rd * t, true).x;
    if (h < 0.01) return 0.0;
    float y = h * h / (2.0 * ph);
    float d = sqrt(max(h * h - y * y, 0.0));
    res = min(res, k * d / max(0.001, t - y));
    ph = h;
    t += clamp(h * 1.15, 0.28, 3.6);
  }
  return clamp(res, 0.0, 1.0);
}

// Fast 4-tap multi-scale ambient occlusion using coarse SDF.
float calcAO(vec3 p, vec3 n) {
  float occ = 0.0;
  float sca = 1.0;
  for (int i = 1; i <= 4; i++) {
    float h = 0.18 + 0.42 * float(i * i) * 0.30;
    float d = mapScene(p + n * h, true).x;
    occ += (h - d) * sca;
    sca *= 0.68;
  }
  return clamp(1.0 - 1.65 * occ, 0.04, 1.0);
}

// Triplanar procedural PBR material system.
struct MatInfo {
  vec3 albedo;
  float roughness;
  float spec;
  float snowMask;
  float rockMask;
};

MatInfo evalMaterial(vec3 p, vec3 geomN, float matId, int sc, float waterY) {
  vec3 bw = abs(geomN);
  bw = pow(max(bw, vec3(1e-4)), vec3(4.0));
  bw /= (bw.x + bw.y + bw.z);

  // Triplanar strata & micro-fracture grain.
  float grainXY = ridged2(p.xy * 0.72, 4);
  float grainYZ = ridged2(p.zy * 0.72, 4);
  float grainXZ = ridged2(p.xz * 0.72, 4);
  float grain = grainXY * bw.z + grainYZ * bw.x + grainXZ * bw.y;
  float cracks = ridged2(p.xz * 0.48 + vec2(0.0, p.y * 0.52), 4);
  float speckle = hash31(floor(p * 14.0));

  float strataCoord = p.y * ((sc == 2) ? 1.45 : 1.05) + grain * 1.35;
  float strata = 0.5 + 0.5 * sin(strataCoord * 3.14159);
  float fineStrata = 0.5 + 0.5 * sin(strataCoord * 10.5 + cracks * 2.4);
  float upDot = clamp(geomN.y, 0.0, 1.0);

  MatInfo m;
  m.snowMask = 0.0;
  m.rockMask = 1.0;

  if (sc == 2) {
    // Navajo stratified red-ochre sandstone (matte fractured desert rock).
    vec3 c1 = vec3(0.36, 0.10, 0.05);
    vec3 c2 = vec3(0.62, 0.24, 0.10);
    vec3 c3 = vec3(0.76, 0.48, 0.28);
    vec3 rock = mix(c1, c2, strata);
    rock = mix(rock, c3, fineStrata * 0.42);
    float varnish = smoothstep(0.45, 0.85, noise2(vec2(p.x * 0.45 + p.z * 0.45, p.y * 0.06)));
    rock *= mix(1.0, 0.52, varnish * (1.0 - upDot));
    vec3 sand = vec3(0.68, 0.42, 0.24) * (0.86 + 0.22 * noise2(p.xz * 0.65));
    float sandMask = smoothstep(0.76, 0.94, upDot) * (1.0 - smoothstep(12.0, 26.0, p.y));
    m.albedo = mix(rock, sand, sandMask);
    m.roughness = mix(0.88, 0.95, sandMask);
    m.spec = 0.025;
    m.rockMask = 1.0 - sandMask;
  } else if (sc == 1) {
    // Matterhorn dark fractured granite + soft alpine meadow + smooth wind-carved snow.
    vec3 rock = mix(vec3(0.08, 0.085, 0.10), vec3(0.24, 0.23, 0.22), grain * 0.72 + fineStrata * 0.28);
    rock *= (0.72 + 0.36 * cracks) * (0.90 + 0.18 * speckle);
    float mNoise = noise2(p.xz * 0.85);
    vec3 meadow = mix(vec3(0.08, 0.19, 0.048), vec3(0.19, 0.29, 0.08), mNoise);
    float grassM = smoothstep(0.58, 0.86, upDot) * (1.0 - smoothstep(12.0, 22.0, p.y));
    vec3 baseCol = mix(rock, meadow, grassM);
    float snowAlt = smoothstep(18.0, 32.0, p.y + (grain - 0.5) * 9.0);
    float snowSlope = smoothstep(0.32, 0.66, upDot + (grain - 0.45) * 0.28);
    float snow = clamp(snowAlt * snowSlope + smoothstep(46.0, 62.0, p.y) * smoothstep(0.18, 0.45, upDot), 0.0, 1.0);
    vec3 snowCol = vec3(0.89, 0.93, 0.98) * (0.95 + 0.06 * mNoise);
    m.albedo = mix(baseCol, snowCol, snow);
    m.roughness = mix(mix(0.88, 0.94, grassM), 0.52, snow);
    m.spec = mix(0.03, 0.08, snow);
    m.snowMask = snow;
    m.rockMask = (1.0 - snow) * (1.0 - grassM);
  } else if (sc == 3) {
    // Obsidian fractured matte basalt + golden-lit emerald island crowns.
    vec3 basalt = mix(vec3(0.04, 0.042, 0.055), vec3(0.14, 0.13, 0.16), grain * 0.65 + fineStrata * 0.35);
    basalt *= (0.68 + 0.40 * cracks) * (0.90 + 0.16 * speckle);
    float tNoise = noise2(p.xz * 0.9);
    vec3 turf = mix(vec3(0.07, 0.20, 0.05), vec3(0.22, 0.31, 0.08), tNoise);
    float topMask = smoothstep(0.58, 0.84, upDot) * smoothstep(10.0, 18.0, p.y);
    m.albedo = mix(basalt, turf, topMask);
    m.roughness = mix(0.82, 0.93, topMask);
    m.spec = mix(0.035, 0.025, topMask);
    m.rockMask = 1.0 - topMask;
  } else if (sc == 4) {
    // Nordic dark columnar basalt + emerald tundra caps.
    vec3 basalt = mix(vec3(0.045, 0.05, 0.065), vec3(0.15, 0.16, 0.19), grain * 0.6 + fineStrata * 0.4);
    basalt *= (0.70 + 0.36 * cracks) * (0.90 + 0.16 * speckle);
    float tNoise = noise2(p.xz * 0.85);
    vec3 tundra = mix(vec3(0.07, 0.19, 0.065), vec3(0.18, 0.28, 0.085), tNoise);
    float topMask = smoothstep(0.60, 0.86, upDot) * smoothstep(5.0, 15.0, p.y);
    m.albedo = mix(basalt, tundra, topMask);
    m.roughness = mix(0.85, 0.94, topMask);
    m.spec = 0.03;
    m.rockMask = 1.0 - topMask;
  } else {
    // Aether Caldera: matte fractured granite/sandstone + soft alpine moss + smooth snow peaks.
    vec3 darkGranite = vec3(0.11, 0.105, 0.11);
    vec3 warmRock = mix(vec3(0.28, 0.21, 0.15), vec3(0.46, 0.34, 0.24), strata);
    vec3 rock = mix(darkGranite, warmRock, 0.36 + 0.64 * fineStrata);
    rock *= (0.68 + 0.38 * cracks) * (0.88 + 0.20 * speckle);
    float mNoise = noise2(p.xz * 0.85);
    vec3 moss = mix(vec3(0.075, 0.20, 0.055), vec3(0.185, 0.29, 0.08), mNoise);
    float mossMask = smoothstep(0.56, 0.84, upDot) * (1.0 - smoothstep(18.0, 34.0, p.y)) * smoothstep(0.45, 1.5, p.y - waterY);
    if (matId > 0.5) mossMask = max(mossMask, smoothstep(0.46, 0.76, upDot) * 0.86);
    vec3 col = mix(rock, moss, mossMask);
    float snow = smoothstep(32.0, 50.0, p.y + (grain - 0.5) * 10.0) * smoothstep(0.26, 0.60, upDot);
    col = mix(col, vec3(0.90, 0.93, 0.98) * (0.95 + 0.06 * mNoise), snow);
    m.albedo = col;
    m.roughness = mix(mix(0.86, 0.94, mossMask), 0.52, snow);
    m.spec = mix(0.028, 0.08, snow);
    m.snowMask = snow;
    m.rockMask = (1.0 - snow) * (1.0 - mossMask);
  }

  // Tight wet shoreline band strictly right at the waterline (no glossy plastic boulders!).
  if (waterY > -100.0) {
    float wet = 1.0 - smoothstep(waterY - 0.15, waterY + 0.72, p.y);
    m.albedo *= mix(1.0, 0.42, wet);
    m.roughness = mix(m.roughness, 0.22, wet);
    m.spec = mix(m.spec, 0.14, wet);
  }
  return m;
}

vec3 shadeSolid(vec3 p, vec3 rd, float t, float matId, vec3 sunDir, int sc, float waterY, int shSteps, bool hiDetail) {
  vec3 geomN = calcNormal(p, t);
  MatInfo mat = evalMaterial(p, geomN, matId, sc, waterY);
  float crackAO = 1.0;
  vec3 n = hiDetail ? microBump(p, geomN, t, sc, mat.rockMask, crackAO) : geomN;
  mat.albedo *= crackAO;

  vec3 v = -rd;
  vec3 h = normalize(sunDir + v);
  float ndl = max(dot(n, sunDir), 0.0);
  float ndh = max(dot(n, h), 0.0);

  float golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  vec3 sunCol = mix(vec3(2.95, 2.65, 2.25), vec3(3.55, 1.92, 0.98), golden);
  vec3 skyAmb = mix(vec3(0.28, 0.44, 0.74), vec3(0.30, 0.36, 0.58), golden);
  vec3 bounceCol = (sc == 2) ? vec3(0.32, 0.16, 0.09) : (sc == 3) ? vec3(0.48, 0.22, 0.09) : vec3(0.18, 0.16, 0.13);

  float sh = (ndl > 0.001) ? softShadow(p + geomN * 0.35, sunDir, 68.0, shSteps) : 0.0;
  float ao = calcAO(p, geomN) * crackAO;

  // GGX specular microfacet (strictly matte on dry rock, sharp on snow & wet waterline).
  float alpha = mat.roughness * mat.roughness;
  float a2 = alpha * alpha;
  float denom = ndh * ndh * (a2 - 1.0) + 1.0;
  float D = a2 / max(PI * denom * denom, 1e-5);
  float F = mat.spec + (1.0 - mat.spec) * pow(max(1.0 - max(dot(h, v), 0.0), 0.0), 5.0);
  vec3 spec = sunCol * (D * F * 0.28) * ndl * sh;

  // Cool subsurface snow scatter + diamond micro-glints.
  vec3 sss = vec3(0.0);
  if (mat.snowMask > 0.05) {
    float wrap = max(0.0, (dot(n, sunDir) + 0.55) / 1.55);
    sss += vec3(0.24, 0.40, 0.68) * wrap * mat.snowMask * (0.35 + 0.65 * ao);
    float glint = pow(max(hash31(floor(p * 18.0)), 0.0), 28.0) * smoothstep(0.6, 0.95, ndh);
    spec += sunCol * glint * mat.snowMask * sh * 4.5;
  }

  vec3 diff = mat.albedo * sunCol * ndl * sh;
  float skyWrap = 0.22 + 0.78 * clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 hemi = mix(bounceCol, skyAmb, skyWrap) * 1.35;
  // Subtle directional skylight keeps shadowed rock facets chiseled instead of flat dark cutouts.
  vec3 rimSky = skyAmb * (0.25 * max(dot(n, normalize(vec3(-sunDir.x, 0.65, -sunDir.z))), 0.0));
  vec3 ambient = mat.albedo * (hemi + rimSky) * pow(max(ao, 0.0), 1.25) + sss;

  return diff + spec + ambient;
}

// Smooth rotated FBM wave height (zero periodic grid Moire!).
float waterHeight(vec2 p, float time, int sc, float dist) {
  float amp = (sc == 4) ? 0.119 : 0.073;
  float h = 0.0;
  float f = 0.24;
  float a = amp;
  vec2 q = p;
  for (int i = 0; i < 4; i++) {
    float fade = exp(-dist * 0.014 * float(i));
    vec2 drift = vec2(time * (0.38 + float(i) * 0.14), -time * (0.22 + float(i) * 0.09));
    h += (noise2(q * f + drift) - 0.5) * a * fade;
    q = ROT2 * q * 1.92;
    a *= 0.48;
  }
  return h;
}

vec3 waterNormal(vec2 p, float time, int sc, float dist) {
  float e = max(0.08, 0.0022 * dist);
  float h0 = waterHeight(p, time, sc, dist);
  float hx = waterHeight(p + vec2(e, 0.0), time, sc, dist);
  float hz = waterHeight(p + vec2(0.0, e), time, sc, dist);
  return normalize(vec3(h0 - hx, e, h0 - hz));
}

// Real secondary ray reflection + Beer-Lambert glacial depth absorption + GGX sun glitter!
vec3 shadeWater(vec3 wp, vec3 rd, vec3 sunDir, float time, int sc, float waterY, bool isFast, float tWater) {
  vec3 wn = waterNormal(wp.xz, time, sc, tWater);
  vec3 v = -rd;
  float fres = 0.02 + 0.98 * pow(max(1.0 - max(dot(wn, v), 0.0), 0.0), 5.0);

  // Measure bed depth beneath waterline via fast coarse SDF sample.
  float bedDist = max(0.0, mapScene(wp + vec3(0.0, -0.5, 0.0), true).x + 0.5);
  float depth = clamp(bedDist * 1.4, 0.0, 14.0);
  // Beer-Lambert exponential absorption (turquoise shallows -> deep alpine sapphire).
  vec3 absorb = (sc == 4) ? vec3(0.32, 0.14, 0.09) : vec3(0.45, 0.11, 0.05);
  vec3 trans = exp(-absorb * depth * 0.72);
  vec3 shallowCol = (sc == 4) ? vec3(0.03, 0.10, 0.14) : vec3(0.05, 0.30, 0.36);
  vec3 deepCol = (sc == 4) ? vec3(0.01, 0.03, 0.06) : vec3(0.01, 0.055, 0.13);
  vec3 waterBody = mix(deepCol, shallowCol, trans.g);

  // Subtle shoreline caustics/foam edge where SDF touches water.
  float foamEdge = (1.0 - smoothstep(0.05, 0.65, bedDist)) * (0.45 + 0.55 * noise2(wp.xz * 2.1 + time * 0.35));
  waterBody = mix(waterBody, vec3(0.75, 0.85, 0.90), foamEdge * 0.28);

  // Fast secondary reflection ray against coarse 3D SDF world + sky + clouds (12-16 steps!).
  vec3 rRd = reflect(rd, wn);
  if (rRd.y < 0.01) rRd = normalize(vec3(rRd.x, 0.01, rRd.z));
  vec3 rRo = wp + vec3(0.0, 0.15, 0.0);
  float rt = 0.35;
  int rSteps = isFast ? 12 : 16;
  float rHit = -1.0;
  float rMat = 0.0;
  for (int i = 0; i < 16; i++) {
    if (i >= rSteps || rt > 180.0) break;
    vec2 h = mapScene(rRo + rRd * rt, true);
    if (h.x < max(0.08, 0.008 * rt)) {
      rHit = rt;
      rMat = h.y;
      break;
    }
    rt += max(h.x * 1.15, 0.45);
  }

  vec3 refl;
  if (rHit > 0.0) {
    vec3 rp = rRo + rRd * rHit;
    refl = shadeSolid(rp, rRd, rHit, rMat, sunDir, sc, waterY, isFast ? 6 : 8, false);
    float fog = 1.0 - exp(-rHit * 0.0018);
    refl = mix(refl, evalFogSky(rRd, sunDir, sc), clamp(fog, 0.0, 0.55));
  } else {
    refl = evalSky(rRd, sunDir, sc);
    vec4 cl = raymarchClouds(rRo, rRd, sunDir, time, sc, isFast ? 4 : 6);
    refl = refl * (1.0 - cl.a) + cl.rgb;
  }

  // Crisp GGX sun glitter path across wave ripples.
  vec3 h = normalize(sunDir + v);
  float ndh = max(dot(wn, h), 0.0);
  float ndl = max(dot(wn, sunDir), 0.0);
  float alpha = 0.032;
  float a2 = alpha * alpha;
  float denom = ndh * ndh * (a2 - 1.0) + 1.0;
  float D = a2 / max(PI * denom * denom, 1e-6);
  float golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  vec3 sunCol = mix(vec3(2.8, 2.5, 2.1), vec3(3.4, 1.75, 0.85), golden);
  vec3 glitter = sunCol * D * fres * 0.22 * ndl;

  // Sun shadow cast onto the water surface by the arch & cliffs!
  float wSh = softShadow(wp + vec3(0.0, 0.15, 0.0), sunDir, 68.0, isFast ? 8 : 12);
  return mix(waterBody * (0.42 + 0.58 * wSh), refl, clamp(fres * 1.12, 0.06, 0.96)) + glitter * wSh;
}

// Focused volumetric sun shafts (god rays) — zero milky washout!
vec3 evalGodRays(vec3 ro, vec3 rd, float maxT, vec3 sunDir, float time, int sc, int steps) {
  float mu = dot(rd, sunDir);
  if (mu < 0.05) return vec3(0.0);
  float marchT = min(maxT, 84.0);
  float dt = marchT / float(steps);
  float t = dt * hash21(gl_FragCoord.xy + fract(time * 7.3) * 100.0);
  float phase = pow(max(mu * 0.5 + 0.5, 0.0), 8.0);
  float golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  vec3 rayCol = (sc == 2)
    ? vec3(1.50, 0.80, 0.34)
    : (sc == 3)
    ? vec3(1.55, 0.68, 0.28)
    : mix(vec3(1.10, 1.02, 0.90), vec3(1.55, 0.84, 0.40), golden);

  float accum = 0.0;
  for (int i = 0; i < 12; i++) {
    if (i >= steps) break;
    vec3 p = ro + rd * t;
    float d1 = mapScene(p + sunDir * 6.0, true).x;
    float d2 = mapScene(p + sunDir * 19.0, true).x;
    float v = smoothstep(-0.3, 1.2, min(d1, d2));
    float hFog = exp(-max(p.y - 1.5, 0.0) * 0.075);
    accum += v * hFog * dt;
    t += dt;
  }
  return rayCol * (accum * 0.0056 * phase);
}

void main() {
  int sc = int(u11.x + 0.5);
  bool isFast = u11.y > 0.5;
  bool godRaysOn = u11.w > 0.5;
  float time = u0.w;
  vec3 eye = u0.xyz;
  vec3 right = u1.xyz;
  vec3 up = u2.xyz;
  vec3 ahead = u3.xyz;
  float tanHalfFov = u1.w;
  float aspect = u2.w;
  vec3 sunDir = normalize(u8.xyz);
  float waterY = getWaterLevel();
  float farDist = getFarDist();

  vec2 ndc = ((gl_FragCoord.xy + u10.xy) / u9.xy) * 2.0 - 1.0;
  vec3 rd = normalize(ahead + right * (ndc.x * aspect * tanHalfFov) + up * (ndc.y * tanHalfFov));

  // Sample strictly minimum tSafe across 2x2 Pass 1 quarter-res cells!
  vec2 coneUv = vUv * u9.zw - 0.5;
  ivec2 ci = ivec2(floor(coneUv));
  ivec2 cMax = ivec2(u9.zw) - ivec2(1);
  float t00 = texelFetch(uConeTex, clamp(ci, ivec2(0), cMax), 0).r;
  float t10 = texelFetch(uConeTex, clamp(ci + ivec2(1, 0), ivec2(0), cMax), 0).r;
  float t01 = texelFetch(uConeTex, clamp(ci + ivec2(0, 1), ivec2(0), cMax), 0).r;
  float t11 = texelFetch(uConeTex, clamp(ci + ivec2(1, 1), ivec2(0), cMax), 0).r;
  float tStart = max(0.0, min(min(t00, t10), min(t01, t11)) - 0.25);

  float tWater = (rd.y < -0.0008 && waterY > -100.0 && eye.y > waterY)
    ? (waterY - eye.y) / rd.y
    : farDist;
  float maxT = min(farDist, tWater + 0.5);

  // Full-res exact SDF convergence (96 steps + grazing floor eliminates 1-2px sky-bleed outlines!).
  float t = tStart;
  float hitT = -1.0;
  float hitMat = 0.0;
  float bestH = 1e6;
  float bestT = -1.0;
  float bestMat = 0.0;
  int maxSteps = isFast ? 64 : 96;
  for (int i = 0; i < 96; i++) {
    if (i >= maxSteps || t > maxT) break;
    vec2 h = mapScene(eye + rd * t, false);
    float eps = max(0.001, 0.0014 * t);
    if (h.x < bestH) {
      bestH = h.x;
      bestT = t;
      bestMat = h.y;
    }
    if (h.x < eps) {
      hitT = t;
      hitMat = h.y;
      break;
    }
    t += max(h.x * 0.90, eps * 0.90);
  }
  if (hitT < 0.0 && bestT > 0.0 && bestH < max(0.003, 0.0042 * bestT)) {
    hitT = bestT;
    hitMat = bestMat;
  }

  vec3 col;
  float outDepth = farDist;

  if (hitT > 0.0 && hitT < tWater) {
    vec3 wp = eye + rd * hitT;
    outDepth = hitT;
    col = shadeSolid(wp, rd, hitT, hitMat, sunDir, sc, waterY, isFast ? 10 : 12, !isFast);
    // Crisp, low-washout exponential height-fog aerial perspective (no solar disc bleach!).
    float fogAmt = 1.0 - exp(-hitT * ((sc == 4) ? 0.0022 : 0.0014));
    float heightAtt = exp(-max(wp.y, 0.0) * 0.032);
    vec3 fogCol = evalFogSky(normalize(vec3(rd.x, max(rd.y, 0.02), rd.z)), sunDir, sc);
    col = mix(col, fogCol, clamp(fogAmt * (0.50 + 0.50 * heightAtt), 0.0, 0.55));
  } else if (waterY > -100.0 && rd.y < -0.0008 && eye.y > waterY && tWater < farDist) {
    vec3 wp = eye + rd * tWater;
    outDepth = tWater;
    col = shadeWater(wp, rd, sunDir, time, sc, waterY, isFast, tWater);
    float fogAmt = 1.0 - exp(-tWater * ((sc == 4) ? 0.0024 : 0.0016));
    vec3 fogCol = evalFogSky(normalize(vec3(rd.x, max(rd.y, 0.02), rd.z)), sunDir, sc);
    col = mix(col, fogCol, clamp(fogAmt, 0.0, 0.52));
  } else {
    col = evalSky(rd, sunDir, sc);
    if (rd.y > 0.025) {
      vec4 cl = raymarchClouds(eye, rd, sunDir, time, sc, isFast ? 8 : 14);
      col = col * (1.0 - cl.a) + cl.rgb;
    } else if (sc == 3 && rd.y < -0.01) {
      vec4 cs = raymarchCloudSea(eye, rd, sunDir, time, isFast ? 8 : 12);
      col = mix(col, cs.rgb, cs.a);
    }
  }

  // Volumetric sun shafts (god rays) through arches & mountain passes!
  if (godRaysOn) {
    col += evalGodRays(eye, rd, outDepth, sunDir, time, sc, isFast ? 8 : 10);
  }

  // Guard against any NaN/Inf from extreme grazing angles before TAA.
  col = clamp(col, vec3(0.0), vec3(64.0));
  fragColor = vec4(col, outDepth);
}
`;

  // =========================================================================
  // PASS 3A — Temporal Anti-Aliasing (Motion-Vector Reprojection + YCoCg Clamp)
  // =========================================================================
  const GLSL_PASS3_TAA_FRAG = GLSL_COMMON + `
uniform sampler2D uCurrTex;
uniform sampler2D uHistTex;
in vec2 vUv;
out vec4 fragColor;

vec3 rgbToYCoCg(vec3 c) {
  return vec3(
     0.25 * c.r + 0.5 * c.g + 0.25 * c.b,
     0.5  * c.r - 0.5 * c.b,
    -0.25 * c.r + 0.5 * c.g - 0.25 * c.b
  );
}

vec3 yCoCgToRgb(vec3 c) {
  float tmp = c.x - c.z;
  return vec3(tmp + c.y, c.x + c.z, tmp - c.y);
}

void main() {
  ivec2 ip = ivec2(gl_FragCoord.xy);
  ivec2 maxP = ivec2(u9.xy) - ivec2(1);
  vec4 curr = texelFetch(uCurrTex, clamp(ip, ivec2(0), maxP), 0);

  if (u4.w < 0.5 || u7.w < 0.5) {
    fragColor = curr;
    return;
  }

  // Reproject exact world point into previous camera basis!
  vec2 ndc = (gl_FragCoord.xy / u9.xy) * 2.0 - 1.0;
  vec3 rd = normalize(u3.xyz + u1.xyz * (ndc.x * u2.w * u1.w) + u2.xyz * (ndc.y * u1.w));
  float depth = min(curr.a, 1000.0);
  vec3 wp = u0.xyz + rd * depth;

  vec3 rel = wp - u4.xyz;
  float pz = dot(rel, u7.xyz);
  if (pz <= 0.05) {
    fragColor = curr;
    return;
  }
  vec2 prevNdc = vec2(
    dot(rel, u5.xyz) / (pz * u6.w * u5.w),
    dot(rel, u6.xyz) / (pz * u5.w)
  );
  vec2 prevUv = prevNdc * 0.5 + 0.5;
  if (prevUv.x < 0.0 || prevUv.x > 1.0 || prevUv.y < 0.0 || prevUv.y > 1.0) {
    fragColor = curr;
    return;
  }

  // 3x3 neighborhood YCoCg variance clipping eliminates ghosting completely!
  vec3 m1 = vec3(0.0);
  vec3 m2 = vec3(0.0);
  for (int dy = -1; dy <= 1; dy++) {
    for (int dx = -1; dx <= 1; dx++) {
      vec3 s = rgbToYCoCg(texelFetch(uCurrTex, clamp(ip + ivec2(dx, dy), ivec2(0), maxP), 0).rgb);
      m1 += s;
      m2 += s * s;
    }
  }
  vec3 mean = m1 / 9.0;
  vec3 sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3(0.0)));
  vec3 minC = mean - sigma * 1.15;
  vec3 maxC = mean + sigma * 1.15;

  vec4 hist = texture(uHistTex, prevUv);
  vec3 histY = clamp(rgbToYCoCg(hist.rgb), minC, maxC);
  vec3 clampedHist = max(yCoCgToRgb(histY), vec3(0.0));

  float vel = length(prevUv - vUv);
  float blend = mix(0.88, 0.45, clamp(vel * 32.0, 0.0, 1.0));
  vec3 resolved = mix(curr.rgb, clampedHist, blend);
  fragColor = vec4(resolved, curr.a);
}
`;

  // =========================================================================
  // PASS 3B — Analytical AgX / ACES Filmic Tone Mapping + FidelityFX CAS
  // =========================================================================
  const GLSL_PASS3_PRESENT_FRAG = GLSL_COMMON + `
uniform sampler2D uSrcTex;
in vec2 vUv;
out vec4 fragColor;

vec3 toneAgX(vec3 c) {
  const mat3 AGX_INSET = mat3(
    0.842479062253094,  0.0423282422610123, 0.0423756549057051,
    0.0784335999999992, 0.878468636469772,  0.0784336,
    0.0792237451477643, 0.0791661274605434, 0.879142973793104
  );
  const mat3 AGX_OUTSET = mat3(
     1.19687900512017,  -0.0528968517574562, -0.0529716355144438,
    -0.0980208811401368, 1.15190312990417,   -0.0980434501171241,
    -0.0990297440797205,-0.0989611768448433,  1.15107367264116
  );
  vec3 col = AGX_INSET * max(c, vec3(0.0));
  col = clamp((log2(max(col, vec3(1e-6))) + 12.47393) / 16.5, 0.0, 1.0);
  vec3 x2 = col * col;
  vec3 x4 = x2 * x2;
  col = 15.5 * x4 * x2 - 40.14 * x4 * col + 31.96 * x4 - 6.868 * x2 * col + 0.4298 * x2 + 0.1191 * col - 0.00232;
  col = AGX_OUTSET * col;
  col = pow(max(col, vec3(0.0)), vec3(2.2));
  // Subtle Punchy film look.
  col = pow(max(col, vec3(0.0)), vec3(1.10));
  float luma = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col = max(vec3(luma) + (col - vec3(luma)) * 1.16, vec3(0.0));
  return col;
}

vec3 toneACES(vec3 x) {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

vec3 mapDisplay(vec3 hdr, float expVal, int tm) {
  vec3 lin = (tm == 1) ? toneACES(hdr * expVal) : toneAgX(hdr * expVal);
  return pow(clamp(lin, 0.0, 1.0), vec3(1.0 / 2.2));
}

void main() {
  float expVal = u8.w;
  int tm = int(u11.z + 0.5);
  vec2 texel = 1.0 / max(u9.xy, vec2(1.0));

  vec4 se = texture(uSrcTex, vUv);
  vec4 sn = texture(uSrcTex, vUv + vec2(0.0,  texel.y));
  vec4 ss = texture(uSrcTex, vUv + vec2(0.0, -texel.y));
  vec4 sw = texture(uSrcTex, vUv + vec2(-texel.x, 0.0));
  vec4 sr = texture(uSrcTex, vUv + vec2( texel.x, 0.0));

  vec3 e = mapDisplay(se.rgb, expVal, tm);
  vec3 n = mapDisplay(sn.rgb, expVal, tm);
  vec3 s = mapDisplay(ss.rgb, expVal, tm);
  vec3 w = mapDisplay(sw.rgb, expVal, tm);
  vec3 r = mapDisplay(sr.rgb, expVal, tm);

  // Depth-gated CAS sharpening: kills white 1-2px silhouette halos at rock-to-sky edges!
  float de = max(se.a, 0.1);
  float dMax = max(max(abs(sn.a - se.a), abs(ss.a - se.a)), max(abs(sw.a - se.a), abs(sr.a - se.a)));
  float edgeGate = 1.0 - smoothstep(0.04, 0.09, dMax / de);
  float farEdge = getFarDist() * 0.85;
  bool anySky = (sn.a > farEdge) || (ss.a > farEdge) || (sw.a > farEdge) || (sr.a > farEdge);
  if ((se.a < farEdge && anySky) || (se.a >= farEdge)) edgeGate = 0.0;

  vec3 mn = min(min(min(n, s), min(w, r)), e);
  vec3 mx = max(max(max(n, s), max(w, r)), e);
  vec3 amp = clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), vec3(0.0), vec3(1.0));
  amp = sqrt(amp);
  float sharp = ((u11.y > 0.5) ? 0.22 : 0.15) * edgeGate;
  vec3 wt = amp * (-sharp);
  vec3 cas = (e + (n + s + w + r) * wt) / max(vec3(1.0) + 4.0 * wt, vec3(1e-4));

  // Subtle filmic vignette + anti-banding dither.
  vec2 q = vUv - 0.5;
  cas *= 1.0 - dot(q, q) * 0.24;
  float dither = (hash21(gl_FragCoord.xy + fract(u0.w) * 19.3) - 0.5) / 255.0;
  fragColor = vec4(clamp(cas + dither, 0.0, 1.0), 1.0);
}
`;

  // =========================================================================
  // WebGPU WGSL Compute + Blit Pipeline (3-pass compute + Pass 4 AgX/CAS)
  // =========================================================================
  const WGSL_COMMON = `
struct Uniforms {
  u0: vec4<f32>,
  u1: vec4<f32>,
  u2: vec4<f32>,
  u3: vec4<f32>,
  u4: vec4<f32>,
  u5: vec4<f32>,
  u6: vec4<f32>,
  u7: vec4<f32>,
  u8: vec4<f32>,
  u9: vec4<f32>,
  u10: vec4<f32>,
  u11: vec4<f32>,
};

@group(0) @binding(0) var<uniform> U: Uniforms;

const PI: f32 = 3.14159265359;

fn hash21(p_in: vec2<f32>) -> f32 {
  var p = fract(p_in * vec2<f32>(123.34, 456.21));
  p = p + dot(p, p + 45.32);
  return fract(p.x * p.y);
}

fn hash31(p_in: vec3<f32>) -> f32 {
  var p = fract(p_in * vec3<f32>(0.1031, 0.1030, 0.0973));
  p = p + dot(p, p.yxz + 33.33);
  return fract((p.x + p.y) * p.z);
}

fn noise2(p: vec2<f32>) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let u = f * f * (3.0 - 2.0 * f);
  let a = hash21(i);
  let b = hash21(i + vec2<f32>(1.0, 0.0));
  let c = hash21(i + vec2<f32>(0.0, 1.0));
  let d = hash21(i + vec2<f32>(1.0, 1.0));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn noise3(p: vec3<f32>) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let u = f * f * (3.0 - 2.0 * f);
  let n000 = hash31(i + vec3<f32>(0.0, 0.0, 0.0));
  let n100 = hash31(i + vec3<f32>(1.0, 0.0, 0.0));
  let n010 = hash31(i + vec3<f32>(0.0, 1.0, 0.0));
  let n110 = hash31(i + vec3<f32>(1.0, 1.0, 0.0));
  let n001 = hash31(i + vec3<f32>(0.0, 0.0, 1.0));
  let n101 = hash31(i + vec3<f32>(1.0, 0.0, 1.0));
  let n011 = hash31(i + vec3<f32>(0.0, 1.0, 1.0));
  let n111 = hash31(i + vec3<f32>(1.0, 1.0, 1.0));
  return mix(
    mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y),
    mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y),
    u.z
  );
}

fn rot2(p: vec2<f32>) -> vec2<f32> {
  return vec2<f32>(0.80 * p.x + 0.60 * p.y, -0.60 * p.x + 0.80 * p.y);
}

fn fbm2(p_in: vec2<f32>, oct: i32) -> f32 {
  var p = p_in;
  var v: f32 = 0.0;
  var a: f32 = 0.5;
  for (var i: i32 = 0; i < 6; i = i + 1) {
    if (i >= oct) { break; }
    v = v + a * noise2(p);
    p = rot2(p) * 2.03 + vec2<f32>(17.1, 31.7);
    a = a * 0.5;
  }
  return v;
}

fn ridged2(p_in: vec2<f32>, oct: i32) -> f32 {
  var p = p_in;
  var v: f32 = 0.0;
  var a: f32 = 0.5;
  var w: f32 = 1.0;
  for (var i: i32 = 0; i < 6; i = i + 1) {
    if (i >= oct) { break; }
    var n = 1.0 - abs(noise2(p) * 2.0 - 1.0);
    n = n * n * w;
    w = clamp(n * 1.65, 0.2, 1.0);
    v = v + a * n;
    p = rot2(p) * 2.11 + vec2<f32>(9.3, 21.7);
    a = a * 0.48;
  }
  return v;
}

fn fbm3(p_in: vec3<f32>, oct: i32) -> f32 {
  var p = p_in;
  var v: f32 = 0.0;
  var a: f32 = 0.5;
  for (var i: i32 = 0; i < 4; i = i + 1) {
    if (i >= oct) { break; }
    v = v + a * noise3(p);
    p = p * 2.04 + vec3<f32>(13.1, 7.7, 19.3);
    a = a * 0.5;
  }
  return v;
}

fn smin(a: f32, b: f32, k: f32) -> f32 {
  let h = clamp(0.5 + 0.5 * (b - a) / max(k, 1e-4), 0.0, 1.0);
  return mix(b, a, h) - k * h * (1.0 - h);
}

fn sdTorus(p: vec3<f32>, t: vec2<f32>) -> f32 {
  let q = vec2<f32>(length(p.xz) - t.x, p.y);
  return length(q) - t.y;
}

fn sdEllipsoid(p: vec3<f32>, r: vec3<f32>) -> f32 {
  let k0 = length(p / r);
  let k1 = length(p / (r * r));
  return k0 * (k0 - 1.0) / max(k1, 1e-5);
}

fn sdRoundBox(p: vec3<f32>, b: vec3<f32>, r: f32) -> f32 {
  let q = abs(p) - b;
  return length(max(q, vec3<f32>(0.0))) + min(max(q.x, max(q.y, q.z)), 0.0) - r;
}

fn sdCapsule(p: vec3<f32>, a: vec3<f32>, b: vec3<f32>, r: f32) -> f32 {
  let pa = p - a;
  let ba = b - a;
  let h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-5), 0.0, 1.0);
  return length(pa - ba * h) - r;
}

fn mapCaldera(p: vec3<f32>, fast: bool, conePad: bool) -> vec2<f32> {
  let oct = select(5, 3, fast);
  let xz = p.xz;
  let r = length(xz);
  let basin = smoothstep(24.0, 56.0, r) * 24.0;
  let rimPeak = smoothstep(48.0, 120.0, r) * (34.0 + 30.0 * ridged2(xz * 0.015 + vec2<f32>(3.1, 1.7), oct));
  let backRange = smoothstep(28.0, 135.0, -p.z) * (46.0 * ridged2(xz * 0.018 + vec2<f32>(7.4, -2.3), oct) + 12.0);
  let sunNotch = smoothstep(0.0, 28.0, p.x) * smoothstep(-4.0, 32.0, p.z) * 0.88;
  let frontOpen = 1.0 - max(0.80 * smoothstep(20.0, 48.0, p.z) * exp(-(p.x * p.x) * 0.0009), sunNotch);
  var baseH = -3.8 + (basin + rimPeak) * frontOpen + backRange;
  baseH = baseH + (fbm2(xz * 0.045 + vec2<f32>(1.2, 4.1), oct) - 0.35) * (4.0 + 0.14 * r);
  let dTerr = (p.y - baseH) * 0.54;

  let ap = p - vec3<f32>(0.0, 0.8, -6.0);
  let warp = select((fbm3(ap * 0.11, 3) - 0.5) * 3.1 + sin(ap.y * 0.72) * 0.42, 0.0, fast);
  let arcP = vec3<f32>(ap.x * 0.88, (ap.y - 1.5) * 0.82, ap.z * 1.15);
  var dArch = sdTorus(vec3<f32>(arcP.x, arcP.z, arcP.y), vec2<f32>(16.2, 5.4));
  let dUnder = 1.0 - smoothstep(-10.0, 12.0, ap.y);
  let archStrata = select(sin(ap.y * 1.65 + noise2(ap.xz * 0.16) * 2.2) * 0.28, 0.0, fast);
  dArch = dArch * 0.72 + warp * 0.55 + archStrata - select(0.0, 2.4, conePad);
  let buttL = sdEllipsoid(p - vec3<f32>(-17.8, 3.0, -6.5), vec3<f32>(7.5, 11.0, 7.2)) * 0.78;
  let buttR = sdEllipsoid(p - vec3<f32>(17.8, 3.5, -5.5), vec3<f32>(8.0, 12.0, 7.5)) * 0.78;
  var dHero = smin(dArch, smin(buttL, buttR, 3.5), 2.8);
  let cutPad = select(select(warp * 0.28, 0.0, fast), -1.4, conePad);
  dHero = max(dHero, -sdEllipsoid(p - vec3<f32>(0.0, 3.2, -6.0), vec3<f32>(11.8, 10.6, 12.0)) + cutPad);
  if (conePad) { dHero = dHero - 0.4 * dUnder; }

  let b1 = sdEllipsoid(p - vec3<f32>(-12.5, 0.35, 18.5), vec3<f32>(4.2, 2.35, 3.3)) * 0.75;
  let b2 = sdEllipsoid(p - vec3<f32>(10.8, 0.5, 16.5), vec3<f32>(5.0, 2.8, 3.8)) * 0.75;
  let b3 = sdEllipsoid(p - vec3<f32>(15.5, 1.0, 6.0), vec3<f32>(6.2, 4.2, 5.0)) * 0.75;
  let b4 = sdEllipsoid(p - vec3<f32>(-16.0, 0.1, 10.5), vec3<f32>(3.4, 1.65, 2.8)) * 0.75;
  var dBoulders = min(min(b1, b2), min(b3, b4));
  dBoulders = dBoulders + select(select((fbm3(p * 0.35, 2) - 0.5) * 0.95, 0.0, fast), -0.85, conePad);

  var d = smin(dTerr, dHero, 2.6);
  let mat = select(0.0, 1.0, dBoulders < d);
  d = smin(d, dBoulders, 1.0) - select(0.0, 1.35, conePad);
  return vec2<f32>(d, mat);
}

fn mapMatterhorn(p: vec3<f32>, fast: bool, conePad: bool) -> vec2<f32> {
  let oct = select(6, 3, fast);
  let xz = p.xz;
  let dv = xz - vec2<f32>(-4.0, 32.0);
  let tarn = exp(-dot(dv, dv) * 0.0014);
  let valley = smoothstep(10.0, 88.0, abs(xz.x)) * 22.0;
  let base = 4.0 - tarn * 7.8 + valley * 0.85;
  let hp = xz - vec2<f32>(3.0, -24.0);
  let hd = length(hp);
  let ang = atan2(hp.y, hp.x) + 0.38;
  let ridgeStar = 0.78 + 0.24 * pow(abs(cos(ang * 2.0)), 1.35);
  var hornH = max(0.0, 72.0 - hd * 1.18 * ridgeStar);
  hornH = pow(max(hornH / 72.0, 0.0), 1.32) * 72.0;
  hornH = hornH + smoothstep(28.0, 68.0, hornH) * 2.8 * sin(hp.x * 0.07 + 0.5);
  let pL = max(0.0, 56.0 - length(xz - vec2<f32>(-58.0, -56.0)) * 0.88);
  let pR = max(0.0, 52.0 - length(xz - vec2<f32>(62.0, -64.0)) * 0.86);
  let pFar = max(0.0, 64.0 - length(xz - vec2<f32>(-22.0, -118.0)) * 0.65);
  let peaks = max(max(hornH, pFar), max(pL, pR));
  let crag = ridged2(xz * 0.024 + vec2<f32>(2.7, -4.1), oct) * (4.0 + peaks * 0.26);
  let micro = select((fbm2(xz * 0.09, 3) - 0.5) * 3.8, 0.0, fast);
  let h = base + peaks + crag * (1.0 - tarn * 0.7) + micro * (1.0 - tarn * 0.8);
  var d = (p.y - h) * 0.44;
  let b1 = sdEllipsoid(p - vec3<f32>(-16.0, 1.8, 38.0), vec3<f32>(4.5, 2.1, 3.4)) * 0.72;
  let b2 = sdEllipsoid(p - vec3<f32>(14.0, 1.7, 30.0), vec3<f32>(5.2, 2.4, 3.8)) * 0.72;
  var dB = min(b1, b2) + select(select((fbm3(p * 0.36, 2) - 0.5) * 0.85, 0.0, fast), -1.65, conePad);
  let mat = select(3.0, 1.0, dB < d);
  d = smin(d, dB, 0.9) - select(0.0, 1.1, conePad);
  return vec2<f32>(d, mat);
}

fn mapCanyon(p: vec3<f32>, fast: bool, conePad: bool) -> vec2<f32> {
  let oct = select(5, 3, fast);
  let xz = p.xz;
  let dune = sin(xz.x * 0.09 + noise2(xz * 0.04) * 3.0) * 1.15 + fbm2(xz * 0.035, oct) * 2.8;
  let corridor = abs(xz.x + sin(xz.y * 0.032) * 8.0);
  let wall = smoothstep(14.0, 48.0, corridor);
  let terrRaw = wall * (32.0 + 18.0 * fbm2(xz * 0.02 + vec2<f32>(4.2, 1.1), oct));
  let fr = terrRaw / 6.5;
  let terrace = floor(fr) * 6.5 + smoothstep(0.15, 0.85, fract(fr)) * 6.5;
  var h = dune + mix(terrRaw, terrace, 0.68);
  let butteD = length((xz - vec2<f32>(12.0, -96.0)) * vec2<f32>(0.75, 1.15));
  h = max(h, (1.0 - smoothstep(18.0, 32.0, butteD)) * 42.0);
  var d = (p.y - h) * 0.52;

  let ap = p - vec3<f32>(-1.5, 2.2, -10.0);
  let dArch = sdTorus(vec3<f32>(ap.x * 0.92, ap.z * 1.25, (ap.y - 2.2) * 0.82), vec2<f32>(14.5, 3.8)) * 0.72;
  let pL = sdRoundBox(p - vec3<f32>(-16.5, 8.0, -10.0), vec3<f32>(4.5, 11.0, 5.2), 1.6);
  let pR = sdRoundBox(p - vec3<f32>(14.5, 7.5, -10.0), vec3<f32>(5.0, 10.5, 5.5), 1.8);
  var heroArch = smin(dArch, min(pL, pR), 2.8);
  heroArch = heroArch + select(select((fbm3(p * 0.14, 3) - 0.5) * 2.1 + sin(p.y * 2.1 + noise2(p.xz * 0.14) * 2.0) * 0.32, 0.0, fast), -1.8, conePad);
  let ap2 = p - vec3<f32>(10.0, 5.5, -42.0);
  let arch2 = sdTorus(vec3<f32>(ap2.x * 0.85, ap2.z * 1.2, ap2.y * 0.9), vec2<f32>(11.5, 2.8)) * 0.75 - select(0.0, 1.2, conePad);
  let rb1 = sdEllipsoid(p - vec3<f32>(-9.0, 1.3, 22.0), vec3<f32>(3.4, 2.1, 2.8)) * 0.76;
  let rb2 = sdEllipsoid(p - vec3<f32>(11.5, 1.8, 16.0), vec3<f32>(4.2, 2.6, 3.2)) * 0.76;
  let dRocks = min(rb1, rb2) + select(select((fbm3(p * 0.35, 2) - 0.5) * 0.7, 0.0, fast), -0.6, conePad);
  d = smin(d, min(heroArch, arch2), 2.2);
  d = smin(d, dRocks, 0.9) - select(0.0, 1.55, conePad);
  return vec2<f32>(d, 2.0);
}

fn sdFloatingIsland(p: vec3<f32>, center: vec3<f32>, rad: vec3<f32>, rootLen: f32, fast: bool, conePad: bool) -> f32 {
  let q = p - center;
  let top = sdEllipsoid(vec3<f32>(q.x, max(q.y, 0.0) * 2.1, q.z), rad);
  let taper = clamp(1.0 + q.y / max(rootLen, 1.0), 0.14, 1.0);
  var d = max(top, max((length(q.xz / (rad.xz * taper)) - 1.0) * min(rad.x, rad.z) * 0.72, -q.y - rootLen));
  if (q.y < 0.0) {
    let mn = min(rad.x, rad.z);
    d = smin(top, max(length(q.xz / (rad.xz * taper)) * mn * 0.7 - mn * 0.7, -q.y - rootLen), 2.2);
    let ang = atan2(q.z, q.x);
    d = d + sin(ang * 5.0 + center.x) * 0.45 * clamp(-q.y / rootLen, 0.0, 1.0);
  }
  d = d + select(select((fbm3(p * 0.12, 3) - 0.5) * 2.4, 0.0, fast), -1.85, conePad);
  return d * 0.68;
}

fn mapArchipelago(p: vec3<f32>, fast: bool, conePad: bool) -> vec2<f32> {
  let i0 = sdFloatingIsland(p, vec3<f32>(0.0, 18.0, -8.0), vec3<f32>(13.5, 5.5, 11.5), 24.0, fast, conePad);
  let i1 = sdFloatingIsland(p, vec3<f32>(24.0, 14.5, -2.0), vec3<f32>(8.5, 4.2, 7.8), 18.0, fast, conePad);
  let i2 = sdFloatingIsland(p, vec3<f32>(-22.0, 22.0, -24.0), vec3<f32>(9.5, 4.8, 8.2), 20.0, fast, conePad);
  let i3 = sdFloatingIsland(p, vec3<f32>(8.0, 26.0, -48.0), vec3<f32>(12.0, 5.5, 10.0), 26.0, fast, conePad);
  let s1 = sdFloatingIsland(p, vec3<f32>(-11.0, 13.0, 16.0), vec3<f32>(3.4, 2.2, 3.0), 7.5, fast, conePad);
  let s2 = sdFloatingIsland(p, vec3<f32>(14.0, 23.0, 10.0), vec3<f32>(2.8, 1.8, 2.6), 6.5, fast, conePad);
  let s3 = sdFloatingIsland(p, vec3<f32>(-5.0, 29.0, 12.0), vec3<f32>(2.2, 1.4, 2.0), 5.0, fast, conePad);
  let brArc = 2.8 * sin(clamp((p.x - 9.5) / 8.0, 0.0, 1.0) * PI);
  var bridge = max(abs(p.y - (15.2 + brArc * 0.45)) - 1.1, sdCapsule(p, vec3<f32>(9.5, 16.2, -5.0), vec3<f32>(17.5, 14.2, -2.5), 2.8));
  bridge = bridge + select(select((fbm3(p * 0.35, 2) - 0.5) * 0.6, 0.0, fast), -0.5, conePad);
  var d = min(min(min(i0, i1), min(i2, i3)), min(min(s1, s2), s3));
  d = smin(d, bridge, 1.6) - select(0.0, 0.6, conePad);
  return vec2<f32>(d, 1.0);
}

fn mapFjord(p: vec3<f32>, fast: bool, conePad: bool) -> vec2<f32> {
  let oct = select(5, 3, fast);
  let xz = p.xz;
  let chan = abs(xz.x - sin(xz.y * 0.024) * 9.0);
  let wall = smoothstep(11.0, 28.0, chan);
  let cliffH = wall * (36.0 + 26.0 * ridged2(xz * 0.019 + vec2<f32>(5.1, -2.2), oct));
  let headland = smoothstep(35.0, 110.0, -p.z) * (28.0 + 22.0 * fbm2(xz * 0.025, oct));
  let h = -5.5 + cliffH + headland;
  let flute = select(sin(xz.x * 1.9 + xz.y * 0.9) * 0.38 * wall * (1.0 - smoothstep(26.0, 42.0, p.y)), 0.0, fast);
  var d = (p.y - h) * 0.48 + flute * 0.35;
  let st1 = sdCapsule(p, vec3<f32>(-7.5, -2.0, -10.0), vec3<f32>(-7.0, 22.0, -10.5), 4.4);
  let st2 = sdCapsule(p, vec3<f32>(10.5, -2.0, -24.0), vec3<f32>(10.0, 27.0, -23.0), 5.2);
  let st3 = sdCapsule(p, vec3<f32>(-16.0, -2.0, -48.0), vec3<f32>(-15.5, 34.0, -47.0), 6.5);
  let st4 = sdCapsule(p, vec3<f32>(5.5, -2.0, 14.0), vec3<f32>(5.5, 6.2, 14.0), 2.8);
  var dStacks = min(min(st1, st2), min(st3, st4));
  dStacks = dStacks + select(select((fbm3(p * 0.22, 3) - 0.5) * 1.6 + sin(p.x * 2.3 + p.z * 2.3) * 0.34, 0.0, fast), -1.45, conePad);
  let mat = select(0.0, 1.0, dStacks < d);
  d = smin(d, dStacks, 1.8) - select(0.0, 1.35, conePad);
  return vec2<f32>(d, mat);
}

fn mapSceneEx(p: vec3<f32>, fast: bool, conePad: bool) -> vec2<f32> {
  let sc = i32(U.u11.x + 0.5);
  if (sc == 1) { return mapMatterhorn(p, fast, conePad); }
  if (sc == 2) { return mapCanyon(p, fast, conePad); }
  if (sc == 3) { return mapArchipelago(p, fast, conePad); }
  if (sc == 4) { return mapFjord(p, fast, conePad); }
  return mapCaldera(p, fast, conePad);
}

fn mapScene(p: vec3<f32>, fast: bool) -> vec2<f32> {
  return mapSceneEx(p, fast, false);
}

fn getWaterLevel() -> f32 {
  let sc = i32(U.u11.x + 0.5);
  if (sc == 0 || sc == 4) { return 0.0; }
  if (sc == 1) { return 1.6; }
  return -999.0;
}

fn getFarDist() -> f32 {
  let sc = i32(U.u11.x + 0.5);
  if (sc == 1) { return 380.0; }
  if (sc == 3 || sc == 4) { return 360.0; }
  if (sc == 2) { return 340.0; }
  return 320.0;
}

fn evalSky(rd: vec3<f32>, sunDir: vec3<f32>, sc: i32) -> vec3<f32> {
  let mu = dot(rd, sunDir);
  let elev = clamp(rd.y, -0.05, 1.0);
  let sunElev = clamp(sunDir.y, -0.1, 1.0);
  let golden = 1.0 - smoothstep(0.02, 0.48, sunElev);
  var zenithCol = mix(vec3<f32>(0.08, 0.24, 0.62), vec3<f32>(0.09, 0.16, 0.44), golden);
  var horizonCol = mix(vec3<f32>(0.46, 0.66, 0.90), vec3<f32>(1.15, 0.62, 0.30), golden);
  if (sc == 1) {
    zenithCol = vec3<f32>(0.06, 0.22, 0.68);
    horizonCol = vec3<f32>(0.58, 0.78, 0.98);
  } else if (sc == 2) {
    zenithCol = vec3<f32>(0.11, 0.26, 0.60);
    horizonCol = vec3<f32>(1.22, 0.72, 0.42);
  } else if (sc == 3) {
    zenithCol = vec3<f32>(0.07, 0.10, 0.30);
    horizonCol = vec3<f32>(1.45, 0.56, 0.24);
  } else if (sc == 4) {
    zenithCol = vec3<f32>(0.05, 0.12, 0.28);
    horizonCol = vec3<f32>(0.76, 0.46, 0.38);
  }
  let hCurve = pow(max(1.0 - max(elev, 0.0), 0.0), 3.4);
  var sky = mix(zenithCol, horizonCol, hCurve);
  let g = 0.76;
  let mie = (1.0 - g * g) / pow(max(1.0 + g * g - 2.0 * g * mu, 1e-4), 1.5);
  let sunTint = mix(vec3<f32>(1.0, 0.94, 0.84), vec3<f32>(1.35, 0.68, 0.30), golden);
  sky = sky + sunTint * mie * 0.095 * (0.45 + 0.55 * hCurve);
  let sunDisc = smoothstep(0.99915, 0.99968, mu);
  let sunHalo = pow(max(mu, 0.0), 64.0) * 0.9;
  sky = sky + sunTint * (sunDisc * 22.0 + sunHalo);
  sky = sky + vec3<f32>(0.28, 0.16, 0.24) * (smoothstep(0.0, 0.5, -mu) * hCurve * golden);
  return max(sky, vec3<f32>(0.0));
}

fn evalFogSky(rd: vec3<f32>, sunDir: vec3<f32>, sc: i32) -> vec3<f32> {
  let mu = max(dot(rd, sunDir), 0.0);
  let elev = clamp(rd.y, 0.0, 1.0);
  let golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, -0.1, 1.0));
  var zenithCol = mix(vec3<f32>(0.08, 0.22, 0.56), vec3<f32>(0.09, 0.14, 0.36), golden);
  var horizonCol = mix(vec3<f32>(0.38, 0.54, 0.78), vec3<f32>(0.76, 0.42, 0.24), golden);
  if (sc == 1) {
    zenithCol = vec3<f32>(0.06, 0.20, 0.60);
    horizonCol = vec3<f32>(0.46, 0.64, 0.86);
  } else if (sc == 2) {
    zenithCol = vec3<f32>(0.10, 0.22, 0.50);
    horizonCol = vec3<f32>(0.82, 0.46, 0.26);
  } else if (sc == 3) {
    zenithCol = vec3<f32>(0.07, 0.10, 0.26);
    horizonCol = vec3<f32>(0.95, 0.40, 0.18);
  } else if (sc == 4) {
    zenithCol = vec3<f32>(0.05, 0.11, 0.24);
    horizonCol = vec3<f32>(0.48, 0.32, 0.30);
  }
  let hCurve = pow(max(1.0 - elev, 0.0), 3.0);
  let sunTint = mix(vec3<f32>(1.0, 0.92, 0.80), vec3<f32>(1.15, 0.58, 0.26), golden);
  return max(mix(zenithCol, horizonCol, hCurve) + sunTint * pow(mu, 6.0) * 0.18 * (0.35 + 0.65 * hCurve), vec3<f32>(0.0));
}

fn hash33(p_in: vec3<f32>) -> vec3<f32> {
  var p = fract(p_in * vec3<f32>(0.1031, 0.1030, 0.0973));
  p = p + dot(p, p.yxz + 33.33);
  return fract((p.xxy + p.yxx) * p.zyx);
}

fn voronoiCracks(p: vec3<f32>) -> f32 {
  let n = floor(p);
  let f = fract(p);
  var d1: f32 = 8.0;
  var d2: f32 = 8.0;
  for (var k: i32 = 0; k < 2; k = k + 1) {
    for (var j: i32 = 0; j < 2; j = j + 1) {
      for (var i: i32 = 0; i < 2; i = i + 1) {
        let g = vec3<f32>(f32(i), f32(j), f32(k)) - 0.5;
        let o = hash33(n + g + 0.5);
        let r = g + o * 0.88 - f + 0.5;
        let d = dot(r, r);
        if (d < d1) {
          d2 = d1;
          d1 = d;
        } else if (d < d2) {
          d2 = d;
        }
      }
    }
  }
  return clamp(sqrt(max(d2, 0.0)) - sqrt(max(d1, 0.0)), 0.0, 1.0);
}

fn cloudDensity(p: vec3<f32>, time: f32, sc: i32) -> f32 {
  let drift = vec2<f32>(time * 1.45, time * 0.62);
  let uv = p.xz * 0.0068 + drift * 0.004;
  let base = fbm2(uv, 4);
  let detail = noise2(uv * 3.7 - drift * 0.012);
  let coverage = select(select(0.48, 0.44, sc == 4), 0.52, sc == 1);
  let h = clamp((p.y - 48.0) / 34.0, 0.0, 1.0);
  return smoothstep(coverage, coverage + 0.30, base * 0.78 + detail * 0.26) * sin(h * PI) * 1.25;
}

fn raymarchClouds(ro: vec3<f32>, rd: vec3<f32>, sunDir: vec3<f32>, time: f32, sc: i32, steps: i32) -> vec4<f32> {
  if (rd.y < 0.025) { return vec4<f32>(0.0); }
  let t0 = max((48.0 - ro.y) / rd.y, 0.0);
  let t1 = min((82.0 - ro.y) / rd.y, 460.0);
  if (t1 <= t0) { return vec4<f32>(0.0); }
  let dt = (t1 - t0) / f32(steps);
  var t = t0 + dt * hash21(rd.xz * 811.3 + fract(time));
  var trans: f32 = 1.0;
  var accum = vec3<f32>(0.0);
  let mu = dot(rd, sunDir);
  let golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  let sunCol = mix(vec3<f32>(1.15, 1.04, 0.90), vec3<f32>(1.65, 0.78, 0.36), golden);
  let ambCol = mix(vec3<f32>(0.30, 0.42, 0.62), vec3<f32>(0.38, 0.30, 0.38), golden);
  let phase = mix(0.28, 1.35, pow(max(mu * 0.5 + 0.5, 0.0), 4.0));
  for (var i: i32 = 0; i < 24; i = i + 1) {
    if (i >= steps || trans < 0.03) { break; }
    let p = ro + rd * t;
    let d = cloudDensity(p, time, sc);
    if (d > 0.01) {
      let ds = cloudDensity(p + sunDir * 12.0, time, sc);
      let ds2 = cloudDensity(p + sunDir * 28.0, time, sc);
      let beer = exp(-(ds * 1.4 + ds2 * 0.8) * 2.1);
      let powder = 1.0 - exp(-d * 4.5);
      let light = beer * (0.45 + 0.95 * powder) * phase;
      let c = sunCol * light * 1.6 + ambCol * (0.55 + 0.45 * clamp((p.y - 48.0) / 34.0, 0.0, 1.0));
      let st = exp(-d * dt * 0.055);
      accum = accum + trans * (1.0 - st) * c;
      trans = trans * st;
    }
    t = t + dt;
  }
  let fade = smoothstep(0.025, 0.16, rd.y);
  return vec4<f32>(accum * fade, (1.0 - trans) * fade);
}

fn raymarchCloudSea(ro: vec3<f32>, rd: vec3<f32>, sunDir: vec3<f32>, time: f32, steps: i32) -> vec4<f32> {
  if (rd.y >= -0.01) { return vec4<f32>(0.0); }
  let t0 = max((2.0 - ro.y) / rd.y, 0.0);
  let t1 = min((-18.0 - ro.y) / rd.y, 320.0);
  if (t1 <= t0) { return vec4<f32>(0.0); }
  let dt = (t1 - t0) / f32(steps);
  var t = t0 + dt * hash21(rd.xz * 419.7 + fract(time));
  var trans: f32 = 1.0;
  var accum = vec3<f32>(0.0);
  let mu = max(dot(rd, sunDir), 0.0);
  let sunCol = vec3<f32>(1.85, 0.88, 0.34);
  let deepCol = vec3<f32>(0.22, 0.16, 0.32);
  for (var i: i32 = 0; i < 20; i = i + 1) {
    if (i >= steps || trans < 0.04) { break; }
    let p = ro + rd * t;
    let n = fbm2(p.xz * 0.011 + vec2<f32>(time * 0.012, time * 0.005), 4);
    let top = -1.5 + n * 5.8;
    let d = (1.0 - smoothstep(top - 3.5, top + 2.5, p.y)) * 0.85;
    if (d > 0.01) {
      let h = clamp((p.y + 12.0) / 16.0, 0.0, 1.0);
      let c = mix(deepCol, sunCol * (0.65 + 1.15 * pow(mu, 4.0)), h * h);
      let st = exp(-d * dt * 0.12);
      accum = accum + trans * (1.0 - st) * c;
      trans = trans * st;
    }
    t = t + dt;
  }
  return vec4<f32>(accum, 1.0 - trans);
}
`;

  const WGSL_PASS1 = WGSL_COMMON + `
@group(0) @binding(1) var outCone: texture_storage_2d<rgba16float, write>;

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
  let dims = vec2<u32>(u32(U.u9.z + 0.5), u32(U.u9.w + 0.5));
  if (gid.x >= dims.x || gid.y >= dims.y) { return; }
  let sc = i32(U.u11.x + 0.5);
  let isFast = U.u11.y > 0.5;
  let fc = vec2<f32>(f32(gid.x) + 0.5, f32(gid.y) + 0.5);
  let ndc = vec2<f32>(fc.x / U.u9.z * 2.0 - 1.0, 1.0 - fc.y / U.u9.w * 2.0);
  let eye = U.u0.xyz;
  let rd = normalize(U.u3.xyz + U.u1.xyz * (ndc.x * U.u2.w * U.u1.w) + U.u2.xyz * (ndc.y * U.u1.w));
  let farDist = getFarDist();
  let waterY = getWaterLevel();
  let maxWaterT = select(farDist, (waterY - eye.y) / rd.y, rd.y < -0.001 && waterY > -100.0 && eye.y > waterY);
  let marchLimit = min(farDist, maxWaterT + 2.0);
  let coneK = (2.0 * U.u1.w / max(U.u9.w, 1.0)) * 0.92;
  let maxSteps = select(68, 42, isFast);
  var t: f32 = 0.05;
  var tSafe = marchLimit;
  for (var i: i32 = 0; i < 68; i = i + 1) {
    if (i >= maxSteps || t >= marchLimit) { break; }
    let d = mapSceneEx(eye + rd * t, true, true).x;
    let coneR = t * coneK + 0.18;
    if (d <= coneR) {
      tSafe = max(0.0, t - coneR * 1.45 - 0.55);
      break;
    }
    t = t + max(d * 0.70, coneR * 0.45);
  }
  tSafe = min(tSafe, max(0.0, maxWaterT - 1.0));
  let cloudMask = select(0.0, 1.0, rd.y > 0.02 || (sc == 3 && rd.y < -0.01));
  textureStore(outCone, vec2<i32>(i32(gid.x), i32(gid.y)), vec4<f32>(tSafe, marchLimit, cloudMask, 1.0));
}
`;

  const WGSL_PASS2 = WGSL_COMMON + `
@group(0) @binding(1) var coneTex: texture_2d<f32>;
@group(0) @binding(2) var outHdr: texture_storage_2d<rgba16float, write>;

fn calcNormal(p: vec3<f32>, t: f32) -> vec3<f32> {
  let e = max(0.0012, 0.00055 * t);
  let k = vec2<f32>(1.0, -1.0);
  let n = k.xyy * mapScene(p + k.xyy * e, false).x +
          k.yyx * mapScene(p + k.yyx * e, false).x +
          k.yxy * mapScene(p + k.yxy * e, false).x +
          k.xxx * mapScene(p + k.xxx * e, false).x;
  return normalize(n + vec3<f32>(1e-7));
}

fn surfaceDetail(p: vec3<f32>, sc: i32, rockMask: f32) -> vec2<f32> {
  let freq = select(1.05, 0.85, sc == 2);
  let warp = (vec3<f32>(
    fbm2(p.yz * 0.45, 2),
    fbm2(p.zx * 0.45 + vec2<f32>(3.1, 1.7), 2),
    fbm2(p.xy * 0.45 + vec2<f32>(7.4, 2.3), 2)
  ) - 0.5) * 1.45;
  let vc = voronoiCracks((p + warp) * freq);
  let crack = (1.0 - smoothstep(0.0, 0.16, vc)) * 0.30;
  let crag = ridged2(p.xz * 0.92 + vec2<f32>(p.y * 0.35, -p.y * 0.25), 3);
  let sf = select(4.1, 5.8, sc == 2);
  let strata = sin(p.y * sf + noise2(p.xz * 0.38) * 2.4) * 0.18;
  let rockH = (crag * 0.52 + strata) * 0.70 - crack;
  let softH = (noise2(p.xz * 1.85 + warp.xz * 0.6) - 0.5) * 0.06;
  return vec2<f32>(mix(softH, rockH, rockMask), vc);
}

fn microBump(p: vec3<f32>, n: vec3<f32>, t: f32, sc: i32, rockMask: f32) -> vec4<f32> {
  let att = 1.0 - smoothstep(14.0, 90.0, t);
  if (att <= 0.01) { return vec4<f32>(n, 1.0); }
  let e = 0.032 + 0.0005 * t;
  let s0 = surfaceDetail(p, sc, rockMask);
  let subtleCrack = smoothstep(0.0, 0.14, s0.y) * 0.34 + 0.66;
  let crackAO = mix(1.0, subtleCrack, clamp(rockMask * att, 0.0, 1.0));
  let hx = surfaceDetail(p + vec3<f32>(e, 0.0, 0.0), sc, rockMask).x;
  let hy = surfaceDetail(p + vec3<f32>(0.0, e, 0.0), sc, rockMask).x;
  let hz = surfaceDetail(p + vec3<f32>(0.0, 0.0, e), sc, rockMask).x;
  let g = (vec3<f32>(hx, hy, hz) - s0.x) / e;
  let strength = mix(0.16, select(0.38, 0.42, sc == 2), rockMask);
  return vec4<f32>(normalize(n - (g - n * dot(g, n)) * (strength * att)), crackAO);
}

fn softShadow(ro: vec3<f32>, rd: vec3<f32>, maxT: f32, steps: i32) -> f32 {
  var res: f32 = 1.0;
  var t: f32 = 0.45;
  var ph: f32 = 1e10;
  for (var i: i32 = 0; i < 14; i = i + 1) {
    if (i >= steps || t > maxT) { break; }
    let h = mapScene(ro + rd * t, true).x;
    if (h < 0.01) { return 0.0; }
    let y = h * h / (2.0 * ph);
    let d = sqrt(max(h * h - y * y, 0.0));
    res = min(res, 12.0 * d / max(0.001, t - y));
    ph = h;
    t = t + clamp(h * 1.15, 0.28, 3.6);
  }
  return clamp(res, 0.0, 1.0);
}

fn calcAO(p: vec3<f32>, n: vec3<f32>) -> f32 {
  var occ: f32 = 0.0;
  var sca: f32 = 1.0;
  for (var i: i32 = 1; i <= 4; i = i + 1) {
    let fi = f32(i);
    let h = 0.18 + 0.42 * (fi * fi) * 0.30;
    let d = mapScene(p + n * h, true).x;
    occ = occ + (h - d) * sca;
    sca = sca * 0.68;
  }
  return clamp(1.0 - 1.65 * occ, 0.04, 1.0);
}

struct MatInfo {
  albedo: vec3<f32>,
  roughness: f32,
  spec: f32,
  snowMask: f32,
  rockMask: f32,
};

fn evalMaterial(p: vec3<f32>, geomN: vec3<f32>, matId: f32, sc: i32, waterY: f32) -> MatInfo {
  var bw = pow(max(abs(geomN), vec3<f32>(1e-4)), vec3<f32>(4.0));
  bw = bw / (bw.x + bw.y + bw.z);
  let grain = ridged2(p.xy * 0.72, 4) * bw.z + ridged2(p.zy * 0.72, 4) * bw.x + ridged2(p.xz * 0.72, 4) * bw.y;
  let cracks = ridged2(p.xz * 0.48 + vec2<f32>(0.0, p.y * 0.52), 4);
  let speckle = hash31(floor(p * 14.0));
  let strataCoord = p.y * select(1.05, 1.45, sc == 2) + grain * 1.35;
  let strata = 0.5 + 0.5 * sin(strataCoord * PI);
  let fineStrata = 0.5 + 0.5 * sin(strataCoord * 10.5 + cracks * 2.4);
  let upDot = clamp(geomN.y, 0.0, 1.0);

  var m: MatInfo;
  m.snowMask = 0.0;
  m.rockMask = 1.0;

  if (sc == 2) {
    var rock = mix(vec3<f32>(0.36, 0.10, 0.05), vec3<f32>(0.62, 0.24, 0.10), strata);
    rock = mix(rock, vec3<f32>(0.76, 0.48, 0.28), fineStrata * 0.42);
    let varnish = smoothstep(0.45, 0.85, noise2(vec2<f32>(p.x * 0.45 + p.z * 0.45, p.y * 0.06)));
    rock = rock * mix(1.0, 0.52, varnish * (1.0 - upDot));
    let sand = vec3<f32>(0.68, 0.42, 0.24) * (0.86 + 0.22 * noise2(p.xz * 0.65));
    let sm = smoothstep(0.76, 0.94, upDot) * (1.0 - smoothstep(12.0, 26.0, p.y));
    m.albedo = mix(rock, sand, sm);
    m.roughness = mix(0.88, 0.95, sm);
    m.spec = 0.025;
    m.rockMask = 1.0 - sm;
  } else if (sc == 1) {
    let rock = mix(vec3<f32>(0.08, 0.085, 0.10), vec3<f32>(0.24, 0.23, 0.22), grain * 0.72 + fineStrata * 0.28) * (0.72 + 0.36 * cracks) * (0.90 + 0.18 * speckle);
    let mNoise = noise2(p.xz * 0.85);
    let meadow = mix(vec3<f32>(0.08, 0.19, 0.048), vec3<f32>(0.19, 0.29, 0.08), mNoise);
    let gm = smoothstep(0.58, 0.86, upDot) * (1.0 - smoothstep(12.0, 22.0, p.y));
    let baseCol = mix(rock, meadow, gm);
    let snowAlt = smoothstep(18.0, 32.0, p.y + (grain - 0.5) * 9.0);
    let snowSlope = smoothstep(0.32, 0.66, upDot + (grain - 0.45) * 0.28);
    let snow = clamp(snowAlt * snowSlope + smoothstep(46.0, 62.0, p.y) * smoothstep(0.18, 0.45, upDot), 0.0, 1.0);
    m.albedo = mix(baseCol, vec3<f32>(0.89, 0.93, 0.98) * (0.95 + 0.06 * mNoise), snow);
    m.roughness = mix(mix(0.88, 0.94, gm), 0.52, snow);
    m.spec = mix(0.03, 0.08, snow);
    m.snowMask = snow;
    m.rockMask = (1.0 - snow) * (1.0 - gm);
  } else if (sc == 3) {
    let basalt = mix(vec3<f32>(0.04, 0.042, 0.055), vec3<f32>(0.14, 0.13, 0.16), grain * 0.65 + fineStrata * 0.35) * (0.68 + 0.40 * cracks) * (0.90 + 0.16 * speckle);
    let turf = mix(vec3<f32>(0.07, 0.20, 0.05), vec3<f32>(0.22, 0.31, 0.08), noise2(p.xz * 0.9));
    let tm = smoothstep(0.58, 0.84, upDot) * smoothstep(10.0, 18.0, p.y);
    m.albedo = mix(basalt, turf, tm);
    m.roughness = mix(0.82, 0.93, tm);
    m.spec = mix(0.035, 0.025, tm);
    m.rockMask = 1.0 - tm;
  } else if (sc == 4) {
    let basalt = mix(vec3<f32>(0.045, 0.05, 0.065), vec3<f32>(0.15, 0.16, 0.19), grain * 0.6 + fineStrata * 0.4) * (0.70 + 0.36 * cracks) * (0.90 + 0.16 * speckle);
    let tundra = mix(vec3<f32>(0.07, 0.19, 0.065), vec3<f32>(0.18, 0.28, 0.085), noise2(p.xz * 0.85));
    let tm = smoothstep(0.60, 0.86, upDot) * smoothstep(5.0, 15.0, p.y);
    m.albedo = mix(basalt, tundra, tm);
    m.roughness = mix(0.85, 0.94, tm);
    m.spec = 0.03;
    m.rockMask = 1.0 - tm;
  } else {
    let warmRock = mix(vec3<f32>(0.28, 0.21, 0.15), vec3<f32>(0.46, 0.34, 0.24), strata);
    let rock = mix(vec3<f32>(0.11, 0.105, 0.11), warmRock, 0.36 + 0.64 * fineStrata) * (0.68 + 0.38 * cracks) * (0.88 + 0.20 * speckle);
    let mNoise = noise2(p.xz * 0.85);
    let moss = mix(vec3<f32>(0.075, 0.20, 0.055), vec3<f32>(0.185, 0.29, 0.08), mNoise);
    var mm = smoothstep(0.56, 0.84, upDot) * (1.0 - smoothstep(18.0, 34.0, p.y)) * smoothstep(0.45, 1.5, p.y - waterY);
    if (matId > 0.5) { mm = max(mm, smoothstep(0.46, 0.76, upDot) * 0.86); }
    let snow = smoothstep(32.0, 50.0, p.y + (grain - 0.5) * 10.0) * smoothstep(0.26, 0.60, upDot);
    m.albedo = mix(mix(rock, moss, mm), vec3<f32>(0.90, 0.93, 0.98) * (0.95 + 0.06 * mNoise), snow);
    m.roughness = mix(mix(0.86, 0.94, mm), 0.52, snow);
    m.spec = mix(0.028, 0.08, snow);
    m.snowMask = snow;
    m.rockMask = (1.0 - snow) * (1.0 - mm);
  }
  if (waterY > -100.0) {
    let wet = 1.0 - smoothstep(waterY - 0.15, waterY + 0.72, p.y);
    m.albedo = m.albedo * mix(1.0, 0.42, wet);
    m.roughness = mix(m.roughness, 0.22, wet);
    m.spec = mix(m.spec, 0.14, wet);
  }
  return m;
}

fn shadeSolid(p: vec3<f32>, rd: vec3<f32>, t: f32, matId: f32, sunDir: vec3<f32>, sc: i32, waterY: f32, shSteps: i32, hiDetail: bool) -> vec3<f32> {
  let geomN = calcNormal(p, t);
  var mat = evalMaterial(p, geomN, matId, sc, waterY);
  var n = geomN;
  var crackAO: f32 = 1.0;
  if (hiDetail) {
    let bm = microBump(p, geomN, t, sc, mat.rockMask);
    n = bm.xyz;
    crackAO = bm.w;
  }
  mat.albedo = mat.albedo * crackAO;
  let v = -rd;
  let h = normalize(sunDir + v);
  let ndl = max(dot(n, sunDir), 0.0);
  let ndh = max(dot(n, h), 0.0);
  let golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  let sunCol = mix(vec3<f32>(2.95, 2.65, 2.25), vec3<f32>(3.55, 1.92, 0.98), golden);
  let skyAmb = mix(vec3<f32>(0.28, 0.44, 0.74), vec3<f32>(0.30, 0.36, 0.58), golden);
  let bounceCol = select(select(vec3<f32>(0.18, 0.16, 0.13), vec3<f32>(0.48, 0.22, 0.09), sc == 3), vec3<f32>(0.32, 0.16, 0.09), sc == 2);
  let sh = select(0.0, softShadow(p + geomN * 0.35, sunDir, 68.0, shSteps), ndl > 0.001);
  let ao = calcAO(p, geomN) * crackAO;
  let alpha = mat.roughness * mat.roughness;
  let a2 = alpha * alpha;
  let denom = ndh * ndh * (a2 - 1.0) + 1.0;
  let D = a2 / max(PI * denom * denom, 1e-5);
  let F = mat.spec + (1.0 - mat.spec) * pow(max(1.0 - max(dot(h, v), 0.0), 0.0), 5.0);
  var spec = sunCol * (D * F * 0.28) * ndl * sh;
  var sss = vec3<f32>(0.0);
  if (mat.snowMask > 0.05) {
    let wrap = max(0.0, (dot(n, sunDir) + 0.55) / 1.55);
    sss = vec3<f32>(0.24, 0.40, 0.68) * wrap * mat.snowMask * (0.35 + 0.65 * ao);
    let glint = pow(max(hash31(floor(p * 18.0)), 0.0), 28.0) * smoothstep(0.6, 0.95, ndh);
    spec = spec + sunCol * glint * mat.snowMask * sh * 4.5;
  }
  let skyWrap = 0.22 + 0.78 * clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
  let hemi = mix(bounceCol, skyAmb, skyWrap) * 1.35;
  let rimSky = skyAmb * (0.25 * max(dot(n, normalize(vec3<f32>(-sunDir.x, 0.65, -sunDir.z))), 0.0));
  return mat.albedo * sunCol * ndl * sh + spec + mat.albedo * (hemi + rimSky) * pow(max(ao, 0.0), 1.25) + sss;
}

fn waterHeight(p_in: vec2<f32>, time: f32, sc: i32, dist: f32) -> f32 {
  let amp = select(0.073, 0.119, sc == 4);
  var h: f32 = 0.0;
  let f: f32 = 0.24;
  var a: f32 = amp;
  var q = p_in;
  for (var i: i32 = 0; i < 4; i = i + 1) {
    let fi = f32(i);
    let fade = exp(-dist * 0.014 * fi);
    let drift = vec2<f32>(time * (0.38 + fi * 0.14), -time * (0.22 + fi * 0.09));
    h = h + (noise2(q * f + drift) - 0.5) * a * fade;
    q = rot2(q) * 1.92;
    a = a * 0.48;
  }
  return h;
}

fn waterNormal(p: vec2<f32>, time: f32, sc: i32, dist: f32) -> vec3<f32> {
  let e = max(0.08, 0.0022 * dist);
  let h0 = waterHeight(p, time, sc, dist);
  let hx = waterHeight(p + vec2<f32>(e, 0.0), time, sc, dist);
  let hz = waterHeight(p + vec2<f32>(0.0, e), time, sc, dist);
  return normalize(vec3<f32>(h0 - hx, e, h0 - hz));
}

fn shadeWater(wp: vec3<f32>, rd: vec3<f32>, sunDir: vec3<f32>, time: f32, sc: i32, waterY: f32, isFast: bool, tWater: f32) -> vec3<f32> {
  let wn = waterNormal(wp.xz, time, sc, tWater);
  let v = -rd;
  let fres = 0.02 + 0.98 * pow(max(1.0 - max(dot(wn, v), 0.0), 0.0), 5.0);
  let bedDist = max(0.0, mapScene(wp + vec3<f32>(0.0, -0.5, 0.0), true).x + 0.5);
  let depth = clamp(bedDist * 1.4, 0.0, 14.0);
  let absorb = select(vec3<f32>(0.45, 0.11, 0.05), vec3<f32>(0.32, 0.14, 0.09), sc == 4);
  let trans = exp(-absorb * depth * 0.72);
  let shallowCol = select(vec3<f32>(0.05, 0.30, 0.36), vec3<f32>(0.03, 0.10, 0.14), sc == 4);
  let deepCol = select(vec3<f32>(0.01, 0.055, 0.13), vec3<f32>(0.01, 0.03, 0.06), sc == 4);
  var waterBody = mix(deepCol, shallowCol, trans.g);
  let foamEdge = (1.0 - smoothstep(0.05, 0.65, bedDist)) * (0.45 + 0.55 * noise2(wp.xz * 2.1 + time * 0.35));
  waterBody = mix(waterBody, vec3<f32>(0.75, 0.85, 0.90), foamEdge * 0.28);

  var rRd = reflect(rd, wn);
  if (rRd.y < 0.01) { rRd = normalize(vec3<f32>(rRd.x, 0.01, rRd.z)); }
  let rRo = wp + vec3<f32>(0.0, 0.15, 0.0);
  var rt: f32 = 0.35;
  let rSteps = select(16, 12, isFast);
  var rHit: f32 = -1.0;
  var rMat: f32 = 0.0;
  for (var i: i32 = 0; i < 16; i = i + 1) {
    if (i >= rSteps || rt > 180.0) { break; }
    let h = mapScene(rRo + rRd * rt, true);
    if (h.x < max(0.08, 0.008 * rt)) {
      rHit = rt;
      rMat = h.y;
      break;
    }
    rt = rt + max(h.x * 1.15, 0.45);
  }
  var refl: vec3<f32>;
  if (rHit > 0.0) {
    refl = shadeSolid(rRo + rRd * rHit, rRd, rHit, rMat, sunDir, sc, waterY, select(8, 6, isFast), false);
    refl = mix(refl, evalFogSky(rRd, sunDir, sc), clamp(1.0 - exp(-rHit * 0.0018), 0.0, 0.55));
  } else {
    refl = evalSky(rRd, sunDir, sc);
    let cl = raymarchClouds(rRo, rRd, sunDir, time, sc, select(6, 4, isFast));
    refl = refl * (1.0 - cl.a) + cl.rgb;
  }
  let h = normalize(sunDir + v);
  let ndh = max(dot(wn, h), 0.0);
  let ndl = max(dot(wn, sunDir), 0.0);
  let a2 = 0.032 * 0.032;
  let denom = ndh * ndh * (a2 - 1.0) + 1.0;
  let D = a2 / max(PI * denom * denom, 1e-6);
  let golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  let sunCol = mix(vec3<f32>(2.8, 2.5, 2.1), vec3<f32>(3.4, 1.75, 0.85), golden);
  let glitter = sunCol * D * fres * 0.22 * ndl;
  let wSh = softShadow(wp + vec3<f32>(0.0, 0.15, 0.0), sunDir, 68.0, select(12, 8, isFast));
  return mix(waterBody * (0.42 + 0.58 * wSh), refl, clamp(fres * 1.12, 0.06, 0.96)) + glitter * wSh;
}

fn evalGodRays(ro: vec3<f32>, rd: vec3<f32>, maxT: f32, sunDir: vec3<f32>, time: f32, sc: i32, steps: i32, fc: vec2<f32>) -> vec3<f32> {
  let mu = dot(rd, sunDir);
  if (mu < 0.05) { return vec3<f32>(0.0); }
  let marchT = min(maxT, 84.0);
  let dt = marchT / f32(steps);
  var t = dt * hash21(fc + fract(time * 7.3) * 100.0);
  let phase = pow(max(mu * 0.5 + 0.5, 0.0), 8.0);
  let golden = 1.0 - smoothstep(0.02, 0.48, clamp(sunDir.y, 0.0, 1.0));
  let rayCol = select(select(mix(vec3<f32>(1.10, 1.02, 0.90), vec3<f32>(1.55, 0.84, 0.40), golden), vec3<f32>(1.55, 0.68, 0.28), sc == 3), vec3<f32>(1.50, 0.80, 0.34), sc == 2);
  var accum: f32 = 0.0;
  for (var i: i32 = 0; i < 12; i = i + 1) {
    if (i >= steps) { break; }
    let p = ro + rd * t;
    let d1 = mapScene(p + sunDir * 6.0, true).x;
    let d2 = mapScene(p + sunDir * 19.0, true).x;
    let v = smoothstep(-0.3, 1.2, min(d1, d2));
    accum = accum + v * exp(-max(p.y - 1.5, 0.0) * 0.075) * dt;
    t = t + dt;
  }
  return rayCol * (accum * 0.0056 * phase);
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
  let dims = vec2<u32>(u32(U.u9.x + 0.5), u32(U.u9.y + 0.5));
  if (gid.x >= dims.x || gid.y >= dims.y) { return; }
  let sc = i32(U.u11.x + 0.5);
  let isFast = U.u11.y > 0.5;
  let godRaysOn = U.u11.w > 0.5;
  let time = U.u0.w;
  let eye = U.u0.xyz;
  let sunDir = normalize(U.u8.xyz);
  let waterY = getWaterLevel();
  let farDist = getFarDist();
  let fc = vec2<f32>(f32(gid.x) + 0.5, f32(gid.y) + 0.5);
  let ndc = vec2<f32>((fc.x + U.u10.x) / U.u9.x * 2.0 - 1.0, 1.0 - (fc.y + U.u10.y) / U.u9.y * 2.0);
  let rd = normalize(U.u3.xyz + U.u1.xyz * (ndc.x * U.u2.w * U.u1.w) + U.u2.xyz * (ndc.y * U.u1.w));

  let cUv = (fc / U.u9.xy) * U.u9.zw - 0.5;
  let ci = vec2<i32>(floor(cUv));
  let cMax = vec2<i32>(i32(U.u9.z) - 1, i32(U.u9.w) - 1);
  let t00 = textureLoad(coneTex, clamp(ci, vec2<i32>(0), cMax), 0).r;
  let t10 = textureLoad(coneTex, clamp(ci + vec2<i32>(1, 0), vec2<i32>(0), cMax), 0).r;
  let t01 = textureLoad(coneTex, clamp(ci + vec2<i32>(0, 1), vec2<i32>(0), cMax), 0).r;
  let t11 = textureLoad(coneTex, clamp(ci + vec2<i32>(1, 1), vec2<i32>(0), cMax), 0).r;
  let tStart = max(0.0, min(min(t00, t10), min(t01, t11)) - 0.25);
  let tWater = select(farDist, (waterY - eye.y) / rd.y, rd.y < -0.0008 && waterY > -100.0 && eye.y > waterY);
  let maxT = min(farDist, tWater + 0.5);

  var t = tStart;
  var hitT: f32 = -1.0;
  var hitMat: f32 = 0.0;
  var bestH: f32 = 1e6;
  var bestT: f32 = -1.0;
  var bestMat: f32 = 0.0;
  let maxSteps = select(96, 64, isFast);
  for (var i: i32 = 0; i < 96; i = i + 1) {
    if (i >= maxSteps || t > maxT) { break; }
    let h = mapScene(eye + rd * t, false);
    let eps = max(0.001, 0.0014 * t);
    if (h.x < bestH) {
      bestH = h.x;
      bestT = t;
      bestMat = h.y;
    }
    if (h.x < eps) {
      hitT = t;
      hitMat = h.y;
      break;
    }
    t = t + max(h.x * 0.90, eps * 0.90);
  }
  if (hitT < 0.0 && bestT > 0.0 && bestH < max(0.003, 0.0042 * bestT)) {
    hitT = bestT;
    hitMat = bestMat;
  }

  var col: vec3<f32>;
  var outDepth = farDist;
  if (hitT > 0.0 && hitT < tWater) {
    let wp = eye + rd * hitT;
    outDepth = hitT;
    col = shadeSolid(wp, rd, hitT, hitMat, sunDir, sc, waterY, select(12, 10, isFast), !isFast);
    let fogAmt = 1.0 - exp(-hitT * select(0.0014, 0.0022, sc == 4));
    let hAtt = exp(-max(wp.y, 0.0) * 0.032);
    col = mix(col, evalFogSky(normalize(vec3<f32>(rd.x, max(rd.y, 0.02), rd.z)), sunDir, sc), clamp(fogAmt * (0.50 + 0.50 * hAtt), 0.0, 0.55));
  } else if (waterY > -100.0 && rd.y < -0.0008 && eye.y > waterY && tWater < farDist) {
    let wp = eye + rd * tWater;
    outDepth = tWater;
    col = shadeWater(wp, rd, sunDir, time, sc, waterY, isFast, tWater);
    let fogAmt = 1.0 - exp(-tWater * select(0.0016, 0.0024, sc == 4));
    col = mix(col, evalFogSky(normalize(vec3<f32>(rd.x, max(rd.y, 0.02), rd.z)), sunDir, sc), clamp(fogAmt, 0.0, 0.52));
  } else {
    col = evalSky(rd, sunDir, sc);
    if (rd.y > 0.025) {
      let cl = raymarchClouds(eye, rd, sunDir, time, sc, select(14, 8, isFast));
      col = col * (1.0 - cl.a) + cl.rgb;
    } else if (sc == 3 && rd.y < -0.01) {
      let cs = raymarchCloudSea(eye, rd, sunDir, time, select(12, 8, isFast));
      col = mix(col, cs.rgb, cs.a);
    }
  }
  if (godRaysOn) {
    col = col + evalGodRays(eye, rd, outDepth, sunDir, time, sc, select(10, 8, isFast), fc);
  }
  col = clamp(col, vec3<f32>(0.0), vec3<f32>(64.0));
  textureStore(outHdr, vec2<i32>(i32(gid.x), i32(gid.y)), vec4<f32>(col, outDepth));
}
`;

  const WGSL_PASS3_TAA = `
struct Uniforms {
  u0: vec4<f32>, u1: vec4<f32>, u2: vec4<f32>, u3: vec4<f32>,
  u4: vec4<f32>, u5: vec4<f32>, u6: vec4<f32>, u7: vec4<f32>,
  u8: vec4<f32>, u9: vec4<f32>, u10: vec4<f32>, u11: vec4<f32>,
};
@group(0) @binding(0) var<uniform> U: Uniforms;
@group(0) @binding(1) var currTex: texture_2d<f32>;
@group(0) @binding(2) var histTex: texture_2d<f32>;
@group(0) @binding(3) var linSamp: sampler;
@group(0) @binding(4) var outHist: texture_storage_2d<rgba16float, write>;

fn rgbToYCoCg(c: vec3<f32>) -> vec3<f32> {
  return vec3<f32>(0.25*c.r+0.5*c.g+0.25*c.b, 0.5*c.r-0.5*c.b, -0.25*c.r+0.5*c.g-0.25*c.b);
}
fn yCoCgToRgb(c: vec3<f32>) -> vec3<f32> {
  let tmp = c.x - c.z;
  return vec3<f32>(tmp + c.y, c.x + c.z, tmp - c.y);
}

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) gid: vec3<u32>) {
  let dims = vec2<u32>(u32(U.u9.x + 0.5), u32(U.u9.y + 0.5));
  if (gid.x >= dims.x || gid.y >= dims.y) { return; }
  let ip = vec2<i32>(i32(gid.x), i32(gid.y));
  let maxP = vec2<i32>(i32(dims.x) - 1, i32(dims.y) - 1);
  let curr = textureLoad(currTex, ip, 0);
  if (U.u4.w < 0.5 || U.u7.w < 0.5) {
    textureStore(outHist, ip, curr);
    return;
  }
  let fc = vec2<f32>(f32(gid.x) + 0.5, f32(gid.y) + 0.5);
  let uv = fc / U.u9.xy;
  let ndc = vec2<f32>(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let rd = normalize(U.u3.xyz + U.u1.xyz * (ndc.x * U.u2.w * U.u1.w) + U.u2.xyz * (ndc.y * U.u1.w));
  let wp = U.u0.xyz + rd * min(curr.a, 1000.0);
  let rel = wp - U.u4.xyz;
  let pz = dot(rel, U.u7.xyz);
  if (pz <= 0.05) {
    textureStore(outHist, ip, curr);
    return;
  }
  let prevNdc = vec2<f32>(dot(rel, U.u5.xyz) / (pz * U.u6.w * U.u5.w), dot(rel, U.u6.xyz) / (pz * U.u5.w));
  let prevUv = vec2<f32>(prevNdc.x * 0.5 + 0.5, 0.5 - prevNdc.y * 0.5);
  if (prevUv.x < 0.0 || prevUv.x > 1.0 || prevUv.y < 0.0 || prevUv.y > 1.0) {
    textureStore(outHist, ip, curr);
    return;
  }
  var m1 = vec3<f32>(0.0);
  var m2 = vec3<f32>(0.0);
  for (var dy: i32 = -1; dy <= 1; dy = dy + 1) {
    for (var dx: i32 = -1; dx <= 1; dx = dx + 1) {
      let s = rgbToYCoCg(textureLoad(currTex, clamp(ip + vec2<i32>(dx, dy), vec2<i32>(0), maxP), 0).rgb);
      m1 = m1 + s;
      m2 = m2 + s * s;
    }
  }
  let mean = m1 / 9.0;
  let sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3<f32>(0.0)));
  let hist = textureSampleLevel(histTex, linSamp, prevUv, 0.0);
  let clampedHist = max(yCoCgToRgb(clamp(rgbToYCoCg(hist.rgb), mean - sigma * 1.15, mean + sigma * 1.15)), vec3<f32>(0.0));
  let blend = mix(0.88, 0.45, clamp(length(prevUv - uv) * 32.0, 0.0, 1.0));
  textureStore(outHist, ip, vec4<f32>(mix(curr.rgb, clampedHist, blend), curr.a));
}
`;

  const WGSL_PRESENT = `
struct Uniforms {
  u0: vec4<f32>, u1: vec4<f32>, u2: vec4<f32>, u3: vec4<f32>,
  u4: vec4<f32>, u5: vec4<f32>, u6: vec4<f32>, u7: vec4<f32>,
  u8: vec4<f32>, u9: vec4<f32>, u10: vec4<f32>, u11: vec4<f32>,
};
@group(0) @binding(0) var<uniform> U: Uniforms;
@group(0) @binding(1) var srcTex: texture_2d<f32>;
@group(0) @binding(2) var linSamp: sampler;

struct VOut {
  @builtin(position) pos: vec4<f32>,
  @location(0) uv: vec2<f32>,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VOut {
  var o: VOut;
  let p = vec2<f32>(select(-1.0, 3.0, vid == 1u), select(-1.0, 3.0, vid == 2u));
  o.pos = vec4<f32>(p, 0.0, 1.0);
  o.uv = vec2<f32>(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  return o;
}

fn hash21(p_in: vec2<f32>) -> f32 {
  var p = fract(p_in * vec2<f32>(123.34, 456.21));
  p = p + dot(p, p + 45.32);
  return fract(p.x * p.y);
}

fn toneAgX(c: vec3<f32>) -> vec3<f32> {
  let agxIn = mat3x3<f32>(
    vec3<f32>(0.842479062253094,  0.0423282422610123, 0.0423756549057051),
    vec3<f32>(0.0784335999999992, 0.878468636469772,  0.0784336),
    vec3<f32>(0.0792237451477643, 0.0791661274605434, 0.879142973793104)
  );
  let agxOut = mat3x3<f32>(
    vec3<f32>( 1.19687900512017,  -0.0528968517574562, -0.0529716355144438),
    vec3<f32>(-0.0980208811401368, 1.15190312990417,   -0.0980434501171241),
    vec3<f32>(-0.0990297440797205,-0.0989611768448433,  1.15107367264116)
  );
  var col = clamp((log2(max(agxIn * max(c, vec3<f32>(0.0)), vec3<f32>(1e-6))) + 12.47393) / 16.5, vec3<f32>(0.0), vec3<f32>(1.0));
  let x2 = col * col;
  let x4 = x2 * x2;
  col = 15.5 * x4 * x2 - 40.14 * x4 * col + 31.96 * x4 - 6.868 * x2 * col + 0.4298 * x2 + 0.1191 * col - 0.00232;
  col = pow(max(agxOut * col, vec3<f32>(0.0)), vec3<f32>(2.2));
  col = pow(max(col, vec3<f32>(0.0)), vec3<f32>(1.10));
  let luma = dot(col, vec3<f32>(0.2126, 0.7152, 0.0722));
  return max(vec3<f32>(luma) + (col - vec3<f32>(luma)) * 1.16, vec3<f32>(0.0));
}

fn toneACES(x: vec3<f32>) -> vec3<f32> {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), vec3<f32>(0.0), vec3<f32>(1.0));
}

fn mapDisplay(hdr: vec3<f32>, expVal: f32, tm: i32) -> vec3<f32> {
  let lin = select(toneAgX(hdr * expVal), toneACES(hdr * expVal), tm == 1);
  return pow(clamp(lin, vec3<f32>(0.0), vec3<f32>(1.0)), vec3<f32>(1.0 / 2.2));
}

@fragment
fn fs_main(in: VOut) -> @location(0) vec4<f32> {
  let expVal = U.u8.w;
  let tm = i32(U.u11.z + 0.5);
  let texel = 1.0 / max(U.u9.xy, vec2<f32>(1.0));
  let se = textureSampleLevel(srcTex, linSamp, in.uv, 0.0);
  let sn = textureSampleLevel(srcTex, linSamp, in.uv + vec2<f32>(0.0, -texel.y), 0.0);
  let ss = textureSampleLevel(srcTex, linSamp, in.uv + vec2<f32>(0.0,  texel.y), 0.0);
  let sw = textureSampleLevel(srcTex, linSamp, in.uv + vec2<f32>(-texel.x, 0.0), 0.0);
  let sr = textureSampleLevel(srcTex, linSamp, in.uv + vec2<f32>( texel.x, 0.0), 0.0);
  let e = mapDisplay(se.rgb, expVal, tm);
  let n = mapDisplay(sn.rgb, expVal, tm);
  let s = mapDisplay(ss.rgb, expVal, tm);
  let w = mapDisplay(sw.rgb, expVal, tm);
  let r = mapDisplay(sr.rgb, expVal, tm);
  let de = max(se.a, 0.1);
  let dMax = max(max(abs(sn.a - se.a), abs(ss.a - se.a)), max(abs(sw.a - se.a), abs(sr.a - se.a)));
  var edgeGate = 1.0 - smoothstep(0.04, 0.09, dMax / de);
  let farEdge: f32 = 270.0;
  let anySky = (sn.a > farEdge) || (ss.a > farEdge) || (sw.a > farEdge) || (sr.a > farEdge);
  if ((se.a < farEdge && anySky) || (se.a >= farEdge)) { edgeGate = 0.0; }
  let mn = min(min(min(n, s), min(w, r)), e);
  let mx = max(max(max(n, s), max(w, r)), e);
  let amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, vec3<f32>(1e-4)), vec3<f32>(0.0), vec3<f32>(1.0)));
  let wt = amp * (select(-0.15, -0.22, U.u11.y > 0.5) * edgeGate);
  var cas = (e + (n + s + w + r) * wt) / max(vec3<f32>(1.0) + 4.0 * wt, vec3<f32>(1e-4));
  let q = in.uv - 0.5;
  cas = cas * (1.0 - dot(q, q) * 0.24);
  let dither = (hash21(in.pos.xy + fract(U.u0.w) * 19.3) - 0.5) / 255.0;
  return vec4<f32>(clamp(cas + dither, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
`;

  // =========================================================================
  // WebGL2 Backend Builder
  // =========================================================================
  function compileGlShader(gl, type, src) {
    const sh = gl.createShader(type);
    gl.shaderSource(sh, src);
    gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
      const log = gl.getShaderInfoLog(sh) || "Shader compile failed";
      gl.deleteShader(sh);
      throw new Error(log);
    }
    return sh;
  }

  function linkGlProgram(gl, vsSrc, fsSrc) {
    const vs = compileGlShader(gl, gl.VERTEX_SHADER, vsSrc);
    const fs = compileGlShader(gl, gl.FRAGMENT_SHADER, fsSrc);
    const prog = gl.createProgram();
    gl.attachShader(prog, vs);
    gl.attachShader(prog, fs);
    gl.linkProgram(prog);
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
      const log = gl.getProgramInfoLog(prog) || "Program link failed";
      gl.deleteProgram(prog);
      throw new Error(log);
    }
    const u = {};
    for (let i = 0; i <= 11; i++) {
      u[`u${i}`] = gl.getUniformLocation(prog, `u${i}`);
    }
    return {
      prog,
      u,
      coneTex: gl.getUniformLocation(prog, "uConeTex"),
      currTex: gl.getUniformLocation(prog, "uCurrTex"),
      histTex: gl.getUniformLocation(prog, "uHistTex"),
      srcTex: gl.getUniformLocation(prog, "uSrcTex"),
    };
  }

  function setGlUniforms(gl, p, data) {
    for (let i = 0; i <= 11; i++) {
      const loc = p.u[`u${i}`];
      if (loc) {
        const o = i * 4;
        gl.uniform4f(loc, data[o], data[o + 1], data[o + 2], data[o + 3]);
      }
    }
  }

  function createGlTarget(gl, w, h, filter) {
    const tex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, tex);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA16F, w, h);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filter);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    const fbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
    const status = gl.checkFramebufferStatus(gl.FRAMEBUFFER);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    if (status !== gl.FRAMEBUFFER_COMPLETE) {
      gl.deleteTexture(tex);
      gl.deleteFramebuffer(fbo);
      throw new Error(`Aether FBO incomplete: 0x${status.toString(16)}`);
    }
    return { tex, fbo, w, h };
  }

  function createWebGl2Backend(canvas) {
    const gl = canvas.getContext("webgl2", {
      alpha: false,
      antialias: false,
      depth: false,
      stencil: false,
      powerPreference: "high-performance",
      preserveDrawingBuffer: false,
    });
    if (!gl) throw new Error("WebGL2 unavailable");

    const extFloat = gl.getExtension("EXT_color_buffer_float");
    const extHalf = gl.getExtension("EXT_color_buffer_half_float");
    if (!extFloat && !extHalf) {
      throw new Error("RGBA16F render target extension unavailable");
    }

    const timerExt = gl.getExtension("EXT_disjoint_timer_query_webgl2");
    let pendingQuery = null;
    let lastGpuMs = 0.0;

    const p1 = linkGlProgram(gl, GLSL_FULLSCREEN_VERT, GLSL_PASS1_FRAG);
    const p2 = linkGlProgram(gl, GLSL_FULLSCREEN_VERT, GLSL_PASS2_FRAG);
    const p3 = linkGlProgram(gl, GLSL_FULLSCREEN_VERT, GLSL_PASS3_TAA_FRAG);
    const p4 = linkGlProgram(gl, GLSL_FULLSCREEN_VERT, GLSL_PASS3_PRESENT_FRAG);
    const vao = gl.createVertexArray();

    let dbgName = "WebGL2 GPU";
    const dbg = gl.getExtension("WEBGL_debug_renderer_info");
    if (dbg) {
      const ren = gl.getParameter(dbg.UNMASKED_RENDERER_WEBGL);
      if (ren) dbgName = String(ren).replace(/ANGLE \((.*)\)/, "$1");
    }

    let coneRt = null;
    let hdrRt = null;
    let histRt = [null, null];
    let histWrite = 0;
    let rtW = 0;
    let rtH = 0;

    function destroyTargets() {
      const list = [coneRt, hdrRt, histRt[0], histRt[1]];
      for (const rt of list) {
        if (rt) {
          gl.deleteTexture(rt.tex);
          gl.deleteFramebuffer(rt.fbo);
        }
      }
      coneRt = null;
      hdrRt = null;
      histRt = [null, null];
    }

    function ensureTargets(w, h) {
      if (rtW === w && rtH === h && coneRt && hdrRt) return false;
      destroyTargets();
      const cw = Math.max(1, Math.ceil(w / 4));
      const ch = Math.max(1, Math.ceil(h / 4));
      coneRt = createGlTarget(gl, cw, ch, gl.NEAREST);
      hdrRt = createGlTarget(gl, w, h, gl.NEAREST);
      histRt[0] = createGlTarget(gl, w, h, gl.LINEAR);
      histRt[1] = createGlTarget(gl, w, h, gl.LINEAR);
      rtW = w;
      rtH = h;
      histWrite = 0;
      return true;
    }

    gl.disable(gl.DEPTH_TEST);
    gl.disable(gl.BLEND);
    gl.disable(gl.CULL_FACE);

    return {
      kind: "webgl2",
      shortLabel: "WebGL2",
      label: "Aether AAA 3-Pass",
      adapterName: dbgName,
      features: extFloat ? "RGBA16F TAA AgX CAS" : "HalfFloat TAA AgX CAS",
      getGpuMs: () => lastGpuMs,
      render(uniforms, internalW, internalH, canvasW, canvasH) {
        const resized = ensureTargets(internalW, internalH);
        if (resized) uniforms[4 * 4 + 3] = 0.0; // invalidate history on resize

        if (timerExt && pendingQuery) {
          const avail = gl.getQueryParameter(pendingQuery, gl.QUERY_RESULT_AVAILABLE);
          const disjoint = gl.getParameter(timerExt.GPU_DISJOINT_EXT);
          if (avail && !disjoint) {
            const ns = gl.getQueryParameter(pendingQuery, gl.QUERY_RESULT);
            lastGpuMs = lastGpuMs > 0 ? lastGpuMs * 0.8 + (ns / 1e6) * 0.2 : ns / 1e6;
            gl.deleteQuery(pendingQuery);
            pendingQuery = null;
          } else if (disjoint) {
            gl.deleteQuery(pendingQuery);
            pendingQuery = null;
          }
        }

        let startedQuery = null;
        if (timerExt && !pendingQuery) {
          startedQuery = gl.createQuery();
          gl.beginQuery(timerExt.TIME_ELAPSED_EXT, startedQuery);
        }

        gl.bindVertexArray(vao);

        // Pass 1: Quarter-res conservative cone-march.
        gl.bindFramebuffer(gl.FRAMEBUFFER, coneRt.fbo);
        gl.viewport(0, 0, coneRt.w, coneRt.h);
        gl.useProgram(p1.prog);
        setGlUniforms(gl, p1, uniforms);
        gl.drawArrays(gl.TRIANGLES, 0, 3);

        // Pass 2: Full-res exact sub-mm SDF + Nishita sky + clouds + water + shadows + god rays.
        gl.bindFramebuffer(gl.FRAMEBUFFER, hdrRt.fbo);
        gl.viewport(0, 0, hdrRt.w, hdrRt.h);
        gl.useProgram(p2.prog);
        setGlUniforms(gl, p2, uniforms);
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, coneRt.tex);
        gl.uniform1i(p2.coneTex, 0);
        gl.drawArrays(gl.TRIANGLES, 0, 3);

        // Pass 3A: TAA motion-vector reprojection + YCoCg neighborhood variance clamp.
        const readIdx = 1 - histWrite;
        gl.bindFramebuffer(gl.FRAMEBUFFER, histRt[histWrite].fbo);
        gl.viewport(0, 0, rtW, rtH);
        gl.useProgram(p3.prog);
        setGlUniforms(gl, p3, uniforms);
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, hdrRt.tex);
        gl.uniform1i(p3.currTex, 0);
        gl.activeTexture(gl.TEXTURE1);
        gl.bindTexture(gl.TEXTURE_2D, histRt[readIdx].tex);
        gl.uniform1i(p3.histTex, 1);
        gl.drawArrays(gl.TRIANGLES, 0, 3);

        // Pass 3B: Analytical AgX/ACES + CAS sharpening to swapchain.
        gl.bindFramebuffer(gl.FRAMEBUFFER, null);
        gl.viewport(0, 0, canvasW, canvasH);
        gl.useProgram(p4.prog);
        setGlUniforms(gl, p4, uniforms);
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, histRt[histWrite].tex);
        gl.uniform1i(p4.srcTex, 0);
        gl.drawArrays(gl.TRIANGLES, 0, 3);

        gl.bindVertexArray(null);
        histWrite = readIdx;

        if (startedQuery) {
          gl.endQuery(timerExt.TIME_ELAPSED_EXT);
          pendingQuery = startedQuery;
        }
        return { resized, coneW: coneRt.w, coneH: coneRt.h };
      },
      dispose() {
        if (timerExt && pendingQuery) gl.deleteQuery(pendingQuery);
        destroyTargets();
        gl.deleteProgram(p1.prog);
        gl.deleteProgram(p2.prog);
        gl.deleteProgram(p3.prog);
        gl.deleteProgram(p4.prog);
        gl.deleteVertexArray(vao);
      },
    };
  }

  // =========================================================================
  // WebGPU 3-Pass Compute + Present Pipeline Builder
  // =========================================================================
  async function createWebGpuBackend(canvas) {
    if (!navigator.gpu) throw new Error("navigator.gpu unavailable");
    const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("No WebGPU adapter found");
    const device = await adapter.requestDevice();
    const ctx = canvas.getContext("webgpu");
    if (!ctx) throw new Error("WebGPU canvas context unavailable");

    const format = navigator.gpu.getPreferredCanvasFormat();
    ctx.configure({ device, format, alphaMode: "opaque" });

    const info = adapter.info || (adapter.requestAdapterInfo ? await adapter.requestAdapterInfo().catch(() => ({})) : {});
    const adapterName = [info.vendor, info.architecture || info.device, info.description].filter(Boolean).join(" ") || "WebGPU Adapter";

    const uBuf = device.createBuffer({
      size: 192,
      usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST,
    });
    const linSamp = device.createSampler({
      magFilter: "linear",
      minFilter: "linear",
      addressModeU: "clamp-to-edge",
      addressModeV: "clamp-to-edge",
    });

    const pipe1 = device.createComputePipeline({
      layout: "auto",
      compute: { module: device.createShaderModule({ code: WGSL_PASS1 }), entryPoint: "cs_main" },
    });
    const pipe2 = device.createComputePipeline({
      layout: "auto",
      compute: { module: device.createShaderModule({ code: WGSL_PASS2 }), entryPoint: "cs_main" },
    });
    const pipe3 = device.createComputePipeline({
      layout: "auto",
      compute: { module: device.createShaderModule({ code: WGSL_PASS3_TAA }), entryPoint: "cs_main" },
    });
    const presMod = device.createShaderModule({ code: WGSL_PRESENT });
    const pipe4 = device.createRenderPipeline({
      layout: "auto",
      vertex: { module: presMod, entryPoint: "vs_main" },
      fragment: { module: presMod, entryPoint: "fs_main", targets: [{ format }] },
      primitive: { topology: "triangle-list" },
    });

    let coneTex = null;
    let hdrTex = null;
    let histTex = [null, null];
    let bg1 = null;
    let bg2 = null;
    let bg3 = [null, null];
    let bg4 = [null, null];
    let rtW = 0;
    let rtH = 0;
    let coneW = 0;
    let coneH = 0;
    let histWrite = 0;
    let disposed = false;

    function destroyTextures() {
      if (coneTex) coneTex.destroy();
      if (hdrTex) hdrTex.destroy();
      if (histTex[0]) histTex[0].destroy();
      if (histTex[1]) histTex[1].destroy();
      coneTex = null;
      hdrTex = null;
      histTex = [null, null];
    }

    function ensureTextures(w, h) {
      if (rtW === w && rtH === h && coneTex && hdrTex) return false;
      destroyTextures();
      rtW = w;
      rtH = h;
      coneW = Math.max(1, Math.ceil(w / 4));
      coneH = Math.max(1, Math.ceil(h / 4));
      const usage = GPUTextureUsage.STORAGE_BINDING | GPUTextureUsage.TEXTURE_BINDING;
      coneTex = device.createTexture({ size: [coneW, coneH], format: "rgba16float", usage });
      hdrTex = device.createTexture({ size: [w, h], format: "rgba16float", usage });
      histTex[0] = device.createTexture({ size: [w, h], format: "rgba16float", usage });
      histTex[1] = device.createTexture({ size: [w, h], format: "rgba16float", usage });

      const cView = coneTex.createView();
      const hView = hdrTex.createView();
      const hi0 = histTex[0].createView();
      const hi1 = histTex[1].createView();

      bg1 = device.createBindGroup({
        layout: pipe1.getBindGroupLayout(0),
        entries: [
          { binding: 0, resource: { buffer: uBuf } },
          { binding: 1, resource: cView },
        ],
      });
      bg2 = device.createBindGroup({
        layout: pipe2.getBindGroupLayout(0),
        entries: [
          { binding: 0, resource: { buffer: uBuf } },
          { binding: 1, resource: cView },
          { binding: 2, resource: hView },
        ],
      });
      bg3 = [
        device.createBindGroup({
          layout: pipe3.getBindGroupLayout(0),
          entries: [
            { binding: 0, resource: { buffer: uBuf } },
            { binding: 1, resource: hView },
            { binding: 2, resource: hi1 },
            { binding: 3, resource: linSamp },
            { binding: 4, resource: hi0 },
          ],
        }),
        device.createBindGroup({
          layout: pipe3.getBindGroupLayout(0),
          entries: [
            { binding: 0, resource: { buffer: uBuf } },
            { binding: 1, resource: hView },
            { binding: 2, resource: hi0 },
            { binding: 3, resource: linSamp },
            { binding: 4, resource: hi1 },
          ],
        }),
      ];
      bg4 = [
        device.createBindGroup({
          layout: pipe4.getBindGroupLayout(0),
          entries: [
            { binding: 0, resource: { buffer: uBuf } },
            { binding: 1, resource: hi0 },
            { binding: 2, resource: linSamp },
          ],
        }),
        device.createBindGroup({
          layout: pipe4.getBindGroupLayout(0),
          entries: [
            { binding: 0, resource: { buffer: uBuf } },
            { binding: 1, resource: hi1 },
            { binding: 2, resource: linSamp },
          ],
        }),
      ];
      histWrite = 0;
      return true;
    }

    return {
      kind: "webgpu",
      shortLabel: "WebGPU",
      label: "Aether AAA Compute",
      adapterName,
      features: "WGSL 3-Pass TAA AgX CAS",
      getGpuMs: () => 0.0,
      render(uniforms, internalW, internalH) {
        if (disposed) return { resized: false, coneW: 0, coneH: 0 };
        const resized = ensureTextures(internalW, internalH);
        if (resized) uniforms[4 * 4 + 3] = 0.0;
        device.queue.writeBuffer(uBuf, 0, uniforms);

        const enc = device.createCommandEncoder();
        const c1 = enc.beginComputePass();
        c1.setPipeline(pipe1);
        c1.setBindGroup(0, bg1);
        c1.dispatchWorkgroups(Math.ceil(coneW / 8), Math.ceil(coneH / 8));
        c1.end();

        const c2 = enc.beginComputePass();
        c2.setPipeline(pipe2);
        c2.setBindGroup(0, bg2);
        c2.dispatchWorkgroups(Math.ceil(internalW / 8), Math.ceil(internalH / 8));
        c2.end();

        const c3 = enc.beginComputePass();
        c3.setPipeline(pipe3);
        c3.setBindGroup(0, bg3[histWrite]);
        c3.dispatchWorkgroups(Math.ceil(internalW / 8), Math.ceil(internalH / 8));
        c3.end();

        const view = ctx.getCurrentTexture().createView();
        const rp = enc.beginRenderPass({
          colorAttachments: [{
            view,
            loadOp: "clear",
            storeOp: "store",
            clearValue: { r: 0, g: 0, b: 0, a: 1 },
          }],
        });
        rp.setPipeline(pipe4);
        rp.setBindGroup(0, bg4[histWrite]);
        rp.draw(3, 1, 0, 0);
        rp.end();

        device.queue.submit([enc.finish()]);
        histWrite = 1 - histWrite;
        return { resized, coneW, coneH };
      },
      dispose() {
        disposed = true;
        destroyTextures();
        uBuf.destroy();
        device.destroy();
      },
    };
  }

  // =========================================================================
  // Standalone Controller (Zero WASM Stall, 0.05 ms CPU/frame!)
  // =========================================================================
  function createController(containerEl) {
    let canvas = document.createElement("canvas");
    canvas.id = "aether-canvas";
    canvas.tabIndex = 0;
    canvas.setAttribute("aria-label", "Aether AAA procedural world viewport");
    Object.assign(canvas.style, {
      position: "absolute",
      inset: "0",
      width: "100%",
      height: "100%",
      margin: "auto",
      display: "none",
      cursor: "grab",
      background: "#060608",
    });
    const statusEl = containerEl.querySelector(".status-pill");
    if (statusEl) {
      containerEl.insertBefore(canvas, statusEl);
    } else {
      containerEl.appendChild(canvas);
    }

    let backend = null;
    let initSeq = 0;
    let preferredMode = "auto";
    let sceneId = 0;
    let qualityFast = false; // false = AAA-Ultra, true = 1K-Fast
    let taaEnabled = true;
    let tonemapMode = 0; // 0 = AgX, 1 = ACES
    let godRaysEnabled = true;
    let sunAnim = false;
    let flythrough = false;
    let flyTime = 0.0;
    let time = 0.0;
    let frameIndex = 0;
    let historyValid = false;
    let lastCpuMs = 0.0;

    let eye = [0, 0, 0];
    let yaw = 0;
    let pitch = 0;
    let prevEye = [0, 0, 0];
    let prevRight = [1, 0, 0];
    let prevUp = [0, 1, 0];
    let prevAhead = [0, 0, -1];
    let prevTanHalfFov = 0.48;
    let prevAspect = 16 / 9;
    let prevJitter = [0, 0];
    let sunAngle = 0.0;

    const uniforms = new Float32Array(48);

    function resetCamera(id) {
      const sc = AETHER_SCENES[id] || AETHER_SCENES[0];
      sceneId = sc.id;
      eye = sc.eye.slice();
      const yp = yawPitchFromLook(eye, sc.target);
      yaw = yp.yaw;
      pitch = yp.pitch;
      sunAngle = 0.0;
      flythrough = false;
      flyTime = 0.0;
      historyValid = false;
    }

    resetCamera(0);

    function replaceCanvas() {
      const next = document.createElement("canvas");
      next.id = "aether-canvas";
      next.tabIndex = 0;
      next.setAttribute("aria-label", "Aether AAA procedural world viewport");
      next.style.cssText = canvas.style.cssText;
      canvas.replaceWith(next);
      canvas = next;
      return canvas;
    }

    async function init(mode) {
      preferredMode = mode || "auto";
      const seq = ++initSeq;
      if (backend) {
        backend.dispose();
        backend = null;
      }
      replaceCanvas();
      historyValid = false;

      const tryWebGpu = Boolean(navigator.gpu && (preferredMode === "auto" || preferredMode === "webgpu"));
      let fallbackErr = "";

      if (tryWebGpu) {
        try {
          const b = await createWebGpuBackend(canvas);
          if (seq !== initSeq) {
            b.dispose();
            return b;
          }
          backend = b;
          return backend;
        } catch (err) {
          fallbackErr = err.message;
          replaceCanvas();
        }
      }

      try {
        const b = createWebGl2Backend(canvas);
        if (seq !== initSeq) {
          b.dispose();
          return b;
        }
        backend = b;
        if (fallbackErr) {
          backend.adapterName = `${backend.adapterName} (WebGPU fallback)`;
        }
        return backend;
      } catch (err) {
        throw new Error(fallbackErr ? `${fallbackErr}; ${err.message}` : err.message);
      }
    }

    function setVisible(vis) {
      canvas.style.display = vis ? "block" : "none";
      if (vis) historyValid = false;
    }

    function syncSize(frameRect) {
      const isFs = Boolean(document.fullscreenElement === containerEl || document.webkitFullscreenElement === containerEl);
      if (isFs) {
        canvas.style.width = "min(100vw, 177.78vh)";
        canvas.style.height = "min(100vh, 56.25vw)";
      } else {
        canvas.style.width = "100%";
        canvas.style.height = "100%";
      }
      const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
      const cw = Math.max(640, Math.min(1920, Math.round(frameRect.width * dpr)));
      const ch = Math.max(360, Math.min(1080, Math.round(frameRect.height * dpr)));
      if (canvas.width !== cw || canvas.height !== ch) {
        canvas.width = cw;
        canvas.height = ch;
        historyValid = false;
      }
      const scale = qualityFast ? 0.72 : 1.0;
      const iw = Math.max(320, Math.round(cw * scale));
      const ih = Math.max(180, Math.round(ch * scale));
      return { cw, ch, iw, ih };
    }

    function stepAndRender(dtMs, forward, rightMove, upMove, dx, dy, turnInput, frameRect) {
      if (!backend) return null;
      const t0 = performance.now();
      const dt = Math.min(0.05, Math.max(0.001, dtMs * 0.001));
      time += dt;

      const sc = AETHER_SCENES[sceneId];

      if (flythrough) {
        flyTime += dt;
        const ph = (flyTime / 10.0) * Math.PI * 2.0;
        if (sceneId === 0) {
          // Sweeping 10s cinematic glide straight under the cathedral arch & back over the lagoon!
          const tz = 12.0 + Math.cos(ph) * 20.0;
          const tx = Math.sin(ph) * 7.5;
          const ty = 6.2 + Math.sin(ph * 2.0) * 1.6 + (tz < 0.0 ? 1.5 : 0.0);
          eye = [tx, ty, tz];
          const look = [0.0, 8.2, -6.0];
          const yp = yawPitchFromLook(eye, look);
          yaw = yp.yaw;
          pitch = yp.pitch;
        } else if (sceneId === 1) {
          eye = [Math.sin(ph) * 32.0, 28.0 + Math.cos(ph) * 7.0, 56.0 + Math.cos(ph) * 18.0];
          const yp = yawPitchFromLook(eye, [3.0, 28.0, -24.0]);
          yaw = yp.yaw;
          pitch = yp.pitch;
        } else if (sceneId === 2) {
          const tz = 14.0 + Math.cos(ph) * 28.0;
          const tx = -Math.sin(tz * 0.032) * 8.0 + Math.sin(ph) * 3.8;
          eye = [tx, 7.6 + Math.sin(ph * 2.0) * 1.8, tz];
          const yp = yawPitchFromLook(eye, [0.0, 10.6, -12.0]);
          yaw = yp.yaw;
          pitch = yp.pitch;
        } else if (sceneId === 3) {
          eye = [Math.sin(ph) * 52.0, 24.0 + Math.sin(ph * 2.0) * 5.0, Math.cos(ph) * 58.0 - 12.0];
          const yp = yawPitchFromLook(eye, [2.0, 16.0, -10.0]);
          yaw = yp.yaw;
          pitch = yp.pitch;
        } else {
          const tz = 24.0 + Math.cos(ph) * 24.0;
          const tx = Math.sin(tz * 0.024) * 9.0 - Math.sin(ph) * 3.8;
          eye = [tx, 12.4 + Math.sin(ph * 2.0) * 2.2, tz];
          const yp = yawPitchFromLook(eye, [0.0, 13.0, -28.0]);
          yaw = yp.yaw;
          pitch = yp.pitch;
        }
      } else {
        if (dx !== 0 || dy !== 0) {
          yaw += dx * 0.0038;
          pitch = Math.max(-1.42, Math.min(1.42, pitch - dy * 0.0038));
        }
        if (turnInput !== 0) {
          yaw += turnInput * dt * 1.45;
        }
        const bMove = basisFromYawPitch(yaw, pitch);
        const speed = qualityFast ? 22.0 : 18.0;
        eye[0] += (bMove.ahead[0] * forward + bMove.right[0] * rightMove) * speed * dt;
        eye[1] += (bMove.ahead[1] * forward + bMove.right[1] * rightMove + upMove) * speed * dt;
        eye[2] += (bMove.ahead[2] * forward + bMove.right[2] * rightMove) * speed * dt;
        // Keep above water plane so user stays over the glacial lagoon cleanly.
        if (sc.hasWater && eye[1] < sc.waterLevel + 0.8) eye[1] = sc.waterLevel + 0.8;
      }

      if (sunAnim) {
        sunAngle += dt * 0.28;
      }
      const baseSun = sc.sunDir;
      const cs = Math.cos(sunAngle);
      const sn = Math.sin(sunAngle);
      const sunDir = norm3([
        baseSun[0] * cs - baseSun[2] * sn,
        Math.max(0.08, Math.min(0.88, baseSun[1] + Math.sin(sunAngle * 1.4) * 0.14)),
        baseSun[0] * sn + baseSun[2] * cs,
      ]);

      const { cw, ch, iw, ih } = syncSize(frameRect);
      const coneW = Math.max(1, Math.ceil(iw / 4));
      const coneH = Math.max(1, Math.ceil(ih / 4));
      const tanHalfFov = Math.tan((sc.fovDeg * Math.PI / 180.0) * 0.5);
      const aspect = cw / Math.max(ch, 1);
      const b = basisFromYawPitch(yaw, pitch);

      const jIdx = (frameIndex & 15) * 2;
      const jx = taaEnabled ? HALTON_JITTER[jIdx] : 0.0;
      const jy = taaEnabled ? HALTON_JITTER[jIdx + 1] : 0.0;

      // Pack 12 x vec4 uniform buffer (zero GC allocations!).
      uniforms[0] = eye[0]; uniforms[1] = eye[1]; uniforms[2] = eye[2]; uniforms[3] = time;
      uniforms[4] = b.right[0]; uniforms[5] = b.right[1]; uniforms[6] = b.right[2]; uniforms[7] = tanHalfFov;
      uniforms[8] = b.up[0]; uniforms[9] = b.up[1]; uniforms[10] = b.up[2]; uniforms[11] = aspect;
      uniforms[12] = b.ahead[0]; uniforms[13] = b.ahead[1]; uniforms[14] = b.ahead[2]; uniforms[15] = frameIndex;
      uniforms[16] = prevEye[0]; uniforms[17] = prevEye[1]; uniforms[18] = prevEye[2]; uniforms[19] = historyValid ? 1.0 : 0.0;
      uniforms[20] = prevRight[0]; uniforms[21] = prevRight[1]; uniforms[22] = prevRight[2]; uniforms[23] = prevTanHalfFov;
      uniforms[24] = prevUp[0]; uniforms[25] = prevUp[1]; uniforms[26] = prevUp[2]; uniforms[27] = prevAspect;
      uniforms[28] = prevAhead[0]; uniforms[29] = prevAhead[1]; uniforms[30] = prevAhead[2]; uniforms[31] = taaEnabled ? 1.0 : 0.0;
      uniforms[32] = sunDir[0]; uniforms[33] = sunDir[1]; uniforms[34] = sunDir[2]; uniforms[35] = sc.exposure;
      uniforms[36] = iw; uniforms[37] = ih; uniforms[38] = coneW; uniforms[39] = coneH;
      uniforms[40] = jx; uniforms[41] = jy; uniforms[42] = prevJitter[0]; uniforms[43] = prevJitter[1];
      uniforms[44] = sceneId; uniforms[45] = qualityFast ? 1.0 : 0.0; uniforms[46] = tonemapMode; uniforms[47] = godRaysEnabled ? 1.0 : 0.0;

      const res = backend.render(uniforms, iw, ih, cw, ch);

      prevEye[0] = eye[0]; prevEye[1] = eye[1]; prevEye[2] = eye[2];
      prevRight[0] = b.right[0]; prevRight[1] = b.right[1]; prevRight[2] = b.right[2];
      prevUp[0] = b.up[0]; prevUp[1] = b.up[1]; prevUp[2] = b.up[2];
      prevAhead[0] = b.ahead[0]; prevAhead[1] = b.ahead[1]; prevAhead[2] = b.ahead[2];
      prevTanHalfFov = tanHalfFov;
      prevAspect = aspect;
      prevJitter[0] = jx; prevJitter[1] = jy;
      historyValid = true;
      frameIndex++;

      const cpuMs = performance.now() - t0;
      lastCpuMs = lastCpuMs > 0 ? lastCpuMs * 0.85 + cpuMs * 0.15 : cpuMs;

      return {
        iw,
        ih,
        cw,
        ch,
        coneW: res.coneW,
        coneH: res.coneH,
        cpuMs: lastCpuMs,
        gpuMs: backend.getGpuMs(),
        sceneName: sc.name,
        sceneId,
        presetName: qualityFast ? "1K-Fast" : "AAA-Ultra",
        backendKind: backend.kind,
        draws: backend.kind === "webgpu" ? 4 : 4,
      };
    }

    return {
      getCanvas: () => canvas,
      getBackend: () => backend,
      getSceneId: () => sceneId,
      getSceneName: () => AETHER_SCENES[sceneId].name,
      getPresetName: () => (qualityFast ? "1K-Fast" : "AAA-Ultra"),
      isFlythrough: () => flythrough,
      isSunAnim: () => sunAnim,
      isTaa: () => taaEnabled,
      getTonemap: () => tonemapMode,
      isGodRays: () => godRaysEnabled,
      init,
      setVisible,
      setScene(id) {
        const next = ((id % AETHER_SCENES.length) + AETHER_SCENES.length) % AETHER_SCENES.length;
        resetCamera(next);
      },
      nextScene() {
        resetCamera((sceneId + 1) % AETHER_SCENES.length);
      },
      resetScene() {
        resetCamera(sceneId);
      },
      toggleFlythrough() {
        flythrough = !flythrough;
        if (flythrough) flyTime = 0.0;
        historyValid = false;
      },
      toggleSunAnim() {
        sunAnim = !sunAnim;
      },
      toggleQuality() {
        qualityFast = !qualityFast;
        historyValid = false;
      },
      toggleTaa() {
        taaEnabled = !taaEnabled;
        historyValid = false;
      },
      setTaa(v) {
        taaEnabled = Boolean(v);
        historyValid = false;
      },
      setTonemap(m) {
        tonemapMode = m ? 1 : 0;
      },
      setGodRays(v) {
        godRaysEnabled = Boolean(v);
      },
      stepAndRender,
      dispose() {
        if (backend) {
          backend.dispose();
          backend = null;
        }
        canvas.remove();
      },
    };
  }

  window.AetherAaa = {
    SCENES: AETHER_SCENES,
    createController,
  };
})();
