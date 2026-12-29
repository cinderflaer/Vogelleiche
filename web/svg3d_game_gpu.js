(() => {
  "use strict";

  // Ultra-thin WebGL2 GPU Bridge for SOLARIS: NANO-DOT 3D.
  // ZERO game logic, ZERO physics, ZERO AI, ZERO meshes, ZERO culling in JS!
  // 100% of meshes, simulation, physics, AI, waves, camera, frustum culling,
  // and adaptive subdivision tier bucketing execute in Pure Blood WASM32.

  const TIER_S = [1, 2, 4, 8, 16, 24, 32, 48];
  const TIER_K = [3, 6, 15, 45, 153, 325, 561, 1225];
  const SHADOW_RES = 2048;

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

  outDpDu = 3.0 * (
    (b210 - p0) * w2 + (p1 - b120) * u2 + (b012 - b102) * v2
    + 2.0 * ((b120 - b210) * w * u + (b111 - b201) * w * v + (b021 - b111) * u * v)
  );
  outDpDv = 3.0 * (
    (b201 - p0) * w2 + (b021 - b120) * u2 + (p2 - b102) * v2
    + 2.0 * ((b111 - b210) * w * u + (b102 - b201) * w * v + (b012 - b111) * u * v)
  );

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
  return vec3(hi.x / 255.0, hi.y / 255.0, (lo.x * 16.0 + lo.y) / 255.0);
}
vec3 octUnpack12(vec3 rgb) {
  vec2 hi = floor(rgb.rg * 255.0 + 0.5);
  float b = floor(rgb.b * 255.0 + 0.5);
  float lx = floor(b / 16.0);
  float ly = b - lx * 16.0;
  return octDecode((hi * 16.0 + vec2(lx, ly)) / 4095.0);
}
`;

  const DOT_EXACT_HIT_GLSL = `
bool evalExactDotHit(
  vec3 camPos, mat4 viewProj, mat4 invViewProj, vec2 viewport,
  vec3 center, vec3 stepU, vec3 stepV, vec3 nrm0, vec3 dnDu, vec3 dnDv,
  vec3 patchUvInv, bool mirrored,
  out vec3 outPos, out vec3 outNrm, out float outDepth, out bool outFrontFacing
) {
  vec3 geoN = cross(stepU, stepV);
  float g2 = dot(geoN, geoN);
  if (g2 < 1e-16) return false;
  geoN *= inversesqrt(g2);

  vec2 fragUv = gl_FragCoord.xy / max(viewport, vec2(1.0));
  vec4 farH = invViewProj * vec4(fragUv * 2.0 - 1.0, 1.0, 1.0);
  vec3 farP = farH.xyz / max(farH.w, 1e-6);
  vec3 rayDir = normalize(farP - camPos);

  float denom = dot(geoN, rayDir);
  if (abs(denom) < 0.0008) return false;

  float tHit = dot(geoN, center - camPos) / denom;
  if (tHit <= 0.01) return false;

  vec3 pExact = camPos + rayDir * tHit;
  vec3 d = pExact - center;

  float g00 = dot(stepU, stepU);
  float g01 = dot(stepU, stepV);
  float g11 = dot(stepV, stepV);
  float det = g00 * g11 - g01 * g01;
  if (abs(det) < 1e-16) return false;

  float r0 = dot(d, stepU);
  float r1 = dot(d, stepV);
  float invDet = 1.0 / det;
  float du = ( g11 * r0 - g01 * r1) * invDet;
  float dv = (-g01 * r0 + g00 * r1) * invDet;

  // Tight Voronoi hexagon tiling + exact barycentric patch boundary clip
  if (abs(du) > 0.72 || abs(dv) > 0.72 || abs(du + dv) > 0.72) return false;

  float invS = patchUvInv.z;
  float uPix = patchUvInv.x + du * invS;
  float vPix = patchUvInv.y + dv * invS;
  float wPix = 1.0 - uPix - vPix;
  if (uPix < -0.0005 || vPix < -0.0005 || wPix < -0.0005) return false;

  vec4 clipExact = viewProj * vec4(pExact, 1.0);
  if (clipExact.w <= 0.01) return false;
  float zNdc = clipExact.z / clipExact.w;
  if (zNdc < -1.0 || zNdc > 1.0) return false;

  vec3 nPix = nrm0 + du * dnDu + dv * dnDv;
  float nl2 = dot(nPix, nPix);
  nPix = nl2 > 1e-10 ? nPix * inversesqrt(nl2) : nrm0;

  bool ff = (dot(geoN, camPos - pExact) >= 0.0);
  if (mirrored) ff = !ff;

  float centerBias = (du * du + dv * dv) * 1.5e-6;
  outPos = pExact;
  outNrm = nPix;
  outDepth = clamp(zNdc * 0.5 + 0.5 + centerBias, 0.0, 1.0);
  outFrontFacing = ff;
  return true;
}
`;

  // 1. Instanced Pure-Blood Nano-Dot Vertex Shader (reads uPatchTex + uInstTex)
  const DOT_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in uint aEntry;

uniform sampler2D uPatchTex;
uniform sampler2D uInstTex;
uniform mat4 uViewProj;
uniform vec2 uViewport;
uniform int uSubdiv;
uniform int uMirrorMode;
uniform float uMaxPointSize;

flat out vec3 vCenter;
flat out vec3 vNrm;
flat out vec3 vStepU;
flat out vec3 vStepV;
flat out vec3 vDnDu;
flat out vec3 vDnDv;
flat out vec3 vPatchUvInv;
flat out vec4 vMatMeta; // (matId, partHint, emissive, hitFlash)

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
  vPatchUvInv = vec3(0.0);
  vMatMeta = vec4(0.0);
}

void main() {
  int instId = int(aEntry >> 16u);
  int patchId = int(aEntry & 65535u);

  vec4 c0 = texelFetch(uInstTex, ivec2(0, instId), 0);
  vec4 c1 = texelFetch(uInstTex, ivec2(1, instId), 0);
  vec4 c2 = texelFetch(uInstTex, ivec2(2, instId), 0);
  vec4 c3 = texelFetch(uInstTex, ivec2(3, instId), 0);
  vec4 im = texelFetch(uInstTex, ivec2(4, instId), 0);
  mat4 model = mat4(c0, c1, c2, c3);
  mat3 nrmMat = mat3(c0.xyz, c1.xyz, c2.xyz) * im.w;

  int row = patchId >> 7;
  int col = (patchId & 127) * 9;
  vec4 t0 = texelFetch(uPatchTex, ivec2(col + 0, row), 0);
  vec3 p0 = t0.xyz;
  float partHint = t0.w;
  vec3 p1 = texelFetch(uPatchTex, ivec2(col + 1, row), 0).xyz;
  vec3 p2 = texelFetch(uPatchTex, ivec2(col + 2, row), 0).xyz;
  vec3 n0 = texelFetch(uPatchTex, ivec2(col + 3, row), 0).xyz;
  vec3 n1 = texelFetch(uPatchTex, ivec2(col + 4, row), 0).xyz;
  vec3 n2 = texelFetch(uPatchTex, ivec2(col + 5, row), 0).xyz;
  vec3 sn0 = texelFetch(uPatchTex, ivec2(col + 6, row), 0).xyz;
  vec3 sn1 = texelFetch(uPatchTex, ivec2(col + 7, row), 0).xyz;
  vec3 sn2 = texelFetch(uPatchTex, ivec2(col + 8, row), 0).xyz;

  int idx = gl_VertexID;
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

  vec3 lPos, lDpDu, lDpDv, lNrm, lDnDu, lDnDv;
  evalVlachosPN(p0, p1, p2, n0, n1, n2, sn0, sn1, sn2, u, v, w, lPos, lDpDu, lDpDv, lNrm, lDnDu, lDnDv);

  vec3 pos = (model * vec4(lPos, 1.0)).xyz;
  vec3 stepU = (model * vec4(lDpDu * invS, 0.0)).xyz;
  vec3 stepV = (model * vec4(lDpDv * invS, 0.0)).xyz;
  vec3 nrm = safeNorm(nrmMat * lNrm, vec3(0.0, 1.0, 0.0));
  vec3 dnDu = nrmMat * (lDnDu * invS);
  vec3 dnDv = nrmMat * (lDnDv * invS);

  if (uMirrorMode != 0) {
    pos.y = -pos.y;
    nrm.y = -nrm.y;
    stepU.y = -stepU.y;
    stepV.y = -stepV.y;
    dnDu.y = -dnDu.y;
    dnDv.y = -dnDv.y;
  }

  vec4 clipPos = uViewProj * vec4(pos, 1.0);
  if (clipPos.w <= 0.05) {
    emitCulled();
    return;
  }

  vec4 dcU = uViewProj * vec4(stepU, 0.0);
  vec4 dcV = uViewProj * vec4(stepV, 0.0);
  float invW2 = 1.0 / (clipPos.w * clipPos.w);
  vec2 halfVp = 0.5 * uViewport;
  vec2 dsu = (dcU.xy * clipPos.w - clipPos.xy * dcU.w) * invW2 * halfVp;
  vec2 dsv = (dcV.xy * clipPos.w - clipPos.xy * dcV.w) * invW2 * halfVp;
  vec2 dsw = dsu - dsv;
  float maxR = 0.78 * max(
    max(max(abs(dsu.x), abs(dsu.y)), max(abs(dsv.x), abs(dsv.y))),
    max(abs(dsw.x), abs(dsw.y))
  );

  gl_Position = clipPos;
  gl_PointSize = clamp(2.0 * maxR + 1.75, 1.5, uMaxPointSize);
  vCenter = pos;
  vNrm = nrm;
  vStepU = stepU;
  vStepV = stepV;
  vDnDu = dnDu;
  vDnDv = dnDv;
  vPatchUvInv = vec3(u, v, invS);
  vMatMeta = vec4(im.x, partHint, im.y, im.z);
}
`;

  // 2. Exact Clipped Nano-Dot G-Buffer Fragment Shader (MRT: normal+hitFlag, matMeta)
  const DOT_GBUF_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform vec3 uCamPos;
uniform mat4 uViewProj;
uniform mat4 uInvViewProj;
uniform vec2 uViewport;
uniform int uOctNormal;

flat in vec3 vCenter;
flat in vec3 vNrm;
flat in vec3 vStepU;
flat in vec3 vStepV;
flat in vec3 vDnDu;
flat in vec3 vDnDv;
flat in vec3 vPatchUvInv;
flat in vec4 vMatMeta;

layout(location = 0) out vec4 outGbuf0;
layout(location = 1) out vec4 outGbuf1;

${OCT_PACK_GLSL}
${DOT_EXACT_HIT_GLSL}

void main() {
  vec3 pExact, n;
  float depthOut;
  bool frontFacing;
  if (!evalExactDotHit(
    uCamPos, uViewProj, uInvViewProj, uViewport,
    vCenter, vStepU, vStepV, vNrm, vDnDu, vDnDv,
    vPatchUvInv, false,
    pExact, n, depthOut, frontFacing
  )) {
    discard;
  }

  if (!frontFacing) n = -n;
  gl_FragDepth = depthOut;

  float hitFlag = (vMatMeta.x < 0.5 && vMatMeta.y < 0.5 && n.y > 0.92) ? 0.75 : 1.0;
  if (uOctNormal != 0) {
    outGbuf0 = vec4(octPack12(n), hitFlag);
  } else {
    outGbuf0 = vec4(n, hitFlag);
  }
  outGbuf1 = vec4(
    clamp(vMatMeta.x / 15.0, 0.0, 1.0),
    clamp(vMatMeta.y / 3.0, 0.0, 1.0),
    clamp(vMatMeta.z / 3.0, 0.0, 1.0),
    clamp(vMatMeta.w, 0.0, 1.0)
  );
}
`;

  // 3. Exact Clipped Nano-Dot Planar Mirror Reflection Fragment Shader
  const DOT_MIRROR_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform vec3 uCamPos;
uniform mat4 uViewProj;
uniform mat4 uInvViewProj;
uniform vec2 uViewport;

flat in vec3 vCenter;
flat in vec3 vNrm;
flat in vec3 vStepU;
flat in vec3 vStepV;
flat in vec3 vDnDu;
flat in vec3 vDnDv;
flat in vec3 vPatchUvInv;
flat in vec4 vMatMeta;

out vec4 outColor;

${DOT_EXACT_HIT_GLSL}

vec3 quickMatColor(float matId, float partHint, float emissive, float flash) {
  int m = int(matId + 0.5);
  int p = int(partHint + 0.5);
  vec3 c = vec3(0.92, 0.76, 0.36);
  if (m == 1) c = (p == 2) ? vec3(0.95, 0.74, 0.34) : (p == 3 ? vec3(0.25, 0.88, 1.0) * 1.4 : vec3(0.10, 0.12, 0.16));
  else if (m == 2) c = (p == 1) ? vec3(0.06, 0.08, 0.12) : (p == 3 ? vec3(0.20, 0.92, 1.0) * 2.2 : (p == 2 ? vec3(0.98, 0.76, 0.32) : vec3(0.88, 0.90, 0.95)));
  else if (m == 3) c = (p == 3) ? vec3(1.0, 0.22, 0.30) * 2.0 : (p == 2 ? vec3(0.96, 0.72, 0.32) : vec3(0.42, 0.46, 0.54));
  else if (m == 4) c = (p == 3) ? vec3(1.0, 0.62, 0.14) * 2.1 : vec3(0.14, 0.15, 0.20);
  else if (m == 5) c = (p == 3) ? vec3(1.0, 0.32, 0.16) * 2.2 : vec3(0.96, 0.72, 0.28);
  else if (m == 6) c = vec3(0.24, 0.95, 1.0) * 2.5;
  else if (m == 7) c = vec3(1.0, 0.86, 0.32) * 2.6;
  else if (m == 8) c = vec3(1.0, 0.18, 0.32) * 2.5;
  else if (m == 9) c = vec3(1.0, 0.82, 0.26) * 2.2;
  return mix(c * (0.65 + 0.35 * emissive), vec3(2.2), flash);
}

void main() {
  vec3 pExact, n;
  float depthOut;
  bool frontFacing;
  if (!evalExactDotHit(
    uCamPos, uViewProj, uInvViewProj, uViewport,
    vCenter, vStepU, vStepV, vNrm, vDnDu, vDnDv,
    vPatchUvInv, true,
    pExact, n, depthOut, frontFacing
  )) {
    discard;
  }
  if (pExact.y > 0.02) discard;
  gl_FragDepth = depthOut;

  vec3 col = quickMatColor(vMatMeta.x, vMatMeta.y, vMatMeta.z, vMatMeta.w);
  float lit = 0.42 + 0.58 * max(dot(normalize(n), normalize(vec3(0.5, -0.75, 0.4))), 0.0);
  float fade = exp(-max(0.0, -pExact.y) * 0.28);
  outColor = vec4(col * lit * fade, fade);
}
`;

  // 4. Raw Triangles Comparison Vertex/Frag (V-key Split Dot | Tri proof!)
  const TRI_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in uint aEntry;

uniform sampler2D uPatchTex;
uniform sampler2D uInstTex;
uniform mat4 uViewProj;
uniform int uMirrorMode;

out vec3 vNormal;
flat out vec4 vMatMeta;

void main() {
  int instId = int(aEntry >> 16u);
  int patchId = int(aEntry & 65535u);
  int vi = gl_VertexID;

  vec4 c0 = texelFetch(uInstTex, ivec2(0, instId), 0);
  vec4 c1 = texelFetch(uInstTex, ivec2(1, instId), 0);
  vec4 c2 = texelFetch(uInstTex, ivec2(2, instId), 0);
  vec4 c3 = texelFetch(uInstTex, ivec2(3, instId), 0);
  vec4 im = texelFetch(uInstTex, ivec2(4, instId), 0);
  mat4 model = mat4(c0, c1, c2, c3);
  mat3 nrmMat = mat3(c0.xyz, c1.xyz, c2.xyz) * im.w;

  int row = patchId >> 7;
  int col = (patchId & 127) * 9;
  vec4 t0 = texelFetch(uPatchTex, ivec2(col + 0, row), 0);
  vec3 lp = texelFetch(uPatchTex, ivec2(col + vi, row), 0).xyz;
  vec3 ln = texelFetch(uPatchTex, ivec2(col + 3 + vi, row), 0).xyz;

  vec3 pos = (model * vec4(lp, 1.0)).xyz;
  vec3 nrm = normalize(nrmMat * ln);
  if (uMirrorMode != 0) {
    pos.y = -pos.y;
    nrm.y = -nrm.y;
  }
  gl_Position = uViewProj * vec4(pos, 1.0);
  vNormal = nrm;
  vMatMeta = vec4(im.x, t0.w, im.y, im.z);
}
`;

  const TRI_GBUF_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

uniform int uOctNormal;

in vec3 vNormal;
flat in vec4 vMatMeta;

layout(location = 0) out vec4 outGbuf0;
layout(location = 1) out vec4 outGbuf1;

${OCT_PACK_GLSL}

void main() {
  vec3 n = normalize(vNormal);
  if (!gl_FrontFacing) n = -n;
  float hitFlag = (vMatMeta.x < 0.5 && vMatMeta.y < 0.5 && n.y > 0.92) ? 0.75 : 1.0;
  if (uOctNormal != 0) {
    outGbuf0 = vec4(octPack12(n), hitFlag);
  } else {
    outGbuf0 = vec4(n, hitFlag);
  }
  outGbuf1 = vec4(
    clamp(vMatMeta.x / 15.0, 0.0, 1.0),
    clamp(vMatMeta.y / 3.0, 0.0, 1.0),
    clamp(vMatMeta.z / 3.0, 0.0, 1.0),
    clamp(vMatMeta.w, 0.0, 1.0)
  );
}
`;

  // 5. Key-Light 2048px Shadow Map Pass (instanced from Blood draw_entries)
  const SHADOW_VERT_SRC = `#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in uint aEntry;

uniform sampler2D uPatchTex;
uniform sampler2D uInstTex;
uniform mat4 uLightVP;

void main() {
  int instId = int(aEntry >> 16u);
  int patchId = int(aEntry & 65535u);
  vec4 im = texelFetch(uInstTex, ivec2(4, instId), 0);
  // Skip flat arena floor from shadow casters to avoid self-shadowing
  if (im.x < 0.5) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    return;
  }
  vec4 c0 = texelFetch(uInstTex, ivec2(0, instId), 0);
  vec4 c1 = texelFetch(uInstTex, ivec2(1, instId), 0);
  vec4 c2 = texelFetch(uInstTex, ivec2(2, instId), 0);
  vec4 c3 = texelFetch(uInstTex, ivec2(3, instId), 0);
  mat4 model = mat4(c0, c1, c2, c3);

  int row = patchId >> 7;
  int col = (patchId & 127) * 9;
  vec3 lp = texelFetch(uPatchTex, ivec2(col + gl_VertexID, row), 0).xyz;
  gl_Position = uLightVP * (model * vec4(lp, 1.0));
}
`;

  const SHADOW_FRAG_SRC = `#version 300 es
precision highp float;
void main() {}
`;

  // 6. Full-Screen Resolve Pass (Studio PBR + Emissive + 16-Tap Soft PCF + Reflective Obsidian Floor + Aim Reticle + AgX)
  const FS_VERT_SRC = `#version 300 es
precision highp float;
out vec2 vUv;
void main() {
  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
  vUv = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}
`;

  const RESOLVE_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

in vec2 vUv;

uniform sampler2D uGbuf0;
uniform sampler2D uGbuf1;
uniform sampler2D uDepthTex;
uniform sampler2D uShadowTex;
uniform sampler2D uReflTex;

uniform mat4 uInvViewProj;
uniform mat4 uLightVP;
uniform vec2 uViewport;
uniform vec4 uCamPos;
uniform vec4 uPlayerPos;
uniform vec4 uAimWorld;
uniform int uOctNormal;
uniform float uHurtFlash;

out vec4 fragColor;

const float PI = 3.14159265359;

${OCT_PACK_GLSL}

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

float sampleShadowPCF(vec3 wp, vec3 n, vec3 L) {
  float ndl = max(dot(n, L), 0.0);
  vec4 lp = uLightVP * vec4(wp + n * mix(0.16, 0.04, ndl), 1.0);
  vec3 proj = lp.xyz / max(lp.w, 1e-6) * 0.5 + 0.5;
  if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) return 1.0;

  float bias = max(0.0028 * (1.0 - ndl), 0.0009);
  float rot = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853;
  float radius = 2.8 / 2048.0;
  float sum = 0.0;
  for (int i = 0; i < 16; i++) {
    float r = sqrt((float(i) + 0.5) / 16.0) * radius;
    float a = float(i) * 2.3999632 + rot;
    float sd = texture(uShadowTex, proj.xy + vec2(cos(a), sin(a)) * r).r;
    sum += (proj.z - bias <= sd) ? 1.0 : 0.0;
  }
  return sum / 16.0;
}

vec3 sampleEnv(vec3 r, float rough) {
  vec3 d = normalize(r);
  float y = d.y;
  vec3 base = mix(vec3(0.018, 0.020, 0.030), vec3(0.075, 0.095, 0.145), smoothstep(-0.2, 0.85, y));
  vec3 keyDir = normalize(vec3(0.50, 0.78, 0.38));
  vec3 rimDir = normalize(vec3(-0.75, 0.38, -0.52));
  float keyBox = smoothstep(0.32 - rough * 0.25, 0.88, dot(d, keyDir));
  float rimBox = smoothstep(0.45 - rough * 0.25, 0.92, dot(d, rimDir));
  float band = exp(-abs(y - 0.10) * mix(16.0, 3.0, rough));
  return base + vec3(1.65, 1.45, 1.18) * keyBox * 1.25 + vec3(0.45, 0.85, 1.55) * rimBox * 1.2 + vec3(0.30, 0.38, 0.52) * band * 0.75;
}

vec3 sampleBackdrop(vec3 rd) {
  float h = clamp(rd.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 col = mix(vec3(0.012, 0.014, 0.022), vec3(0.038, 0.048, 0.078), smoothstep(0.28, 0.92, h));
  float hor = exp(-abs(rd.y + 0.02) * 14.0);
  col += vec3(0.14, 0.08, 0.05) * hor * 0.45;
  // Subtle distant starfield
  vec3 cell = floor(rd * 160.0);
  float star = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
  if (star > 0.9965 && rd.y > 0.02) {
    col += vec3(0.75, 0.85, 1.0) * (star - 0.9965) * 260.0;
  }
  return col;
}

vec3 fresnelSchlick(float cosT, vec3 F0, float rough) {
  return F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(clamp(1.0 - cosT, 0.0, 1.0), 5.0);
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
  return (ndv / max(ndv * (1.0 - k) + k, 1e-5)) * (ndl / max(ndl * (1.0 - k) + k, 1e-5));
}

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
  color = pow(clamp(color, 0.0, 1.0), vec3(1.16));
  float lum = dot(color, vec3(0.2126, 0.7152, 0.0722));
  color = mix(vec3(lum), color, 1.12);
  return clamp(color, 0.0, 1.0);
}

vec3 shadeArenaFloor(vec3 p, vec3 n, vec3 rd) {
  // Exact analytical y = 0 intersection for razor-sharp gold trim & reticle at any zoom!
  if (abs(rd.y) > 0.005) {
    float tPlane = (0.0 - uCamPos.y) / rd.y;
    if (tPlane > 0.0) p = uCamPos.xyz + rd * tPlane;
  }
  float rad = length(p.xz);
  vec3 Lkey = normalize(vec3(0.50, 0.78, 0.38));
  vec3 v = -rd;

  // Polished obsidian citadel deck with CNC concentric rings & subtle hex/polar etchings
  float ringOuter = smoothstep(0.22, 0.05, abs(rad - 20.6));
  float ringMid   = smoothstep(0.14, 0.03, abs(rad - 10.6));
  float ringInner = smoothstep(0.12, 0.03, abs(rad - 4.2));
  float angle = atan(p.z, p.x);
  float spokes = smoothstep(0.996, 0.9995, abs(cos(angle * 6.0))) * smoothstep(4.2, 4.6, rad) * smoothstep(20.7, 20.2, rad);
  float trim = clamp(ringOuter + ringMid * 0.75 + ringInner * 0.65 + spokes * 0.45, 0.0, 1.0);

  vec3 floorCol = vec3(0.022, 0.025, 0.035) * (0.92 + 0.08 * sin(rad * 6.5));
  vec3 goldCol = vec3(0.98, 0.76, 0.32);
  floorCol = mix(floorCol, goldCol * 0.75, trim);

  float sh = sampleShadowPCF(p, n, Lkey);
  float ndl = max(dot(n, Lkey), 0.0);
  float ndv = max(dot(n, v), 0.001);

  // Planar Nano-Dot mirror reflection from uReflTex
  vec2 blur = vec2(1.5) / max(uViewport, vec2(1.0));
  vec4 rSum = (
    texture(uReflTex, vUv) * 2.0
    + texture(uReflTex, vUv + vec2( blur.x, 0.0))
    + texture(uReflTex, vUv + vec2(-blur.x, 0.0))
    + texture(uReflTex, vUv + vec2(0.0,  blur.y))
    + texture(uReflTex, vUv + vec2(0.0, -blur.y))
  ) / 6.0;
  vec3 env = sampleEnv(reflect(rd, n), 0.16) * 0.36;
  vec3 refl = mix(env, rSum.rgb, clamp(rSum.a * 1.15, 0.0, 1.0));
  float fres = 0.08 + 0.85 * pow(1.0 - ndv, 3.4);

  vec3 col = floorCol * (0.34 + 0.66 * ndl * sh) + refl * fres * 0.68;

  // Cyan hover engine under-glow beneath player ship
  float pd = length(p.xz - uPlayerPos.xz);
  col += vec3(0.16, 0.72, 1.0) * exp(-pd * pd * 0.28) * 0.35;

  // Diegetic glowing holographic aim reticle + targeting sightline on the combat floor
  if (uAimWorld.w > 0.5) {
    float ad = length(p.xz - uAimWorld.xz);
    float retRing = smoothstep(0.14, 0.03, abs(ad - 0.72));
    float retDot = smoothstep(0.18, 0.05, ad);
    vec2 seg = uAimWorld.xz - uPlayerPos.xz;
    float segLen = length(seg);
    float lineGlow = 0.0;
    if (segLen > 1.2) {
      float tProj = clamp(dot(p.xz - uPlayerPos.xz, seg) / (segLen * segLen), 0.12, 0.96);
      float distLine = length((p.xz - uPlayerPos.xz) - seg * tProj);
      lineGlow = smoothstep(0.085, 0.015, distLine) * 0.35;
    }
    col += vec3(0.22, 0.96, 1.0) * (retRing * 0.85 + retDot * 1.1 + lineGlow);
  }
  return col;
}

vec3 shadeEntity(vec3 p, vec3 n, vec3 v, vec4 meta) {
  int matId = int(meta.x * 15.0 + 0.5);
  int partHint = int(meta.y * 3.0 + 0.5);
  float emissive = meta.z * 3.0;
  float flash = meta.w;

  vec3 Lkey = normalize(vec3(0.50, 0.78, 0.38));
  vec3 Lrim = normalize(vec3(-0.75, 0.38, -0.52));

  vec3 albedo = vec3(0.85, 0.87, 0.92);
  vec3 F0 = vec3(0.06);
  float metal = 0.88;
  float rough = 0.20;
  vec3 glow = vec3(0.0);

  if (matId == 0) {
    // Arena outer stepped rim & floating celestial halo
    albedo = (partHint == 2) ? vec3(0.98, 0.76, 0.34) : vec3(0.07, 0.08, 0.11);
    F0 = (partHint == 2) ? vec3(0.98, 0.76, 0.34) : vec3(0.08);
    metal = (partHint == 2) ? 0.96 : 0.35;
    rough = 0.22;
    if (partHint == 3) glow = vec3(1.0, 0.74, 0.25) * 1.5;
  } else if (matId == 1) {
    // Sculpted cover obelisk pillars
    albedo = (partHint == 2) ? vec3(0.96, 0.74, 0.32) : vec3(0.06, 0.07, 0.10);
    F0 = (partHint == 2) ? vec3(0.96, 0.74, 0.32) : vec3(0.10);
    metal = (partHint == 2) ? 0.95 : 0.40;
    rough = 0.20;
    if (partHint == 3) glow = vec3(0.18, 0.86, 1.0) * (1.2 * emissive);
  } else if (matId == 2) {
    // Player Valkyrie Hover-Craft (Pearl Titanium + Forged Gold + Obsidian Canopy + Cyan Thrusters)
    if (partHint == 1) { albedo = vec3(0.04, 0.06, 0.10); F0 = vec3(0.18); metal = 0.2; rough = 0.08; }
    else if (partHint == 2) { albedo = vec3(1.0, 0.78, 0.34); F0 = vec3(1.0, 0.78, 0.34); metal = 0.98; rough = 0.15; }
    else if (partHint == 3) { albedo = vec3(0.25, 0.95, 1.0); glow = vec3(0.22, 0.95, 1.0) * (1.6 * emissive); metal = 0.1; rough = 0.1; }
    else { albedo = vec3(0.86, 0.90, 0.96); F0 = vec3(0.86, 0.90, 0.96); metal = 0.92; rough = 0.16; }
  } else if (matId == 3) {
    // Stalker Gyro-Drone (Dark Aerospace Titanium + Gold Trim + Crimson Core)
    if (partHint == 3) { albedo = vec3(1.0, 0.18, 0.28); glow = vec3(1.0, 0.18, 0.28) * (1.7 * emissive); metal = 0.1; }
    else if (partHint == 2) { albedo = vec3(0.98, 0.72, 0.30); F0 = albedo; metal = 0.96; rough = 0.18; }
    else if (partHint == 1) { albedo = vec3(0.08, 0.09, 0.12); F0 = vec3(0.18); metal = 0.65; rough = 0.24; }
    else { albedo = vec3(0.48, 0.52, 0.60); F0 = albedo; metal = 0.94; rough = 0.20; }
  } else if (matId == 4) {
    // Interceptor Striker (Obsidian Stealth + Molten Amber Core)
    if (partHint == 3) { albedo = vec3(1.0, 0.58, 0.12); glow = vec3(1.0, 0.58, 0.12) * (1.8 * emissive); metal = 0.1; }
    else { albedo = vec3(0.14, 0.15, 0.20); F0 = vec3(0.32, 0.26, 0.18); metal = 0.85; rough = 0.18; }
  } else if (matId == 5) {
    // Celestial Sovereign Boss (22k Forged Gold + Obsidian Armor + Molten Crimson Core)
    if (partHint == 3) { albedo = vec3(1.0, 0.28, 0.14); glow = vec3(1.0, 0.28, 0.14) * (1.9 * emissive); metal = 0.1; }
    else if (partHint == 1) { albedo = vec3(0.06, 0.07, 0.10); F0 = vec3(0.22); metal = 0.75; rough = 0.18; }
    else { albedo = vec3(1.0, 0.78, 0.32); F0 = albedo; metal = 0.98; rough = 0.14; }
  } else if (matId == 6) {
    glow = vec3(0.24, 0.96, 1.0) * 3.0; albedo = vec3(0.5, 1.0, 1.0); metal = 0.0;
  } else if (matId == 7) {
    glow = vec3(1.0, 0.88, 0.34) * 3.2; albedo = vec3(1.0, 0.95, 0.65); metal = 0.0;
  } else if (matId == 8) {
    glow = vec3(1.0, 0.16, 0.30) * 2.9; albedo = vec3(1.0, 0.45, 0.55); metal = 0.0;
  } else {
    // Solaris Energy Core Pickup (Radiant Gold Crystal)
    albedo = vec3(1.0, 0.82, 0.28); F0 = albedo; metal = 0.95; rough = 0.12;
    glow = vec3(1.0, 0.78, 0.24) * (1.35 * emissive);
  }

  float sh = sampleShadowPCF(p, n, Lkey);
  float ndv = max(dot(n, v), 0.001);
  vec3 r = reflect(-v, n);
  vec3 Fenv = fresnelSchlick(ndv, F0, rough);
  vec3 kD = (1.0 - Fenv) * (1.0 - metal);

  vec3 Hk = normalize(Lkey + v);
  float ndlK = max(dot(n, Lkey), 0.0);
  vec3 specK = (D_GGX(max(dot(n, Hk), 0.0), rough) * G_Smith(ndv, max(ndlK, 0.001), rough) * fresnelSchlick(max(dot(v, Hk), 0.0), F0, rough)) / max(4.0 * ndv * max(ndlK, 0.001), 0.001);

  vec3 Hr = normalize(Lrim + v);
  float ndlR = max(dot(n, Lrim), 0.0);
  vec3 specR = (D_GGX(max(dot(n, Hr), 0.0), rough) * G_Smith(ndv, max(ndlR, 0.001), rough) * fresnelSchlick(max(dot(v, Hr), 0.0), F0, rough)) / max(4.0 * ndv * max(ndlR, 0.001), 0.001);

  vec3 direct = (kD * albedo / PI + specK) * vec3(2.45, 2.22, 1.92) * ndlK * sh
              + (kD * albedo / PI * 0.35 + specR) * vec3(0.75, 1.15, 1.85) * ndlR;
  vec3 ibl = kD * albedo * sampleEnv(n, 0.85) * 0.55 + sampleEnv(r, rough) * Fenv * 0.88;
  vec3 col = direct + ibl + glow;
  return mix(col, vec3(3.2, 3.0, 2.8), flash * 0.85);
}

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  vec3 nearP = unproject(vUv, 0.0);
  vec3 farP = unproject(vUv, 1.0);
  vec3 rd = normalize(farP - nearP);

  vec4 g0 = texelFetch(uGbuf0, px, 0);
  float depth = texelFetch(uDepthTex, px, 0).r;
  vec3 col;
  if (g0.a > 0.25 && depth < 0.99999) {
    vec3 wp = unproject(vUv, depth);
    vec3 n = decodeNormal(g0);
    if (g0.a < 0.88) {
      col = shadeArenaFloor(wp, n, rd);
    } else {
      vec4 g1 = texelFetch(uGbuf1, px, 0);
      col = shadeEntity(wp, n, -rd, g1);
    }
  } else {
    col = sampleBackdrop(rd);
  }

  // Subtle damage vignette pulse
  vec2 q = vUv * 2.0 - 1.0;
  float vig = dot(q, q);
  if (uHurtFlash > 0.01) {
    col += vec3(0.95, 0.12, 0.18) * uHurtFlash * smoothstep(0.25, 1.35, vig) * 0.85;
  }

  vec3 finalRgb = agxTonemap(col);
  float luma = dot(finalRgb, vec3(0.299, 0.587, 0.114));
  fragColor = vec4(finalRgb, luma);
}
`;

  // 7. FXAA 3.11 Post-Pass + Crisp Split Divider Line
  const FXAA_FRAG_SRC = `#version 300 es
precision highp float;
precision highp int;

in vec2 vUv;
uniform sampler2D uColorTex;
uniform vec2 uViewport;
uniform int uCompareMode;
uniform float uSplitX;
out vec4 fragColor;

void main() {
  vec2 invRes = 1.0 / max(uViewport, vec2(1.0));
  vec4 cM = texture(uColorTex, vUv);
  float lM = cM.a;
  float lN = texture(uColorTex, vUv + vec2(0.0, invRes.y)).a;
  float lS = texture(uColorTex, vUv + vec2(0.0, -invRes.y)).a;
  float lE = texture(uColorTex, vUv + vec2(invRes.x, 0.0)).a;
  float lW = texture(uColorTex, vUv + vec2(-invRes.x, 0.0)).a;

  float rMin = min(lM, min(min(lN, lS), min(lE, lW)));
  float rMax = max(lM, max(max(lN, lS), max(lE, lW)));
  float range = rMax - rMin;

  vec3 outRgb = cM.rgb;
  if (range >= max(0.0312, rMax * 0.10)) {
    float lNW = texture(uColorTex, vUv + vec2(-invRes.x, invRes.y)).a;
    float lNE = texture(uColorTex, vUv + vec2(invRes.x, invRes.y)).a;
    float lSW = texture(uColorTex, vUv + vec2(-invRes.x, -invRes.y)).a;
    float lSE = texture(uColorTex, vUv + vec2(invRes.x, -invRes.y)).a;

    float lNS = lN + lS;
    float lEW = lE + lW;
    float edgeH = abs(-2.0 * lW + lNW + lSW) + abs(-2.0 * lM + lNS) * 2.0 + abs(-2.0 * lE + lNE + lSE);
    float edgeV = abs(-2.0 * lN + lNW + lNE) + abs(-2.0 * lM + lEW) * 2.0 + abs(-2.0 * lS + lSW + lSE);
    bool isHorz = (edgeH >= edgeV);

    float l1 = isHorz ? lS : lW;
    float l2 = isHorz ? lN : lE;
    float g1 = abs(l1 - lM);
    float g2 = abs(l2 - lM);
    bool is1Steep = (g1 >= g2);
    float gScaled = 0.25 * max(g1, g2);
    float stepLen = isHorz ? invRes.y : invRes.x;
    float lAvg = 0.5 * ((is1Steep ? l1 : l2) + lM);
    if (is1Steep) stepLen = -stepLen;

    vec2 curUv = vUv;
    if (isHorz) curUv.y += stepLen * 0.5; else curUv.x += stepLen * 0.5;
    vec2 off = isHorz ? vec2(invRes.x, 0.0) : vec2(0.0, invRes.y);
    vec2 uv1 = curUv - off, uv2 = curUv + off;
    float e1 = texture(uColorTex, uv1).a - lAvg;
    float e2 = texture(uColorTex, uv2).a - lAvg;
    bool r1 = abs(e1) >= gScaled, r2 = abs(e2) >= gScaled;
    for (int i = 0; i < 6; i++) {
      if (r1 && r2) break;
      float s = (i < 2) ? 1.0 : ((i < 4) ? 1.5 : 2.0);
      if (!r1) { uv1 -= off * s; e1 = texture(uColorTex, uv1).a - lAvg; r1 = abs(e1) >= gScaled; }
      if (!r2) { uv2 += off * s; e2 = texture(uColorTex, uv2).a - lAvg; r2 = abs(e2) >= gScaled; }
    }
    float d1 = isHorz ? (vUv.x - uv1.x) : (vUv.y - uv1.y);
    float d2 = isHorz ? (uv2.x - vUv.x) : (uv2.y - vUv.y);
    float pxOff = -min(d1, d2) / max(d1 + d2, 1e-5) + 0.5;
    bool good = (((d1 < d2) ? e1 : e2) < 0.0) != (lM < lAvg);
    float subA = (lNS + lEW) * 2.0 + (lNW + lNE + lSW + lSE);
    float subB = clamp(abs(subA * (1.0 / 12.0) - lM) / range, 0.0, 1.0);
    float subC = (-2.0 * subB + 3.0) * subB * subB;
    float finalOff = max(good ? pxOff : 0.0, subC * subC * 0.65);

    vec2 finalUv = vUv;
    if (isHorz) finalUv.y += finalOff * stepLen; else finalUv.x += finalOff * stepLen;
    outRgb = texture(uColorTex, finalUv).rgb;
  }

  if (uCompareMode == 1) {
    float pxDist = abs(vUv.x - uSplitX) * uViewport.x;
    if (pxDist < 1.15) outRgb = mix(outRgb, vec3(0.95, 0.24, 0.34), 0.94);
    else if (pxDist < 2.6) outRgb *= 0.62;
  }
  fragColor = vec4(outRgb, 1.0);
}
`;

  function compileShader(gl, type, src) {
    const sh = gl.createShader(type);
    gl.shaderSource(sh, src);
    gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
      const log = gl.getShaderInfoLog(sh) || "GLSL compile error";
      gl.deleteShader(sh);
      throw new Error(log);
    }
    return sh;
  }

  function linkProgram(gl, vsSrc, fsSrc, uniforms) {
    const vs = compileShader(gl, gl.VERTEX_SHADER, vsSrc);
    const fs = compileShader(gl, gl.FRAGMENT_SHADER, fsSrc);
    const prog = gl.createProgram();
    gl.attachShader(prog, vs);
    gl.attachShader(prog, fs);
    gl.linkProgram(prog);
    gl.deleteShader(vs);
    gl.deleteShader(fs);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
      const log = gl.getProgramInfoLog(prog) || "GLSL link error";
      gl.deleteProgram(prog);
      throw new Error(log);
    }
    const u = {};
    for (let i = 0; i < uniforms.length; i++) u[uniforms[i]] = gl.getUniformLocation(prog, uniforms[i]);
    return { prog, u };
  }

  function createController(containerEl) {
    const root = document.createElement("div");
    root.className = "svg3d-game-layer";
    root.style.cssText = "position:absolute;inset:0;width:100%;height:100%;display:none;";

    const canvas = document.createElement("canvas");
    canvas.tabIndex = 0;
    canvas.style.cssText = "width:100%;height:100%;display:block;cursor:crosshair;";
    canvas.setAttribute("aria-label", "SOLARIS Pure-Blood 3D Nano-Dot Game");

    const topHud = document.createElement("div");
    topHud.style.cssText =
      "position:absolute;top:10px;left:10px;right:10px;display:flex;justify-content:space-between;" +
      "align-items:flex-start;pointer-events:none;font-family:ui-monospace,SFMono-Regular,Menlo,monospace;";

    const statsBadge = document.createElement("div");
    statsBadge.style.cssText =
      "padding:5px 9px;background:rgba(10,10,12,0.88);border:1px solid rgba(255,255,255,0.12);" +
      "border-radius:3px;font-size:11px;color:#ecebf0;font-variant-numeric:tabular-nums;";

    const waveBadge = document.createElement("div");
    waveBadge.style.cssText =
      "padding:5px 10px;background:rgba(10,10,12,0.88);border:1px solid rgba(229,30,59,0.50);" +
      "border-radius:3px;font-size:11px;color:#ecebf0;display:flex;gap:14px;font-variant-numeric:tabular-nums;";
    const wbWave = document.createElement("span");
    const wbHost = document.createElement("span");
    const wbScore = document.createElement("span");
    const wbCombo = document.createElement("span");
    wbCombo.style.color = "#f6c85f";
    waveBadge.appendChild(wbWave);
    waveBadge.appendChild(wbHost);
    waveBadge.appendChild(wbScore);
    waveBadge.appendChild(wbCombo);

    topHud.appendChild(statsBadge);
    topHud.appendChild(waveBadge);

    const bossBarWrap = document.createElement("div");
    bossBarWrap.style.cssText =
      "position:absolute;top:44px;left:50%;transform:translateX(-50%);width:320px;display:none;" +
      "pointer-events:none;font-family:ui-monospace,monospace;";
    bossBarWrap.innerHTML =
      "<div style='font-size:10px;color:#f6c85f;letter-spacing:0.12em;text-align:center;margin-bottom:3px;font-weight:700;'>CELESTIAL SOVEREIGN BOSS</div>" +
      "<div style='height:7px;background:rgba(12,12,16,0.85);border:1px solid rgba(246,200,95,0.55);border-radius:3px;overflow:hidden;'>" +
      "<div class='boss-fill' style='height:100%;width:100%;background:linear-gradient(90deg,#e51e3b,#f6c85f);'></div></div>";
    const bossFill = bossBarWrap.querySelector(".boss-fill");

    const bottomHud = document.createElement("div");
    bottomHud.style.cssText =
      "position:absolute;bottom:10px;left:12px;right:12px;display:flex;justify-content:space-between;" +
      "align-items:flex-end;pointer-events:none;font-family:ui-monospace,monospace;font-size:11px;color:#e6e6ee;";
    bottomHud.innerHTML =
      "<div style='background:rgba(12,12,16,0.82);border:1px solid rgba(255,255,255,0.12);border-radius:4px;padding:6px 10px;min-width:190px;'>" +
        "<div style='display:flex;justify-content:space-between;margin-bottom:3px;'><span>HULL</span><span class='hp-val'>100</span></div>" +
        "<div style='height:5px;background:rgba(255,255,255,0.10);border-radius:2px;overflow:hidden;margin-bottom:5px;'><div class='hp-bar' style='height:100%;width:100%;background:#e51e3b;'></div></div>" +
        "<div style='display:flex;justify-content:space-between;margin-bottom:3px;'><span>SHIELD</span><span class='sh-val'>100</span></div>" +
        "<div style='height:5px;background:rgba(255,255,255,0.10);border-radius:2px;overflow:hidden;'><div class='sh-bar' style='height:100%;width:100%;background:#38d9ff;'></div></div>" +
      "</div>" +
      "<div style='background:rgba(12,12,16,0.82);border:1px solid rgba(255,255,255,0.12);border-radius:4px;padding:6px 10px;display:flex;gap:12px;'>" +
        "<div><span style='color:#9898a6;'>SHIFT DASH</span> <span class='dash-pip' style='color:#38d9ff;font-weight:700;'>READY</span></div>" +
        "<div><span style='color:#9898a6;'>RMB NOVA</span> <span class='nova-pip' style='color:#f6c85f;font-weight:700;'>READY</span></div>" +
      "</div>";
    const hpVal = bottomHud.querySelector(".hp-val");
    const hpBar = bottomHud.querySelector(".hp-bar");
    const shVal = bottomHud.querySelector(".sh-val");
    const shBar = bottomHud.querySelector(".sh-bar");
    const dashPip = bottomHud.querySelector(".dash-pip");
    const novaPip = bottomHud.querySelector(".nova-pip");

    const splitLeftTag = document.createElement("div");
    splitLeftTag.style.cssText =
      "position:absolute;top:40px;left:10px;padding:3px 7px;border-radius:3px;" +
      "background:rgba(229,30,59,0.86);color:#fff;font:600 10px ui-monospace,monospace;pointer-events:none;display:none;";
    splitLeftTag.textContent = "\u2190 Pure-Blood Nano-Dots (0 Tris)";

    const splitRightTag = document.createElement("div");
    splitRightTag.style.cssText =
      "position:absolute;top:40px;right:10px;padding:3px 7px;border-radius:3px;" +
      "background:rgba(20,20,26,0.86);border:1px solid rgba(255,255,255,0.18);color:#c8c8d4;" +
      "font:600 10px ui-monospace,monospace;pointer-events:none;display:none;";
    splitRightTag.textContent = "Raw Triangles \u2192";

    const gameOverEl = document.createElement("div");
    gameOverEl.style.cssText =
      "position:absolute;inset:0;display:none;align-items:center;justify-content:center;flex-direction:column;gap:8px;" +
      "background:rgba(8,8,12,0.72);font-family:ui-monospace,monospace;color:#f2f1f4;pointer-events:none;";
    gameOverEl.innerHTML =
      "<div style='font-size:24px;font-weight:800;letter-spacing:0.12em;color:#e51e3b;'>VALKYRIE DESTROYED</div>" +
      "<div class='go-score' style='font-size:14px;color:#f6c85f;'></div>" +
      "<div style='font-size:12px;color:#c0c0cc;'>Press R to launch next sortie</div>";
    const goScore = gameOverEl.querySelector(".go-score");

    root.appendChild(canvas);
    root.appendChild(topHud);
    root.appendChild(bossBarWrap);
    root.appendChild(bottomHud);
    root.appendChild(splitLeftTag);
    root.appendChild(splitRightTag);
    root.appendChild(gameOverEl);
    containerEl.appendChild(root);

    let gl = null;
    let useOctNormal = false;
    let maxHwPtSize = 64.0;
    let dotProg = null, dotMirrorProg = null, triProg = null, shadowProg = null, resolveProg = null, fxaaProg = null;
    let patchTex = null, instTex = null;
    let entryVao = null, entryVbo = null, fsVao = null;
    let gbufFbo = null, gbuf0Tex = null, gbuf1Tex = null, gbufDepthTex = null, gbufW = 0, gbufH = 0;
    let reflFbo = null, reflColorTex = null, reflDepthRb = null, reflW = 0, reflH = 0;
    let postFbo = null, postColorTex = null;
    let shadowFbo = null, shadowDepthTex = null;

    let wasm = null;
    let gamePtr = 0;
    let offs = null;
    let ready = false;
    let visible = false;
    let splitX = 0.5;
    let aimNdcX = 0.0, aimNdcY = 0.0, pointerActive = 0;
    let lastFps = 0, fpsFrames = 0, fpsAccum = 0, lastHudMs = 0;

    window.addEventListener("mousemove", (ev) => {
      if (!visible) return;
      const rect = canvas.getBoundingClientRect();
      if (rect.width <= 0 || rect.height <= 0) return;
      const nx = Math.max(0.0, Math.min(1.0, (ev.clientX - rect.left) / rect.width));
      const ny = Math.max(0.0, Math.min(1.0, (ev.clientY - rect.top) / rect.height));
      aimNdcX = nx * 2.0 - 1.0;
      aimNdcY = 1.0 - ny * 2.0;
      pointerActive = 1;
      if (ev.shiftKey && wasm && gamePtr) {
        splitX = Math.max(0.05, Math.min(0.95, nx));
        wasm.vl_svg3d_game_set_split(gamePtr, splitX);
      }
    });

    function ensureRenderTargets(cw, ch) {
      if (gbufW === cw && gbufH === ch && gbufFbo) return;
      gbufW = cw; gbufH = ch;

      if (!gbufFbo) gbufFbo = gl.createFramebuffer();
      if (!gbuf0Tex) gbuf0Tex = gl.createTexture();
      if (!gbuf1Tex) gbuf1Tex = gl.createTexture();
      if (!gbufDepthTex) gbufDepthTex = gl.createTexture();

      gl.bindTexture(gl.TEXTURE_2D, gbuf0Tex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, useOctNormal ? gl.RGBA8 : gl.RGBA16F, cw, ch, 0, gl.RGBA, useOctNormal ? gl.UNSIGNED_BYTE : gl.HALF_FLOAT, null);

      gl.bindTexture(gl.TEXTURE_2D, gbuf1Tex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, cw, ch, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);

      gl.bindTexture(gl.TEXTURE_2D, gbufDepthTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.NONE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, cw, ch, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);

      gl.bindFramebuffer(gl.FRAMEBUFFER, gbufFbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, gbuf0Tex, 0);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT1, gl.TEXTURE_2D, gbuf1Tex, 0);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, gbufDepthTex, 0);
      gl.drawBuffers([gl.COLOR_ATTACHMENT0, gl.COLOR_ATTACHMENT1]);
      if (!useOctNormal && gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
        useOctNormal = true;
        gl.bindTexture(gl.TEXTURE_2D, gbuf0Tex);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, cw, ch, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      }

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
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, reflW, reflH, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
      gl.bindRenderbuffer(gl.RENDERBUFFER, reflDepthRb);
      gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT16, reflW, reflH);
      gl.bindFramebuffer(gl.FRAMEBUFFER, reflFbo);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, reflColorTex, 0);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, reflDepthRb);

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

    function init(wasmExports) {
      if (ready) return;
      wasm = wasmExports;
      gl = canvas.getContext("webgl2", {
        antialias: false, alpha: false, depth: true, stencil: false, powerPreference: "high-performance",
      });
      if (!gl) throw new Error("WebGL2 required for SOLARIS 3D");

      const hasFloat = Boolean(gl.getExtension("EXT_color_buffer_float"));
      const hasHalf = Boolean(gl.getExtension("EXT_color_buffer_half_float"));
      useOctNormal = !(hasFloat || hasHalf);
      const ptRange = gl.getParameter(gl.ALIASED_POINT_SIZE_RANGE);
      maxHwPtSize = Math.min(ptRange && ptRange[1] ? ptRange[1] : 64.0, 80.0);

      dotProg = linkProgram(gl, DOT_VERT_SRC, DOT_GBUF_FRAG_SRC, [
        "uPatchTex", "uInstTex", "uViewProj", "uInvViewProj", "uViewport",
        "uCamPos", "uSubdiv", "uMirrorMode", "uMaxPointSize", "uOctNormal",
      ]);
      dotMirrorProg = linkProgram(gl, DOT_VERT_SRC, DOT_MIRROR_FRAG_SRC, [
        "uPatchTex", "uInstTex", "uViewProj", "uInvViewProj", "uViewport",
        "uCamPos", "uSubdiv", "uMirrorMode", "uMaxPointSize",
      ]);
      triProg = linkProgram(gl, TRI_VERT_SRC, TRI_GBUF_FRAG_SRC, [
        "uPatchTex", "uInstTex", "uViewProj", "uMirrorMode", "uOctNormal",
      ]);
      shadowProg = linkProgram(gl, SHADOW_VERT_SRC, SHADOW_FRAG_SRC, [
        "uPatchTex", "uInstTex", "uLightVP",
      ]);
      resolveProg = linkProgram(gl, FS_VERT_SRC, RESOLVE_FRAG_SRC, [
        "uGbuf0", "uGbuf1", "uDepthTex", "uShadowTex", "uReflTex",
        "uInvViewProj", "uLightVP", "uViewport", "uCamPos", "uPlayerPos",
        "uAimWorld", "uOctNormal", "uHurtFlash",
      ]);
      fxaaProg = linkProgram(gl, FS_VERT_SRC, FXAA_FRAG_SRC, [
        "uColorTex", "uViewport", "uCompareMode", "uSplitX",
      ]);

      // Bind static sampler units once
      gl.useProgram(dotProg.prog); gl.uniform1i(dotProg.u.uPatchTex, 0); gl.uniform1i(dotProg.u.uInstTex, 1);
      gl.useProgram(dotMirrorProg.prog); gl.uniform1i(dotMirrorProg.u.uPatchTex, 0); gl.uniform1i(dotMirrorProg.u.uInstTex, 1);
      gl.useProgram(triProg.prog); gl.uniform1i(triProg.u.uPatchTex, 0); gl.uniform1i(triProg.u.uInstTex, 1);
      gl.useProgram(shadowProg.prog); gl.uniform1i(shadowProg.u.uPatchTex, 0); gl.uniform1i(shadowProg.u.uInstTex, 1);
      gl.useProgram(resolveProg.prog);
      gl.uniform1i(resolveProg.u.uGbuf0, 0); gl.uniform1i(resolveProg.u.uGbuf1, 1);
      gl.uniform1i(resolveProg.u.uDepthTex, 2); gl.uniform1i(resolveProg.u.uShadowTex, 3);
      gl.uniform1i(resolveProg.u.uReflTex, 4);
      gl.useProgram(fxaaProg.prog); gl.uniform1i(fxaaProg.u.uColorTex, 0);

      // Allocate Pure-Blood GpuSvg3dGameState once in WASM linear memory & build all 7 CNC meshes!
      const stateBytes = wasm.vl_svg3d_game_size() >>> 0;
      gamePtr = wasm.blood_alloc(stateBytes, 16) >>> 0;
      wasm.vl_svg3d_game_init(gamePtr);
      offs = {
        frame: wasm.vl_svg3d_game_stat(gamePtr, 8) >>> 0,
        instances: wasm.vl_svg3d_game_stat(gamePtr, 9) >>> 0,
        drawEntries: wasm.vl_svg3d_game_stat(gamePtr, 10) >>> 0,
        reflEntries: wasm.vl_svg3d_game_stat(gamePtr, 11) >>> 0,
        patchTex: wasm.vl_svg3d_game_stat(gamePtr, 12) >>> 0,
      };

      // Upload Pure-Blood RGBA32F patch texture ONCE (1152 x 32 = 4096 PN-Patches!)
      patchTex = gl.createTexture();
      gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
      gl.bindTexture(gl.TEXTURE_2D, patchTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      const patchView = new Float32Array(wasm.memory.buffer, gamePtr + offs.patchTex, 1152 * 32 * 4);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA32F, 1152, 32, 0, gl.RGBA, gl.FLOAT, patchView);

      // Dynamic 5 x 128 RGBA32F instance transform texture
      instTex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, instTex);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA32F, 5, 128, 0, gl.RGBA, gl.FLOAT, null);

      // Instanced draw-entry uint32 VBO
      entryVao = gl.createVertexArray();
      entryVbo = gl.createBuffer();
      gl.bindVertexArray(entryVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, entryVbo);
      gl.bufferData(gl.ARRAY_BUFFER, 24576 * 4, gl.DYNAMIC_DRAW);
      gl.enableVertexAttribArray(0);
      gl.vertexAttribIPointer(0, 1, gl.UNSIGNED_INT, 4, 0);
      gl.vertexAttribDivisor(0, 1);
      gl.bindVertexArray(null);

      fsVao = gl.createVertexArray();

      // 2048px Shadow map FBO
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

      ready = true;
    }

    function setVisible(v) {
      visible = Boolean(v);
      root.style.display = visible ? "block" : "none";
    }

    function stepAndRender(dtMs, moveF, moveR, buttons, rect, playSfxFn) {
      if (!ready || !gl || !wasm) return null;

      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      const cw = Math.max(320, Math.round((rect.width || 640) * dpr));
      const ch = Math.max(180, Math.round((rect.height || 360) * dpr));
      if (canvas.width !== cw || canvas.height !== ch) {
        canvas.width = cw;
        canvas.height = ch;
      }
      ensureRenderTargets(cw, ch);

      // 1. Run 100% Pure-Blood WASM32 3D game step, culling & Nano-Dot tier bucketing!
      wasm.vl_svg3d_game_step(
        gamePtr, dtMs, moveF, moveR, aimNdcX, aimNdcY, pointerActive, buttons, cw, ch
      );
      if (playSfxFn) {
        for (let i = 0; i < 8; i++) {
          const sfx = wasm.vl_svg3d_game_pop_sfx(gamePtr) >>> 0;
          if (sfx === 0) break;
          playSfxFn(sfx);
        }
      }

      // Zero-copy typed views directly into Pure-Blood WASM linear memory
      const mem = wasm.memory.buffer;
      const fBase = gamePtr + offs.frame;
      const viewProj = new Float32Array(mem, fBase + 0, 16);
      const invViewProj = new Float32Array(mem, fBase + 64, 16);
      const lightVP = new Float32Array(mem, fBase + 128, 16);
      const camPos = new Float32Array(mem, fBase + 192, 4);
      const playerPos = new Float32Array(mem, fBase + 208, 4);
      const aimWorld = new Float32Array(mem, fBase + 224, 4);
      const hudF = new Float32Array(mem, fBase + 240, 8);
      const hudU = new Uint32Array(mem, fBase + 272, 8);
      const tierCounts = new Uint32Array(mem, fBase + 304, 8);
      const tierOffsets = new Uint32Array(mem, fBase + 336, 8);
      const reflCounts = new Uint32Array(mem, fBase + 368, 8);
      const reflOffsets = new Uint32Array(mem, fBase + 400, 8);
      const stats = new Uint32Array(mem, fBase + 432, 4);

      const instCount = Math.min(128, hudU[7]);
      const compareMode = hudU[6]; // 0=Pure Nano-Dots, 1=Split Dot|Tri, 2=Raw Tris
      const visPatches = stats[3];
      const dotsDrawn = stats[1];
      const maxS = stats[2];

      // Upload active instance transforms (5 x instCount RGBA32F)
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, patchTex);
      gl.activeTexture(gl.TEXTURE1);
      gl.bindTexture(gl.TEXTURE_2D, instTex);
      if (instCount > 0) {
        const instView = new Float32Array(mem, gamePtr + offs.instances, instCount * 20);
        gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 5, instCount, gl.RGBA, gl.FLOAT, instView);
      }

      // 2. Shadow Map Pass (2048px)
      gl.bindVertexArray(entryVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, entryVbo);
      const drawView = new Uint32Array(mem, gamePtr + offs.drawEntries, Math.max(1, visPatches));
      if (visPatches > 0) gl.bufferSubData(gl.ARRAY_BUFFER, 0, drawView, 0, visPatches);

      gl.bindFramebuffer(gl.FRAMEBUFFER, shadowFbo);
      gl.viewport(0, 0, SHADOW_RES, SHADOW_RES);
      gl.disable(gl.SCISSOR_TEST);
      gl.enable(gl.DEPTH_TEST);
      gl.depthMask(true);
      gl.disable(gl.CULL_FACE);
      gl.enable(gl.POLYGON_OFFSET_FILL);
      gl.polygonOffset(1.8, 2.5);
      gl.clear(gl.DEPTH_BUFFER_BIT);
      if (visPatches > 0) {
        gl.useProgram(shadowProg.prog);
        gl.uniformMatrix4fv(shadowProg.u.uLightVP, false, lightVP);
        gl.drawArraysInstanced(gl.TRIANGLES, 0, 3, visPatches);
      }
      gl.disable(gl.POLYGON_OFFSET_FILL);

      // 3. Half-Res Planar Mirror Reflection Pass (100% Pure Mirrored Nano-Dots!)
      let reflTotal = 0;
      for (let t = 0; t < 8; t++) reflTotal += reflCounts[t];
      gl.bindFramebuffer(gl.FRAMEBUFFER, reflFbo);
      gl.viewport(0, 0, reflW, reflH);
      gl.clearColor(0.0, 0.0, 0.0, 0.0);
      gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      if (reflTotal > 0) {
        const reflView = new Uint32Array(mem, gamePtr + offs.reflEntries, reflTotal);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, reflView, 0, reflTotal);
        gl.useProgram(dotMirrorProg.prog);
        gl.uniformMatrix4fv(dotMirrorProg.u.uViewProj, false, viewProj);
        gl.uniformMatrix4fv(dotMirrorProg.u.uInvViewProj, false, invViewProj);
        gl.uniform2f(dotMirrorProg.u.uViewport, reflW, reflH);
        gl.uniform3f(dotMirrorProg.u.uCamPos, camPos[0], camPos[1], camPos[2]);
        gl.uniform1i(dotMirrorProg.u.uMirrorMode, 1);
        gl.uniform1f(dotMirrorProg.u.uMaxPointSize, maxHwPtSize);
        for (let t = 0; t < 8; t++) {
          const cnt = reflCounts[t];
          if (cnt === 0) continue;
          gl.uniform1i(dotMirrorProg.u.uSubdiv, TIER_S[t]);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, reflView, reflOffsets[t], cnt);
          gl.drawArraysInstanced(gl.POINTS, 0, TIER_K[t], cnt);
        }
      }

      // 4. Main G-Buffer Pass (Pure Nano-Dots / Split Dot|Tri / Raw Tris)
      gl.bindFramebuffer(gl.FRAMEBUFFER, gbufFbo);
      gl.viewport(0, 0, cw, ch);
      gl.clearColor(0.0, 0.0, 0.0, 0.0);

      const drawNanoDots = () => {
        gl.useProgram(dotProg.prog);
        gl.uniformMatrix4fv(dotProg.u.uViewProj, false, viewProj);
        gl.uniformMatrix4fv(dotProg.u.uInvViewProj, false, invViewProj);
        gl.uniform2f(dotProg.u.uViewport, cw, ch);
        gl.uniform3f(dotProg.u.uCamPos, camPos[0], camPos[1], camPos[2]);
        gl.uniform1i(dotProg.u.uMirrorMode, 0);
        gl.uniform1f(dotProg.u.uMaxPointSize, maxHwPtSize);
        gl.uniform1i(dotProg.u.uOctNormal, useOctNormal ? 1 : 0);
        for (let t = 0; t < 8; t++) {
          const cnt = tierCounts[t];
          if (cnt === 0) continue;
          gl.uniform1i(dotProg.u.uSubdiv, TIER_S[t]);
          gl.bufferSubData(gl.ARRAY_BUFFER, 0, drawView, tierOffsets[t], cnt);
          gl.drawArraysInstanced(gl.POINTS, 0, TIER_K[t], cnt);
        }
      };

      const drawRawTris = () => {
        if (visPatches === 0) return;
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, drawView, 0, visPatches);
        gl.useProgram(triProg.prog);
        gl.uniformMatrix4fv(triProg.u.uViewProj, false, viewProj);
        gl.uniform1i(triProg.u.uMirrorMode, 0);
        gl.uniform1i(triProg.u.uOctNormal, useOctNormal ? 1 : 0);
        gl.drawArraysInstanced(gl.TRIANGLES, 0, 3, visPatches);
      };

      if (compareMode === 1) {
        const splitPx = Math.max(1, Math.min(cw - 1, Math.round(cw * splitX)));
        gl.enable(gl.SCISSOR_TEST);
        gl.scissor(0, 0, splitPx, ch);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        drawNanoDots();
        gl.scissor(splitPx, 0, cw - splitPx, ch);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        drawRawTris();
        gl.disable(gl.SCISSOR_TEST);
      } else if (compareMode === 2) {
        gl.disable(gl.SCISSOR_TEST);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        drawRawTris();
      } else {
        gl.disable(gl.SCISSOR_TEST);
        gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        drawNanoDots();
      }

      // 5. Full-Screen Resolve -> postFbo
      gl.bindFramebuffer(gl.FRAMEBUFFER, postFbo);
      gl.viewport(0, 0, cw, ch);
      gl.disable(gl.DEPTH_TEST);
      gl.useProgram(resolveProg.prog);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, gbuf0Tex);
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, gbuf1Tex);
      gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, gbufDepthTex);
      gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, shadowDepthTex);
      gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, reflColorTex);
      gl.uniformMatrix4fv(resolveProg.u.uInvViewProj, false, invViewProj);
      gl.uniformMatrix4fv(resolveProg.u.uLightVP, false, lightVP);
      gl.uniform2f(resolveProg.u.uViewport, cw, ch);
      gl.uniform4fv(resolveProg.u.uCamPos, camPos);
      gl.uniform4fv(resolveProg.u.uPlayerPos, playerPos);
      gl.uniform4fv(resolveProg.u.uAimWorld, aimWorld);
      gl.uniform1i(resolveProg.u.uOctNormal, useOctNormal ? 1 : 0);
      gl.uniform1f(resolveProg.u.uHurtFlash, hudF[7]);
      gl.bindVertexArray(fsVao);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      // 6. FXAA 3.11 Post-Pass -> screen
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.viewport(0, 0, cw, ch);
      gl.useProgram(fxaaProg.prog);
      gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, postColorTex);
      gl.uniform2f(fxaaProg.u.uViewport, cw, ch);
      gl.uniform1i(fxaaProg.u.uCompareMode, compareMode);
      gl.uniform1f(fxaaProg.u.uSplitX, splitX);
      gl.bindVertexArray(fsVao);
      gl.drawArrays(gl.TRIANGLES, 0, 3);

      // Telemetry & HUD update
      fpsFrames++;
      fpsAccum += dtMs;
      if (fpsAccum >= 250) {
        lastFps = Math.round((fpsFrames * 1000) / fpsAccum);
        fpsFrames = 0;
        fpsAccum = 0;
      }

      const now = performance.now();
      if (now - lastHudMs > 70) {
        lastHudMs = now;
        const dotsTxt = dotsDrawn >= 1e6 ? `${(dotsDrawn / 1e6).toFixed(2)}M` : `${Math.round(dotsDrawn / 1000)}K`;
        const modeLabel = compareMode === 0 ? "Nano-Dots (0 Tris)" : compareMode === 1 ? "Split Dot|Tri" : "Raw Tris";
        statsBadge.textContent = `SOLARIS  ${dotsTxt} dots (S\u2264${maxS})  ${modeLabel}`;
        wbWave.textContent = `WAVE ${hudU[1]}`;
        wbHost.textContent = `HOSTILES ${hudU[4]}`;
        wbScore.textContent = `SCORE ${hudU[0].toLocaleString()}`;
        wbCombo.textContent = `x${hudU[3]}`;

        hpVal.textContent = String(Math.ceil(hudF[0]));
        hpBar.style.width = `${Math.max(0, Math.min(100, (hudF[0] / Math.max(1, hudF[1])) * 100))}%`;
        shVal.textContent = String(Math.ceil(hudF[2]));
        shBar.style.width = `${Math.max(0, Math.min(100, hudF[2]))}%`;

        dashPip.textContent = hudF[3] >= 0.99 ? "READY" : `${Math.round(hudF[3] * 100)}%`;
        dashPip.style.color = hudF[3] >= 0.99 ? "#38d9ff" : "#787886";
        novaPip.textContent = hudF[4] >= 0.99 ? "READY" : `${Math.round(hudF[4] * 100)}%`;
        novaPip.style.color = hudF[4] >= 0.99 ? "#f6c85f" : "#787886";

        bossBarWrap.style.display = hudF[6] > 0.001 ? "block" : "none";
        if (hudF[6] > 0.001) bossFill.style.width = `${Math.round(hudF[6] * 100)}%`;

        const showSplit = compareMode === 1 && visible;
        splitLeftTag.style.display = showSplit ? "block" : "none";
        splitRightTag.style.display = showSplit ? "block" : "none";

        gameOverEl.style.display = hudU[5] ? "flex" : "none";
        if (hudU[5]) goScore.textContent = `WAVE ${hudU[1]}   KILLS ${hudU[2]}   SCORE ${hudU[0].toLocaleString()}`;
      }

      return {
        cw, ch, fps: lastFps,
        score: hudU[0], wave: hudU[1], kills: hudU[2], combo: hudU[3],
        dotsDrawn, visPatches, maxS, compareMode,
      };
    }

    return {
      getCanvas: () => canvas,
      isReady: () => ready,
      init,
      setVisible,
      stepAndRender,
      restart() {
        if (wasm && gamePtr) wasm.vl_svg3d_game_init(gamePtr);
      },
      cycleCompare() {
        return (wasm && gamePtr) ? (wasm.vl_svg3d_game_cycle_compare(gamePtr) >>> 0) : 0;
      },
      cycleCamera() {
        return (wasm && gamePtr) ? (wasm.vl_svg3d_game_cycle_camera(gamePtr) >>> 0) : 0;
      },
    };
  }

  window.VogelleicheSvg3dGame = { createController };
})();
