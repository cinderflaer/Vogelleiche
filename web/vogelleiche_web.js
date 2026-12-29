(() => {
  "use strict";

  const WIDTH = 640;
  const HEIGHT = 360;
  const WASM_URL = "dist/vogelleiche_demos.wasm";

  const BTN_JUMP = 1;
  const BTN_FIRE = 2;
  const BTN_SLAM = 4;
  const BTN_GRAV_FLIP = 8;
  const BTN_DASH = 16;
  const BTN_RESTART = 32;
  const BTN_ALT = 128;
  const BTN_TURN_L = 256;
  const BTN_TURN_R = 512;

  const CONTROLS_BY_DEMO = {
    0: [
      ["WASD + Mouse", "Move, air-strafe, and look (Q/E or Arrows turn)"],
      ["Space", "Bunny-hop chain and airborne wall-kick"],
      ["Shift / C", "Ground dash on floor, slam-storage dive midair"],
      ["LMB / F", "Rocket launcher (aim down at feet to rocket jump)"],
      ["RMB / G", "Low-G air-glide hover"],
      ["F11 / R / M", "Fullscreen, restart, or toggle audio"],
    ],
    1: [
      ["A / D / Arrows", "Strafe starfighter across sector"],
      ["Space / LMB", "Rapid twin-laser cannons"],
      ["Shift", "Invulnerable phase-dash burst"],
      ["F11 / R / M", "Fullscreen, restart, or toggle audio"],
    ],
    2: [
      ["Drag / WASD", "Orbit 3D camera yaw and pitch"],
      ["Space", "Toggle continuous turntable spin"],
      ["F / Click", "Toggle solid shaded and wireframe mode"],
      ["R", "Reset orbit camera"],
    ],
    3: [
      ["WASD + Drag", "Fly camera (Space up, Shift down, Q/E turn)"],
      ["O", "10s cinematic flythrough under the arch"],
      ["N / 1-5", "Scene: Caldera / Planet / Marbles / Overhang / Mote World"],
      ["T", "Animate golden-hour sun arc"],
      ["G / F / U", "Toggle Gap Close / Filter / Temporal AA"],
      ["H / P / M", "Hole-check sky / Page tint / Audio"],
    ],
    4: [
      ["Left Drag", "Paint live water wakes, ripples & splash trails"],
      ["WASD / Right Drag", "Orbit camera around basin (Q/E turn)"],
      ["Space", "Trigger radial splash pulse"],
      ["N / 1-3", "Scene: Waterfall / Coastal Cove / Dam Break"],
      ["C / F / B / V", "Toggle Caustics / Foam / Buoys / Inflow"],
      ["P / O / R", "Pause / Auto-orbit / Reset scene"],
    ],
    5: [
      ["WASD + Drag", "Fly camera (Space up, Shift down, Arrows turn)"],
      ["1-5 / N", "World: Caldera / Matterhorn / Canyon / Archipelago / Fjord"],
      ["O", "10s cinematic flythrough"],
      ["T", "Animate sun time-of-day arc"],
      ["Q", "Preset: AAA-Ultra / 1K-Fast"],
      ["R / F11", "Reset hero shot or toggle fullscreen"],
    ],
    6: [
      ["Drag / Wheel", "Orbit sculpture & macro zoom (1x-80x onto bevels)"],
      ["M / 1-5", "Material: Gold / Marble / Titanium / Porcelain / Zebra C2"],
      ["C", "Compare: C2 Infinite / Voxel C0 / Split-Screen (Shift+move)"],
      ["X / Z", "Volumetric SDF cross-section slicer / Step macro zoom"],
      ["O", "Cinematic macro-zoom turntable showcase"],
      ["Drop .obj", "Convert ANY Blender .obj live into C2 SVG-3D"],
    ],
    7: [
      ["WASD / Arrows", "Omnidirectional 3D hover-thrust & banking roll"],
      ["Mouse + LMB / Space", "3D Aim & Rapid Twin-Plasma Blasters"],
      ["RMB / G", "Solaris Rail-Nova piercing 5-bolt spread"],
      ["Shift", "Invulnerable Phase-Dash burst"],
      ["V / C", "Toggle Split Dot|Tri proof / Camera (Chase · Macro · High)"],
      ["R / M / F11", "Restart sortie / Audio / Fullscreen (100% Pure Blood WASM32)"],
    ],
  };

  const MOTE_SCENES = ["Aether Caldera", "Planet Alpine", "Glass Marbles", "Overhang Cliff", "Mote World"];
  const MOTE_FLAG_NO_CLOSING = 4;
  const MOTE_FLAG_NO_FILTER = 8;
  const MOTE_FLAG_MAGENTA_SKY = 32;
  const MOTE_FLAG_SHOW_PAGES = 64;
  const MOTE_FLAG_TEMPORAL_AA = 512;

  const BT_SCENES = ["Canyon Waterfall", "Coastal Cove", "Dam Break"];
  const BT_FLAG_PAUSED = 1;
  const BT_FLAG_CAUSTICS = 2;
  const BT_FLAG_FOAM = 4;
  const BT_FLAG_BUOYS = 8;
  const BT_FLAG_WATERFALL_ON = 16;
  const BT_FLAG_AUTO_ORBIT = 32;

  let canvas = document.getElementById("vl-canvas");
  let cpuCtx = null;
  const viewportFrame = document.getElementById("viewport-frame");
  const statusPill = document.getElementById("status-pill");
  const errorOverlay = document.getElementById("error-overlay");
  const errorDetail = document.getElementById("error-detail");
  const btnRetry = document.getElementById("btn-retry");
  const controlsBar = document.getElementById("controls-bar");
  const statBackend = document.getElementById("stat-backend");
  const statFps = document.getElementById("stat-fps");
  const statTris = document.getElementById("stat-tris");
  const statUps = document.getElementById("stat-ups");
  const statScore = document.getElementById("stat-score");
  const statWasm = document.getElementById("stat-wasm");
  const adapterNameEl = document.getElementById("adapter-name");
  const adapterDrawsEl = document.getElementById("adapter-draws");
  const btnPlay = document.getElementById("btn-play");
  const btnAudio = document.getElementById("btn-audio");
  const btnRestart = document.getElementById("btn-restart");
  const btnFullscreen = document.getElementById("btn-fullscreen");
  const btnExitFs = document.getElementById("btn-exit-fs");
  const btnMsaa = document.getElementById("btn-msaa");
  const btnSsao = document.getElementById("btn-ssao");
  const btnMblur = document.getElementById("btn-mblur");
  const btnBloom = document.getElementById("btn-bloom");
  const btnAa = document.getElementById("btn-aa");
  const btnTonemap = document.getElementById("btn-tonemap");
  const tabButtons = Array.from(document.querySelectorAll(".tab-btn"));
  const backendButtons = Array.from(document.querySelectorAll(".backend-btn"));

  let wasm = null;
  let statePtr = 0;
  let fbPtr = 0;
  let streamPtr = 0;
  let shadowPtr = 0;
  let atlasPtr = 0;
  let atlasR2Ptr = 0;
  let csmPtr = 0;
  let ssaoPtr = 0;
  let mblurPtr = 0;
  let prevVpPtr = 0;
  let uiRichPtr = 0;
  let terrainPtr = 0;
  let postPtr = 0;
  let instPtr = 0;
  let fontPtr = 0;
  let fontSdfPtr = 0;
  let motePtr = 0;
  let moteScratchPtr = 0;
  let moteOffsets = null;
  let btPtr = 0;
  let btScratchPtr = 0;
  let btOffsets = null;
  let btBrushActive = false;
  let btBrushUvX = 0.5;
  let btBrushUvZ = 0.5;
  let btOrbitDragging = false;
  let streamReader = null;
  let msaaEnabled = true;
  let ssaoEnabled = true;
  let mblurEnabled = false;
  let bloomEnabled = true;
  let aaMode = 2; // 0 = off, 1 = FXAA, 2 = SMAA
  let tonemapMode = 0;
  let hasPrevVp = false;
  let gpuBackend = null;
  let wasmBackendInitDone = false;
  let preferredBackend = "auto";
  let activeBackendKind = "cpu";
  let backendSwitchSeq = 0;

  let cachedBuffer = null;
  let imageData = null;
  let currentDemo = 7;
  let aetherCtrl = null;
  let aetherReady = false;
  let aetherInitPromise = null;
  let aetherErr = "";
  let svg3dCtrl = null;
  let svg3dReady = false;
  let svg3dInitPromise = null;
  let svg3dErr = "";
  let svg3dGameCtrl = null;
  let svg3dGameErr = "";
  let audioEnabled = true;
  let audioCtx = null;
  let dragging = false;
  let rafId = 0;

  const keys = new Set();
  let mouseButtons = 0;
  let mouseDx = 0;
  let mouseDy = 0;
  let pulseButtons = 0;
  let bhopPitchStep = 0;

  let lastTs = 0;
  let fpsFrames = 0;
  let fpsAccum = 0;
  let lastTris = 0;
  let lastDraws = 0;

  function ensureAudio() {
    if (!audioEnabled) return null;
    if (!audioCtx) {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (AC) audioCtx = new AC();
    }
    if (audioCtx && audioCtx.state === "suspended") {
      audioCtx.resume().catch(() => {});
    }
    return audioCtx;
  }

  function playTone(type, f0, f1, dur, gainPeak) {
    const ac = ensureAudio();
    if (!ac) return;
    const now = ac.currentTime;
    const osc = ac.createOscillator();
    const gain = ac.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(f0, now);
    if (f1 !== f0) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(25, f1), now + dur);
    }
    gain.gain.setValueAtTime(0.0001, now);
    gain.gain.linearRampToValueAtTime(gainPeak, now + 0.008);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + dur);
    osc.connect(gain);
    gain.connect(ac.destination);
    osc.start(now);
    osc.stop(now + dur + 0.01);
  }

  function playNoise(dur, gainPeak, filterHz) {
    const ac = ensureAudio();
    if (!ac) return;
    const len = Math.max(1, Math.floor(ac.sampleRate * dur));
    const buf = ac.createBuffer(1, len, ac.sampleRate);
    const data = buf.getChannelData(0);
    for (let i = 0; i < len; i++) {
      data[i] = (Math.random() * 2 - 1) * (1 - i / len);
    }
    const src = ac.createBufferSource();
    src.buffer = buf;
    const filt = ac.createBiquadFilter();
    filt.type = "lowpass";
    filt.frequency.value = filterHz;
    const gain = ac.createGain();
    const now = ac.currentTime;
    gain.gain.setValueAtTime(gainPeak, now);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + dur);
    src.connect(filt);
    filt.connect(gain);
    gain.connect(ac.destination);
    src.start(now);
  }

  function playSfx(code) {
    if (!audioEnabled || !audioCtx || audioCtx.state !== "running") return;
    switch (code) {
      case 1:
        playNoise(0.22, 0.16, 620);
        playTone("sawtooth", 145, 42, 0.2, 0.12);
        break;
      case 2:
        playTone("square", 820, 240, 0.075, 0.055);
        break;
      case 3:
        playTone("triangle", 220, 90, 0.06, 0.08);
        break;
      case 4:
        playNoise(0.16, 0.12, 1200);
        playTone("sawtooth", 340, 88, 0.16, 0.09);
        break;
      case 5: {
        const f = 330 + (bhopPitchStep % 8) * 55;
        bhopPitchStep++;
        playTone("triangle", f, f * 1.25, 0.08, 0.07);
        break;
      }
      case 6:
        playNoise(0.26, 0.2, 420);
        playTone("sine", 130, 34, 0.24, 0.16);
        break;
      case 7:
        playTone("sawtooth", 190, 760, 0.19, 0.1);
        break;
      case 8:
        playTone("triangle", 180, 440, 0.09, 0.085);
        break;
      case 9:
        playTone("sine", 260, 620, 0.22, 0.09);
        playTone("triangle", 520, 280, 0.22, 0.06);
        break;
      case 10:
        playTone("square", 440, 660, 0.12, 0.07);
        setTimeout(() => playTone("square", 660, 880, 0.18, 0.07), 90);
        break;
      case 11:
        playNoise(0.14, 0.15, 500);
        playTone("sawtooth", 120, 55, 0.14, 0.11);
        break;
      case 12:
        playTone("sine", 540, 960, 0.12, 0.075);
        break;
      default:
        break;
    }
  }

  function renderControlsLegend(demoId) {
    const items = CONTROLS_BY_DEMO[demoId] || [];
    controlsBar.innerHTML = "";
    for (const [key, desc] of items) {
      const row = document.createElement("div");
      row.className = "ctrl-item";
      const k = document.createElement("kbd");
      k.className = "ctrl-key";
      k.textContent = key;
      const d = document.createElement("span");
      d.className = "ctrl-desc";
      d.textContent = desc;
      row.appendChild(k);
      row.appendChild(d);
      controlsBar.appendChild(row);
    }
  }

  function pickBloodtideWaterUv(clientX, clientY) {
    if (!wasm || !btPtr || !btOffsets) return null;
    const rect = canvas.getBoundingClientRect();
    if (rect.width <= 0 || rect.height <= 0) return null;
    const cam = new Float32Array(wasm.memory.buffer, btPtr + btOffsets.camera, 16);
    const wf = cam[7] || rect.width;
    const hf = cam[11] || rect.height;
    const focal = cam[3] || hf;
    const px = ((clientX - rect.left) / rect.width) * wf;
    const py = ((clientY - rect.top) / rect.height) * hf;
    const sx = (px - wf * 0.5) / focal;
    const sy = (hf * 0.5 - py) / focal;
    const rox = cam[0]; const roy = cam[1]; const roz = cam[2];
    const rdx = cam[12] + cam[4] * sx + cam[8] * sy;
    const rdy = cam[13] + cam[5] * sx + cam[9] * sy;
    const rdz = cam[14] + cam[6] * sx + cam[10] * sy;
    if (Math.abs(rdy) < 1e-4) return null;
    const t = (1.6 - roy) / rdy;
    if (t <= 0) return null;
    const wx = rox + rdx * t;
    const wz = roz + rdz * t;
    const u = (wx + 16.0) / 32.0;
    const v = (wz + 16.0) / 32.0;
    if (u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0) return null;
    return { u, v };
  }

  function bindCanvasEvents(el) {
    el.addEventListener("contextmenu", (ev) => ev.preventDefault());
    el.addEventListener("mousedown", (ev) => {
      ensureAudio();
      el.focus();
      if (ev.button === 0) mouseButtons |= 1;
      if (ev.button === 2) mouseButtons |= 2;
      if (currentDemo === 0 && document.pointerLockElement !== el && el.requestPointerLock) {
        el.requestPointerLock();
      } else if (currentDemo === 2 || currentDemo === 3) {
        dragging = true;
      } else if (currentDemo === 4) {
        if (ev.button === 2 || ev.shiftKey) {
          btOrbitDragging = true;
          dragging = true;
        } else if (ev.button === 0) {
          const hit = pickBloodtideWaterUv(ev.clientX, ev.clientY);
          if (hit) {
            btBrushActive = true;
            btBrushUvX = hit.u;
            btBrushUvZ = hit.v;
          }
        }
      }
    });
  }

  function replaceCanvas() {
    const next = document.createElement("canvas");
    next.id = "vl-canvas";
    next.width = WIDTH;
    next.height = HEIGHT;
    next.tabIndex = 0;
    next.setAttribute("aria-label", "Vogelleiche WebAssembly game viewport");
    canvas.replaceWith(next);
    canvas = next;
    bindCanvasEvents(canvas);
    return canvas;
  }

  function syncCanvasSize() {
    if (activeBackendKind === "cpu") {
      if (canvas.width !== WIDTH || canvas.height !== HEIGHT) {
        canvas.width = WIDTH;
        canvas.height = HEIGHT;
      }
      canvas.classList.add("is-cpu");
      return;
    }
    canvas.classList.remove("is-cpu");
    const rect = viewportFrame.getBoundingClientRect();
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const targetW = Math.max(WIDTH, Math.round(rect.width * dpr));
    const targetH = Math.max(HEIGHT, Math.round(rect.height * dpr));
    if (canvas.width !== targetW || canvas.height !== targetH) {
      canvas.width = targetW;
      canvas.height = targetH;
    }
  }

  function updateBackendUi(shortLabel, adapterText, isCpu) {
    statBackend.textContent = shortLabel;
    statBackend.classList.toggle("is-cpu", isCpu);
    adapterNameEl.textContent = adapterText;
    for (const btn of backendButtons) {
      const selected = btn.dataset.backend === preferredBackend;
      btn.classList.toggle("is-toggled", selected);
      btn.setAttribute("aria-pressed", String(selected));
    }
  }

  async function initBackend(mode) {
    const seq = ++backendSwitchSeq;
    preferredBackend = mode;

    if (gpuBackend) {
      gpuBackend.dispose();
      gpuBackend = null;
    }
    cpuCtx = null;
    replaceCanvas();

    const api = window.VogelleicheGpu;
    const canTryWebGpu = Boolean(api && api.hasWebGpu() && (mode === "auto" || mode === "webgpu"));
    const canTryWebGl2 = Boolean(api && (mode === "auto" || mode === "webgl2"));

    let fallbackNote = "";

    if (canTryWebGpu) {
      try {
        syncCanvasSize();
        const atlas = streamReader ? streamReader.readAtlas() : null;
        const atlasR2 = streamReader ? streamReader.readAtlasR2() : null;
        const fontAtlas = streamReader ? streamReader.readFontAtlasSdf() : null;
        const backend = await api.createWebGpuBackend(canvas, () => {
          if (seq === backendSwitchSeq) initBackend("webgl2");
        }, atlas, atlasR2, fontAtlas);
        if (seq !== backendSwitchSeq) {
          backend.dispose();
          return;
        }
        gpuBackend = backend;
        activeBackendKind = "webgpu";
        syncCanvasSize();
        updateBackendUi(backend.shortLabel, `${backend.label} — ${backend.adapterName} [${backend.features}]`, false);
        return;
      } catch (err) {
        fallbackNote = ` (WebGPU unavailable: ${err.message})`;
        replaceCanvas();
      }
    }

    if (canTryWebGl2) {
      try {
        syncCanvasSize();
        const atlas = streamReader ? streamReader.readAtlas() : null;
        const atlasR2 = streamReader ? streamReader.readAtlasR2() : null;
        const fontAtlas = streamReader ? streamReader.readFontAtlasSdf() : null;
        const backend = api.createWebGl2Backend(canvas, atlas, atlasR2, fontAtlas);
        if (seq !== backendSwitchSeq) {
          backend.dispose();
          return;
        }
        gpuBackend = backend;
        activeBackendKind = "webgl2";
        syncCanvasSize();
        updateBackendUi(backend.shortLabel, `${backend.label} — ${backend.adapterName} [${backend.features}]${fallbackNote}`, false);
        return;
      } catch (err) {
        fallbackNote = ` (GPU unavailable: ${err.message})`;
        replaceCanvas();
      }
    }

    activeBackendKind = "cpu";
    cpuCtx = canvas.getContext("2d", { alpha: false });
    cachedBuffer = null;
    imageData = null;
    syncCanvasSize();
    updateBackendUi("CPU", `CPU Software — 2D Canvas Pixel Buffer${fallbackNote}`, true);
  }

  function ensureAether(mode) {
    if (!window.AetherAaa) {
      aetherErr = "aether_aaa.js missing";
      return Promise.resolve();
    }
    if (!aetherCtrl) {
      aetherCtrl = window.AetherAaa.createController(viewportFrame);
    }
    const isAetherActive = currentDemo === 5;
    aetherCtrl.setVisible(isAetherActive);
    if (isAetherActive && canvas) canvas.style.display = "none";
    const targetMode = mode || (preferredBackend === "cpu" ? "auto" : preferredBackend);
    aetherReady = false;
    aetherErr = "";
    aetherInitPromise = aetherCtrl.init(targetMode).then((b) => {
      aetherReady = true;
      const showNow = currentDemo === 5;
      aetherCtrl.setVisible(showNow);
      if (showNow && canvas) canvas.style.display = "none";
      if (showNow && b) {
        updateBackendUi(b.shortLabel, `${b.label} — ${b.adapterName} [${b.features}]`, false);
        syncButtonsUi();
      }
    }).catch((err) => {
      aetherErr = err.message;
      if (currentDemo === 5) syncButtonsUi();
    });
    return aetherInitPromise;
  }

  function ensureSvg3dGame() {
    if (!window.VogelleicheSvg3dGame) {
      svg3dGameErr = "svg3d_game_gpu.js missing";
      return;
    }
    if (!svg3dGameCtrl) {
      svg3dGameCtrl = window.VogelleicheSvg3dGame.createController(viewportFrame);
    }
    const isActive = currentDemo === 7;
    svg3dGameCtrl.setVisible(isActive);
    if (isActive && canvas) canvas.style.display = "none";
    if (isActive && aetherCtrl) aetherCtrl.setVisible(false);
    if (isActive && svg3dCtrl) svg3dCtrl.setVisible(false);
    if (wasm && !svg3dGameCtrl.isReady()) {
      try {
        svg3dGameCtrl.init(wasm);
        svg3dGameErr = "";
      } catch (err) {
        svg3dGameErr = err.message;
      }
    }
    if (isActive && svg3dGameCtrl.isReady()) {
      updateBackendUi("WebGL2", "Pure-Blood WASM32 + WebGL2 Nano-Dot Engine [0 Tris · FXAA 3.11]", false);
      syncButtonsUi();
    }
  }

  function ensureSvg3d() {
    if (!window.VogelleicheSvg3d) {
      svg3dErr = "svg3d_viewer.js missing";
      return Promise.resolve();
    }
    if (!svg3dCtrl) {
      svg3dCtrl = window.VogelleicheSvg3d.createController(viewportFrame);
    }
    const isActive = currentDemo === 6;
    svg3dCtrl.setVisible(isActive);
    if (isActive && canvas) canvas.style.display = "none";
    if (aetherCtrl && isActive) aetherCtrl.setVisible(false);
    svg3dReady = false;
    svg3dErr = "";
    svg3dInitPromise = svg3dCtrl.init().then((b) => {
      svg3dReady = true;
      const showNow = currentDemo === 6;
      svg3dCtrl.setVisible(showNow);
      if (showNow && canvas) canvas.style.display = "none";
      if (showNow && b) {
        updateBackendUi(b.shortLabel, `${b.label} — ${b.adapterName} [${b.features}]`, false);
        syncButtonsUi();
      }
    }).catch((err) => {
      svg3dErr = err.message;
      if (currentDemo === 6) syncButtonsUi();
    });
    return svg3dInitPromise;
  }

  function syncPostFxButtonsForDemo() {
    if (currentDemo === 7 && svg3dGameCtrl) {
      if (btnAa) {
        btnAa.textContent = "Dot|Tri (V)";
        btnAa.classList.toggle("is-toggled", true);
        btnAa.setAttribute("aria-pressed", "true");
      }
      if (btnTonemap) {
        btnTonemap.textContent = "Cam (C)";
        btnTonemap.classList.toggle("is-toggled", true);
      }
      if (btnBloom) {
        btnBloom.textContent = "FXAA 3.11";
        btnBloom.classList.toggle("is-toggled", true);
        btnBloom.setAttribute("aria-pressed", "true");
      }
    } else if (currentDemo === 6 && svg3dCtrl) {
      if (btnAa) {
        btnAa.textContent = svg3dCtrl.getCompareShort();
        btnAa.classList.toggle("is-toggled", true);
        btnAa.setAttribute("aria-pressed", "true");
      }
      if (btnTonemap) {
        btnTonemap.textContent = svg3dCtrl.getMaterialShort();
        btnTonemap.classList.toggle("is-toggled", true);
      }
      if (btnBloom) {
        const sOn = svg3dCtrl.isSliceActive();
        btnBloom.textContent = sOn ? "Slice: On" : "Slice";
        btnBloom.classList.toggle("is-toggled", sOn);
        btnBloom.setAttribute("aria-pressed", String(sOn));
      }
    } else if (currentDemo === 5 && aetherCtrl) {
      if (btnAa) {
        const on = aetherCtrl.isTaa();
        btnAa.textContent = on ? "TAA" : "TAA Off";
        btnAa.classList.toggle("is-toggled", on);
        btnAa.setAttribute("aria-pressed", String(on));
      }
      if (btnTonemap) {
        const tm = aetherCtrl.getTonemap();
        btnTonemap.textContent = tm === 0 ? "AgX" : "ACES";
        btnTonemap.classList.toggle("is-toggled", tm === 0);
      }
      if (btnBloom) {
        const gr = aetherCtrl.isGodRays();
        btnBloom.textContent = "God Rays";
        btnBloom.classList.toggle("is-toggled", gr);
        btnBloom.setAttribute("aria-pressed", String(gr));
      }
    } else {
      if (btnAa) {
        btnAa.textContent = aaMode === 2 ? "SMAA" : aaMode === 1 ? "FXAA" : "AA Off";
        btnAa.classList.toggle("is-toggled", aaMode !== 0);
        btnAa.setAttribute("aria-pressed", String(aaMode !== 0));
      }
      if (btnTonemap) {
        btnTonemap.textContent = tonemapMode === 1 ? "AgX" : "ACES";
        btnTonemap.classList.toggle("is-toggled", tonemapMode === 1);
      }
      if (btnBloom) {
        btnBloom.textContent = "Bloom";
        btnBloom.classList.toggle("is-toggled", bloomEnabled);
        btnBloom.setAttribute("aria-pressed", String(bloomEnabled));
      }
    }
  }

  function refreshView() {
    if (!wasm) return;
    const buf = wasm.memory.buffer;
    if (buf !== cachedBuffer || !imageData) {
      cachedBuffer = buf;
      const view = new Uint8ClampedArray(buf, fbPtr, WIDTH * HEIGHT * 4);
      imageData = new ImageData(view, WIDTH, HEIGHT);
    }
  }

  function isFullscreen() {
    return document.fullscreenElement === viewportFrame || document.webkitFullscreenElement === viewportFrame;
  }

  function toggleFullscreen() {
    if (!isFullscreen()) {
      const req = viewportFrame.requestFullscreen || viewportFrame.webkitRequestFullscreen;
      if (req) req.call(viewportFrame).catch(() => {});
    } else {
      const exit = document.exitFullscreen || document.webkitExitFullscreen;
      if (exit) exit.call(document).catch(() => {});
    }
  }

  function setButtonLabelWithKbd(btn, label, keyText) {
    btn.textContent = "";
    btn.appendChild(document.createTextNode(`${label} `));
    const kbd = document.createElement("kbd");
    kbd.textContent = keyText;
    btn.appendChild(kbd);
  }

  function syncButtonsUi() {
    const locked = document.pointerLockElement === canvas;
    const fs = isFullscreen();
    viewportFrame.classList.toggle("is-fs-locked", fs && locked);

    if (currentDemo === 7) {
      btnPlay.textContent = "Focus Solaris 3D";
    } else if (currentDemo === 6) {
      btnPlay.textContent = svg3dCtrl && svg3dCtrl.isShowcaseActive() ? "Stop Showcase (O)" : "Macro Showcase (O)";
    } else if (currentDemo === 5) {
      btnPlay.textContent = aetherCtrl && aetherCtrl.isFlythrough() ? "Stop Flythrough (O)" : "Flythrough (O)";
    } else if (currentDemo === 0) {
      btnPlay.textContent = "Play & Lock Mouse";
    } else if (currentDemo === 1) {
      btnPlay.textContent = "Focus Game";
    } else if (currentDemo === 2) {
      btnPlay.textContent = "Focus Viewport";
    } else if (currentDemo === 3) {
      btnPlay.textContent = "Orbit Dive (O)";
    } else {
      btnPlay.textContent = "Splash Pulse (Space)";
    }

    setButtonLabelWithKbd(btnAudio, audioEnabled ? "Audio: On" : "Audio: Off", "M");
    btnAudio.classList.toggle("is-toggled", audioEnabled);
    btnAudio.setAttribute("aria-pressed", String(audioEnabled));

    setButtonLabelWithKbd(btnFullscreen, fs ? "Exit Fullscreen" : "Fullscreen", "F11");
    btnFullscreen.classList.toggle("is-toggled", fs);
    btnFullscreen.setAttribute("aria-pressed", String(fs));
    syncPostFxButtonsForDemo();

    if (currentDemo === 7) {
      if (svg3dGameErr) {
        statusPill.textContent = `Solaris 3D error: ${svg3dGameErr}`;
        statusPill.classList.add("is-error");
      } else if (!wasm || !svg3dGameCtrl || !svg3dGameCtrl.isReady()) {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "Booting Pure-Blood WASM32 Solaris 3D...";
      } else {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "SOLARIS 3D (100% Pure Blood WASM32 · 0 Tris) — WASD fly, Mouse+LMB fire, RMB Nova, Shift dash, V Dot|Tri, C cam";
      }
      return;
    }

    if (currentDemo === 6) {
      if (svg3dErr) {
        statusPill.textContent = `SVG-3D error: ${svg3dErr}`;
        statusPill.classList.add("is-error");
      } else if (!svg3dReady) {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "Initializing SVG-3D B-Spline 3D texture...";
      } else if (svg3dCtrl) {
        statusPill.classList.remove("is-error");
        const vi = svg3dCtrl.getVolumeInfo();
        const label = vi ? vi.label : "SVG-3D";
        statusPill.textContent = `${label} — Drag/wheel zoom, M mat, C compare, X slice, O orbit, drop .obj`;
      }
      return;
    }

    if (currentDemo === 5) {
      if (aetherErr) {
        statusPill.textContent = `Aether AAA error: ${aetherErr}`;
        statusPill.classList.add("is-error");
      } else if (!aetherReady) {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "Compiling Aether AAA shaders...";
      } else if (aetherCtrl) {
        statusPill.classList.remove("is-error");
        const sc = aetherCtrl.getSceneName();
        const preset = aetherCtrl.getPresetName();
        statusPill.textContent = `${sc} (${preset}) — 1-5/N world, O flythrough, T sun, Q preset`;
      }
      return;
    }

    if (!wasm) return;
    statusPill.classList.remove("is-error");
    if (fs && !locked) {
      statusPill.textContent = "Click canvas to lock mouse (Esc to exit, R to restart)";
    } else if (locked) {
      statusPill.textContent = "Pointer locked (Esc to release)";
    } else if (currentDemo === 3) {
      const sc = motePtr ? MOTE_SCENES[wasm.vl_mote_stat(motePtr, 3) % MOTE_SCENES.length] : "Aether Caldera";
      const spTxt = lastTris >= 10000 ? `${Math.round(lastTris / 1000)}K` : String(lastTris);
      statusPill.textContent = `${sc} (${spTxt} splats) — N scene, O arch dive, T sun, 1-5 jump`;
    } else if (currentDemo === 4) {
      const sc = btPtr ? BT_SCENES[wasm.vl_bloodtide_stat(btPtr, 0) % 3] : "Canyon Waterfall";
      statusPill.textContent = `${sc} (256x256 SWE) — Drag water for wakes, Space splash, N scene, 1-3 jump`;
    } else if (currentDemo === 2) {
      statusPill.textContent = "Drag canvas or use WASD to orbit";
    } else if (currentDemo === 0) {
      statusPill.textContent = "Click canvas to lock mouse and play";
    } else {
      statusPill.textContent = "Use A/D and Space to play";
    }
  }

  function selectDemo(demoId) {
    currentDemo = demoId;
    bhopPitchStep = 0;
    dragging = false;
    for (const btn of tabButtons) {
      const active = Number(btn.dataset.demo) === demoId;
      btn.classList.toggle("is-active", active);
      btn.setAttribute("aria-selected", String(active));
    }
    renderControlsLegend(demoId);

    const isSvg3dGame = demoId === 7;
    const isSvg3d = demoId === 6;
    const isAether = demoId === 5;
    if (canvas) canvas.style.display = (isAether || isSvg3d || isSvg3dGame) ? "none" : "block";
    if (aetherCtrl) aetherCtrl.setVisible(isAether);
    if (svg3dCtrl) svg3dCtrl.setVisible(isSvg3d);
    if (svg3dGameCtrl) svg3dGameCtrl.setVisible(isSvg3dGame);
    if (isSvg3dGame) {
      errorOverlay.hidden = true;
      ensureSvg3dGame();
      syncButtonsUi();
      return;
    }
    if (isSvg3d) {
      errorOverlay.hidden = true;
      if (!svg3dCtrl || (!svg3dReady && !svg3dInitPromise)) {
        ensureSvg3d();
      } else {
        updateBackendUi("WebGL2", "WebGL2 R16F TEXTURE_3D — 8-Tap C\u00b2 Tricubic B-Spline", false);
      }
      syncButtonsUi();
      return;
    }
    if (isAether) {
      errorOverlay.hidden = true;
      if (!aetherCtrl || (!aetherReady && !aetherInitPromise)) {
        ensureAether();
      } else if (aetherCtrl.getBackend()) {
        const b = aetherCtrl.getBackend();
        updateBackendUi(b.shortLabel, `${b.label} — ${b.adapterName} [${b.features}]`, false);
      }
      syncButtonsUi();
      return;
    }

    if (wasm) {
      if (!wasmBackendInitDone) {
        wasmBackendInitDone = true;
        initBackend(preferredBackend || "auto").then(() => {
          if (currentDemo !== 5 && currentDemo !== 6 && currentDemo !== 7) {
            wasm.vl_init(statePtr, currentDemo, WIDTH, HEIGHT);
            hasPrevVp = false;
            syncButtonsUi();
          } else {
            canvas.style.display = "none";
          }
        });
        return;
      }
      if (gpuBackend) {
        updateBackendUi(gpuBackend.shortLabel, `${gpuBackend.label} — ${gpuBackend.adapterName} [${gpuBackend.features}]`, false);
      } else if (activeBackendKind === "cpu") {
        updateBackendUi("CPU", "CPU Software — 2D Canvas Pixel Buffer", true);
      }
      wasm.vl_init(statePtr, demoId, WIDTH, HEIGHT);
      hasPrevVp = false;
      syncButtonsUi();
    } else {
      statusPill.textContent = "Loading WASM bundle...";
    }
  }

  function collectInputs() {
    let forward = 0;
    let right = 0;
    if (keys.has("KeyW") || keys.has("ArrowUp")) forward += 1;
    if (keys.has("KeyS") || keys.has("ArrowDown")) forward -= 1;
    if (keys.has("KeyD") || (currentDemo !== 0 && keys.has("ArrowRight"))) right += 1;
    if (keys.has("KeyA") || (currentDemo !== 0 && keys.has("ArrowLeft"))) right -= 1;

    let btn = pulseButtons;
    pulseButtons = 0;
    if (keys.has("Space")) btn |= BTN_JUMP;
    if ((mouseButtons & 1) !== 0 || keys.has("KeyF")) btn |= BTN_FIRE;
    if (keys.has("ShiftLeft") || keys.has("ShiftRight") || keys.has("KeyC")) btn |= BTN_SLAM | BTN_DASH;
    if ((mouseButtons & 2) !== 0 || keys.has("KeyG")) btn |= BTN_GRAV_FLIP;
    if (keys.has("KeyQ") || (currentDemo === 0 && keys.has("ArrowLeft"))) btn |= BTN_TURN_L;
    if (keys.has("KeyE") || (currentDemo === 0 && keys.has("ArrowRight"))) btn |= BTN_TURN_R;

    const dx = mouseDx;
    const dy = mouseDy;
    mouseDx = 0;
    mouseDy = 0;
    return { forward, right, dx, dy, btn };
  }

  function frame(ts) {
    if (!lastTs) lastTs = ts;
    const dtMs = Math.min(50, Math.max(1, ts - lastTs));
    lastTs = ts;

    if (currentDemo === 7) {
      if (wasm && svg3dGameCtrl && svg3dGameCtrl.isReady()) {
        const inp = collectInputs();
        const rect = viewportFrame.getBoundingClientRect();
        const stats = svg3dGameCtrl.stepAndRender(dtMs, inp.forward, inp.right, inp.btn, rect, playSfx);
        if (stats) {
          fpsFrames++;
          fpsAccum += dtMs;
          if (fpsAccum >= 250) {
            statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
            statTris.textContent = "0";
            statUps.textContent = `W${stats.wave}`;
            statScore.textContent = String(stats.score);
            const dTxt = stats.dotsDrawn >= 1e6 ? `${(stats.dotsDrawn / 1e6).toFixed(2)}M` : `${Math.round(stats.dotsDrawn / 1000)}K`;
            adapterDrawsEl.textContent = `${stats.cw}x${stats.ch}  Pure Blood WASM32 · ${dTxt} Nano-Dots (S\u2264${stats.maxS}) → 0 tris`;
            fpsFrames = 0;
            fpsAccum = 0;
          }
        }
      }
      rafId = requestAnimationFrame(frame);
      return;
    }

    if (currentDemo === 6) {
      if (svg3dCtrl && svg3dReady) {
        const dx = mouseDx;
        const dy = mouseDy;
        mouseDx = 0;
        mouseDy = 0;
        pulseButtons = 0;
        const rect = viewportFrame.getBoundingClientRect();
        const stats = svg3dCtrl.stepAndRender(dtMs, dx, dy, rect);
        if (stats) {
          fpsFrames++;
          fpsAccum += dtMs;
          if (fpsAccum >= 250) {
            statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
            statTris.textContent = "0";
            statUps.textContent = `${stats.zoom.toFixed(1)}x`;
            statScore.textContent = svg3dCtrl.getMaterialShort();
            statWasm.textContent = stats.isProcedural
              ? `Proc ${stats.res}\u00b3`
              : `${(stats.byteLength / (1024 * 1024)).toFixed(1)} MB (.v3d)`;
            const srcTxt = stats.srcTris > 0
              ? `Src ${stats.srcTris.toLocaleString()} tris`
              : `${stats.res}\u00b3 B-Spline`;
            adapterDrawsEl.textContent = `${stats.cw}x${stats.ch}  ${srcTxt} \u2192 0 tris  ${stats.compareName}`;
            fpsFrames = 0;
            fpsAccum = 0;
          }
        }
      }
      rafId = requestAnimationFrame(frame);
      return;
    }

    if (currentDemo === 5) {
      if (aetherCtrl && aetherReady) {
        let forward = 0;
        let rightMove = 0;
        let upMove = 0;
        let turnInput = 0;
        if (keys.has("KeyW") || keys.has("ArrowUp")) forward += 1;
        if (keys.has("KeyS") || keys.has("ArrowDown")) forward -= 1;
        if (keys.has("KeyD")) rightMove += 1;
        if (keys.has("KeyA")) rightMove -= 1;
        if (keys.has("Space")) upMove += 1;
        if (keys.has("ShiftLeft") || keys.has("ShiftRight") || keys.has("KeyC")) upMove -= 1;
        if (keys.has("ArrowRight")) turnInput += 1;
        if (keys.has("ArrowLeft")) turnInput -= 1;
        const dx = mouseDx;
        const dy = mouseDy;
        mouseDx = 0;
        mouseDy = 0;
        pulseButtons = 0;

        const rect = viewportFrame.getBoundingClientRect();
        const stats = aetherCtrl.stepAndRender(dtMs, forward, rightMove, upMove, dx, dy, turnInput, rect);
        if (stats) {
          fpsFrames++;
          fpsAccum += dtMs;
          if (fpsAccum >= 250) {
            statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
            statTris.textContent = "0";
            statUps.textContent = String(stats.sceneId + 1);
            statScore.textContent = stats.presetName;
            const gpuTxt = stats.gpuMs > 0.01 ? `GPU ${stats.gpuMs.toFixed(2)}ms` : stats.backendKind.toUpperCase();
            adapterDrawsEl.textContent = `${stats.iw}x${stats.ih}  ${gpuTxt}  CPU ${stats.cpuMs.toFixed(2)}ms  ${stats.sceneName}`;
            fpsFrames = 0;
            fpsAccum = 0;
          }
        }
      }
      rafId = requestAnimationFrame(frame);
      return;
    }

    if (!wasm) {
      rafId = requestAnimationFrame(frame);
      return;
    }
    const { forward, right, dx, dy, btn } = collectInputs();

    if (currentDemo === 3 && motePtr) {
      syncCanvasSize();
      const targetSz = gpuBackend && gpuBackend.getMoteSize
        ? gpuBackend.getMoteSize(canvas.width, canvas.height)
        : { width: WIDTH, height: HEIGHT };
      const frameIdx = wasm.vl_mote_step(motePtr, dtMs, forward, right, dx, dy, btn, targetSz.width, targetSz.height);
      const splatCount = wasm.vl_mote_stat(motePtr, 0);
      const pageCount = wasm.vl_mote_stat(motePtr, 1);
      const hullCount = wasm.vl_mote_stat(motePtr, 2);
      const sceneKind = wasm.vl_mote_stat(motePtr, 3);
      const sceneVersion = wasm.vl_mote_stat(motePtr, 4);
      const chartRes = wasm.vl_mote_stat(motePtr, 14);
      if (gpuBackend && gpuBackend.renderMote && streamReader && (gpuBackend.kind === "webgpu" || gpuBackend.kind === "webgl2")) {
        const mf = streamReader.readMote(motePtr, {
          uniforms: moteOffsets.uniforms,
          pages: moteOffsets.pages,
          splats: moteOffsets.splats,
          hulls: moteOffsets.hulls,
          chartHeight: moteOffsets.chartHeight,
          chartAlbedo: moteOffsets.chartAlbedo,
          pageCount, splatCount, hullCount, chartRes, sceneKind, sceneVersion, frameIndex: frameIdx,
        });
        const stats = gpuBackend.renderMote(mf);
        lastTris = stats.tris;
        lastDraws = stats.draws;
      } else {
        wasm.vl_mote_render_cpu(motePtr, moteScratchPtr, fbPtr, WIDTH * HEIGHT, WIDTH, HEIGHT);
        if (cpuCtx) {
          refreshView();
          cpuCtx.putImageData(imageData, 0, 0);
          lastTris = splatCount;
          lastDraws = 1;
        }
      }
    } else if (currentDemo === 4 && btPtr && btScratchPtr) {
      syncCanvasSize();
      const targetSz = gpuBackend && gpuBackend.getBloodtideSize
        ? gpuBackend.getBloodtideSize(canvas.width, canvas.height)
        : { width: WIDTH, height: HEIGHT };
      wasm.vl_bloodtide_set_brush(btPtr, btBrushUvX, btBrushUvZ, btBrushActive ? 8.5 : 0.0, btBrushActive ? 1 : 0);
      const frameIdx = wasm.vl_bloodtide_step(btPtr, btScratchPtr, dtMs, forward, right, btOrbitDragging ? dx : 0, btOrbitDragging ? dy : 0, btn, targetSz.width, targetSz.height);
      const sceneKind = wasm.vl_bloodtide_stat(btPtr, 0);
      const sceneVersion = wasm.vl_bloodtide_stat(btPtr, 1);
      const buoyCount = wasm.vl_bloodtide_stat(btPtr, 3);
      const btFlags = wasm.vl_bloodtide_stat(btPtr, 4);
      const substeps = wasm.vl_bloodtide_stat(btPtr, 7);
      let renderedGpu = null;
      if (gpuBackend && gpuBackend.renderBloodtide && streamReader && (gpuBackend.kind === "webgpu" || gpuBackend.kind === "webgl2")) {
        const bf = streamReader.readBloodtide(btPtr, {
          uniforms: btOffsets.uniforms,
          camera: btOffsets.camera,
          buoys: btOffsets.buoys,
          sceneKind, sceneVersion, buoyCount, flags: btFlags, substeps, frameIndex: frameIdx,
        });
        renderedGpu = gpuBackend.renderBloodtide(bf);
      }
      if (renderedGpu) {
        lastTris = renderedGpu.tris;
        lastDraws = renderedGpu.draws;
      } else {
        if (activeBackendKind !== "cpu") {
          initBackend("cpu");
          rafId = requestAnimationFrame(frame);
          return;
        }
        wasm.vl_bloodtide_render_cpu(btPtr, btScratchPtr, fbPtr, WIDTH * HEIGHT, WIDTH, HEIGHT);
        if (cpuCtx) {
          refreshView();
          cpuCtx.putImageData(imageData, 0, 0);
          lastTris = 1600;
          lastDraws = 1;
        }
      }
    } else if (gpuBackend && streamReader) {
      syncCanvasSize();
      wasm.vl_tick_gpu(statePtr, streamPtr, dtMs, forward, right, dx, dy, btn);
      if (shadowPtr) wasm.vl_emit_shadow(statePtr, shadowPtr);
      if (csmPtr) wasm.vl_emit_csm(statePtr, csmPtr);
      if (instPtr) wasm.vl_emit_instances(statePtr, instPtr);
      if (terrainPtr) wasm.vl_emit_terrain_instances(statePtr, terrainPtr);
      if (uiRichPtr) wasm.vl_emit_ui_rich(statePtr, uiRichPtr, WIDTH, HEIGHT);
      if (ssaoPtr) wasm.vl_emit_ssao(statePtr, ssaoPtr, canvas.width, canvas.height, ssaoEnabled ? 1 : 0);
      if (postPtr) wasm.vl_emit_post(statePtr, postPtr, canvas.width, canvas.height, bloomEnabled ? 1 : 0, aaMode, tonemapMode);
      const gpuFrame = streamReader.read();
      if (mblurPtr && prevVpPtr) {
        const vpView = new Float32Array(wasm.memory.buffer, prevVpPtr, 16);
        if (!hasPrevVp) {
          vpView.set(gpuFrame.uniforms.subarray(0, 16));
          hasPrevVp = true;
        }
        wasm.vl_emit_motion_blur(statePtr, mblurPtr, prevVpPtr, canvas.width, canvas.height, mblurEnabled ? 1 : 0);
        // Save current view_proj for next frame's velocity reprojection.
        new Float32Array(wasm.memory.buffer, prevVpPtr, 16).set(gpuFrame.uniforms.subarray(0, 16));
      }
      gpuFrame.demoId = currentDemo;
      gpuFrame.msaaEnabled = msaaEnabled;
      gpuFrame.ssaoEnabled = ssaoEnabled;
      gpuFrame.mblurEnabled = mblurEnabled;
      gpuFrame.aaMode = aaMode;
      const stats = gpuBackend.render(gpuFrame);
      lastTris = stats.tris;
      lastDraws = stats.draws;
    } else if (cpuCtx) {
      wasm.vl_tick(statePtr, fbPtr, WIDTH * HEIGHT, dtMs, forward, right, dx, dy, btn);
      refreshView();
      cpuCtx.putImageData(imageData, 0, 0);
      lastTris = 0;
      lastDraws = 1;
    }

    let guard = 0;
    while (guard < 16) {
      const code = wasm.vl_pop_sfx(statePtr);
      if (code === 0) break;
      playSfx(code);
      guard++;
    }

    fpsFrames++;
    fpsAccum += dtMs;
    if (fpsAccum >= 250) {
      statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
      statTris.textContent = String(lastTris);
      statUps.textContent = String(wasm.vl_stat(statePtr, 3));
      statScore.textContent = String(wasm.vl_stat(statePtr, 0));
      adapterDrawsEl.textContent = activeBackendKind === "cpu"
        ? "640x360 software framebuffer"
        : `${canvas.width}x${canvas.height} | ${lastDraws} draws | ${lastTris} tris`;
      syncButtonsUi();
      fpsFrames = 0;
      fpsAccum = 0;
    }

    rafId = requestAnimationFrame(frame);
  }

  window.addEventListener("keydown", (ev) => {
    if (ev.ctrlKey || ev.metaKey || ev.altKey) return;

    const playing = document.pointerLockElement === canvas || document.activeElement === canvas || document.activeElement === document.body;
    if (playing && ["Space", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight"].includes(ev.code)) {
      ev.preventDefault();
    }
    if (ev.code === "F11") {
      ev.preventDefault();
      toggleFullscreen();
      return;
    }
    if (!playing && ev.code === "Space") return;

    ensureAudio();
    if (ev.code === "KeyR") {
      if (currentDemo === 7 && svg3dGameCtrl) {
        svg3dGameCtrl.restart();
        syncButtonsUi();
      } else if (currentDemo === 6 && svg3dCtrl) {
        svg3dCtrl.resetView();
        syncButtonsUi();
      } else if (currentDemo === 5 && aetherCtrl) {
        aetherCtrl.resetScene();
        syncButtonsUi();
      } else if (currentDemo === 3 && motePtr) {
        const sc = wasm.vl_mote_stat(motePtr, 3);
        wasm.vl_mote_init(motePtr, sc);
        syncButtonsUi();
      } else if (currentDemo === 4 && btPtr && btScratchPtr) {
        const sc = wasm.vl_bloodtide_stat(btPtr, 0);
        wasm.vl_bloodtide_init(btPtr, btScratchPtr, sc);
        syncButtonsUi();
      } else {
        pulseButtons |= BTN_RESTART;
      }
      return;
    }
    if (currentDemo === 7 && svg3dGameCtrl) {
      if (ev.code === "KeyV") { svg3dGameCtrl.cycleCompare(); syncButtonsUi(); return; }
      if (ev.code === "KeyC") { svg3dGameCtrl.cycleCamera(); syncButtonsUi(); return; }
      if (ev.code === "KeyM") { audioEnabled = !audioEnabled; syncButtonsUi(); return; }
      keys.add(ev.code);
      return;
    }
    if (currentDemo === 6 && svg3dCtrl) {
      if (ev.code === "KeyM") { svg3dCtrl.cycleMaterial(); syncButtonsUi(); return; }
      if (ev.code === "KeyC") { svg3dCtrl.cycleCompare(); syncButtonsUi(); return; }
      if (ev.code === "KeyX") { svg3dCtrl.toggleSlice(); syncButtonsUi(); return; }
      if (ev.code === "KeyZ") { svg3dCtrl.stepMacroZoom(); syncButtonsUi(); return; }
      if (ev.code === "KeyO") { svg3dCtrl.toggleShowcase(); syncButtonsUi(); return; }
      if (ev.code === "Equal" || ev.code === "NumpadAdd") { svg3dCtrl.adjustZoom(1.4); return; }
      if (ev.code === "Minus" || ev.code === "NumpadSubtract") { svg3dCtrl.adjustZoom(1.0 / 1.4); return; }
      if (ev.code === "Digit1") { svg3dCtrl.setMaterial(0); syncButtonsUi(); return; }
      if (ev.code === "Digit2") { svg3dCtrl.setMaterial(1); syncButtonsUi(); return; }
      if (ev.code === "Digit3") { svg3dCtrl.setMaterial(2); syncButtonsUi(); return; }
      if (ev.code === "Digit4") { svg3dCtrl.setMaterial(3); syncButtonsUi(); return; }
      if (ev.code === "Digit5") { svg3dCtrl.setMaterial(4); syncButtonsUi(); return; }
      return;
    }
    if (ev.code === "KeyM") {
      audioEnabled = !audioEnabled;
      syncButtonsUi();
      return;
    }
    if (currentDemo === 5 && aetherCtrl) {
      if (ev.code === "KeyN") { aetherCtrl.nextScene(); syncButtonsUi(); return; }
      if (ev.code === "KeyO") { aetherCtrl.toggleFlythrough(); syncButtonsUi(); return; }
      if (ev.code === "KeyT") { aetherCtrl.toggleSunAnim(); syncButtonsUi(); return; }
      if (ev.code === "KeyQ") { aetherCtrl.toggleQuality(); syncButtonsUi(); return; }
      if (ev.code === "Digit1") { aetherCtrl.setScene(0); syncButtonsUi(); return; }
      if (ev.code === "Digit2") { aetherCtrl.setScene(1); syncButtonsUi(); return; }
      if (ev.code === "Digit3") { aetherCtrl.setScene(2); syncButtonsUi(); return; }
      if (ev.code === "Digit4") { aetherCtrl.setScene(3); syncButtonsUi(); return; }
      if (ev.code === "Digit5") { aetherCtrl.setScene(4); syncButtonsUi(); return; }
      keys.add(ev.code);
      return;
    }
    if (currentDemo === 4 && btPtr && btScratchPtr) {
      if (ev.code === "Space") { wasm.vl_bloodtide_pulse(btPtr); return; }
      if (ev.code === "KeyN") { wasm.vl_bloodtide_switch_scene(btPtr, btScratchPtr); syncButtonsUi(); return; }
      if (ev.code === "KeyP") { wasm.vl_bloodtide_toggle_flag(btPtr, BT_FLAG_PAUSED); return; }
      if (ev.code === "KeyO") { wasm.vl_bloodtide_toggle_flag(btPtr, BT_FLAG_AUTO_ORBIT); return; }
      if (ev.code === "KeyC") { wasm.vl_bloodtide_toggle_flag(btPtr, BT_FLAG_CAUSTICS); return; }
      if (ev.code === "KeyF") { wasm.vl_bloodtide_toggle_flag(btPtr, BT_FLAG_FOAM); return; }
      if (ev.code === "KeyB") { wasm.vl_bloodtide_toggle_flag(btPtr, BT_FLAG_BUOYS); return; }
      if (ev.code === "KeyV") { wasm.vl_bloodtide_toggle_flag(btPtr, BT_FLAG_WATERFALL_ON); return; }
      if (ev.code === "Digit1") { wasm.vl_bloodtide_init(btPtr, btScratchPtr, 0); syncButtonsUi(); return; }
      if (ev.code === "Digit2") { wasm.vl_bloodtide_init(btPtr, btScratchPtr, 1); syncButtonsUi(); return; }
      if (ev.code === "Digit3") { wasm.vl_bloodtide_init(btPtr, btScratchPtr, 2); syncButtonsUi(); return; }
    }
    if (currentDemo === 3 && motePtr) {
      if (ev.code === "KeyN") { wasm.vl_mote_switch_scene(motePtr); syncButtonsUi(); return; }
      if (ev.code === "KeyO") { wasm.vl_mote_trigger_dive(motePtr); syncButtonsUi(); return; }
      if (ev.code === "KeyT") { wasm.vl_mote_toggle_sun(motePtr); syncButtonsUi(); return; }
      if (ev.code === "KeyG") { wasm.vl_mote_toggle_flag(motePtr, MOTE_FLAG_NO_CLOSING); syncButtonsUi(); return; }
      if (ev.code === "KeyF") { wasm.vl_mote_toggle_flag(motePtr, MOTE_FLAG_NO_FILTER); syncButtonsUi(); return; }
      if (ev.code === "KeyU") { wasm.vl_mote_toggle_flag(motePtr, MOTE_FLAG_TEMPORAL_AA); syncButtonsUi(); return; }
      if (ev.code === "KeyH") { wasm.vl_mote_toggle_flag(motePtr, MOTE_FLAG_MAGENTA_SKY); syncButtonsUi(); return; }
      if (ev.code === "KeyP") { wasm.vl_mote_toggle_flag(motePtr, MOTE_FLAG_SHOW_PAGES); syncButtonsUi(); return; }
      if (ev.code === "Digit1" && wasm.vl_mote_set_scene) { wasm.vl_mote_set_scene(motePtr, 0); syncButtonsUi(); return; }
      if (ev.code === "Digit2" && wasm.vl_mote_set_scene) { wasm.vl_mote_set_scene(motePtr, 1); syncButtonsUi(); return; }
      if (ev.code === "Digit3" && wasm.vl_mote_set_scene) { wasm.vl_mote_set_scene(motePtr, 2); syncButtonsUi(); return; }
      if (ev.code === "Digit4" && wasm.vl_mote_set_scene) { wasm.vl_mote_set_scene(motePtr, 3); syncButtonsUi(); return; }
      if (ev.code === "Digit5" && wasm.vl_mote_set_scene) { wasm.vl_mote_set_scene(motePtr, 4); syncButtonsUi(); return; }
    }
    if (ev.code === "KeyF" && currentDemo === 2) {
      pulseButtons |= BTN_ALT;
    }
    if (ev.code === "Digit1") selectDemo(0);
    if (ev.code === "Digit2") selectDemo(1);
    if (ev.code === "Digit3") selectDemo(2);
    if (ev.code === "Digit4") selectDemo(3);
    if (ev.code === "Digit5") selectDemo(4);
    keys.add(ev.code);
  });

  window.addEventListener("keyup", (ev) => {
    keys.delete(ev.code);
  });

  window.addEventListener("blur", () => {
    keys.clear();
    mouseButtons = 0;
    dragging = false;
    btBrushActive = false;
    btOrbitDragging = false;
  });

  viewportFrame.addEventListener("contextmenu", (ev) => ev.preventDefault());
  viewportFrame.addEventListener("mousedown", (ev) => {
    if (currentDemo === 7) {
      ensureAudio();
      if (ev.button === 0) mouseButtons |= 1;
      if (ev.button === 2) mouseButtons |= 2;
      if (svg3dGameCtrl) svg3dGameCtrl.getCanvas().focus();
    } else if (currentDemo === 6 && ev.button === 0) {
      dragging = true;
      if (svg3dCtrl) svg3dCtrl.getCanvas().focus();
    } else if (currentDemo === 5 && ev.button === 0) {
      dragging = true;
      if (aetherCtrl) aetherCtrl.getCanvas().focus();
    }
  });
  bindCanvasEvents(canvas);

  window.addEventListener("mouseup", (ev) => {
    if (ev.button === 0) mouseButtons &= ~1;
    if (ev.button === 2) mouseButtons &= ~2;
    dragging = false;
    btBrushActive = false;
    btOrbitDragging = false;
  });

  window.addEventListener("mousemove", (ev) => {
    if (currentDemo === 4 && btBrushActive) {
      const hit = pickBloodtideWaterUv(ev.clientX, ev.clientY);
      if (hit) {
        btBrushUvX = hit.u;
        btBrushUvZ = hit.v;
      }
    }
    if (document.pointerLockElement === canvas || dragging) {
      if (Math.abs(ev.movementX) > 120 || Math.abs(ev.movementY) > 120) return;
      mouseDx += ev.movementX;
      mouseDy += ev.movementY;
    }
  });

  document.addEventListener("pointerlockchange", syncButtonsUi);
  document.addEventListener("fullscreenchange", () => {
    syncCanvasSize();
    syncButtonsUi();
  });
  document.addEventListener("webkitfullscreenchange", () => {
    syncCanvasSize();
    syncButtonsUi();
  });

  if (typeof ResizeObserver === "function") {
    new ResizeObserver(() => syncCanvasSize()).observe(viewportFrame);
  }

  for (const btn of tabButtons) {
    btn.addEventListener("click", () => {
      ensureAudio();
      selectDemo(Number(btn.dataset.demo));
    });
  }

  for (const btn of backendButtons) {
    btn.addEventListener("click", () => {
      const mode = btn.dataset.backend;
      if (!mode) return;
      preferredBackend = mode;
      if (currentDemo === 5) {
        ensureAether(mode);
        syncButtonsUi();
      } else {
        initBackend(mode);
      }
    });
  }

  btnPlay.addEventListener("click", () => {
    ensureAudio();
    if (currentDemo === 7 && svg3dGameCtrl) {
      svg3dGameCtrl.getCanvas().focus();
      syncButtonsUi();
      return;
    }
    if (currentDemo === 6 && svg3dCtrl) {
      svg3dCtrl.toggleShowcase();
      svg3dCtrl.getCanvas().focus();
      syncButtonsUi();
      return;
    }
    if (currentDemo === 5 && aetherCtrl) {
      aetherCtrl.toggleFlythrough();
      aetherCtrl.getCanvas().focus();
      syncButtonsUi();
      return;
    }
    canvas.focus();
    if (currentDemo === 3 && motePtr) {
      wasm.vl_mote_trigger_dive(motePtr);
      syncButtonsUi();
    } else if (currentDemo === 4 && btPtr) {
      wasm.vl_bloodtide_pulse(btPtr);
      syncButtonsUi();
    } else if (currentDemo === 0 && canvas.requestPointerLock) {
      canvas.requestPointerLock();
    }
  });

  btnAudio.addEventListener("click", () => {
    audioEnabled = !audioEnabled;
    if (audioEnabled) ensureAudio();
    syncButtonsUi();
  });

  btnRestart.addEventListener("click", () => {
    ensureAudio();
    if (currentDemo === 7 && svg3dGameCtrl) {
      svg3dGameCtrl.restart();
      syncButtonsUi();
      return;
    }
    if (currentDemo === 6 && svg3dCtrl) {
      svg3dCtrl.resetView();
      syncButtonsUi();
      return;
    }
    if (currentDemo === 5 && aetherCtrl) {
      aetherCtrl.resetScene();
      syncButtonsUi();
      return;
    }
    pulseButtons |= BTN_RESTART;
  });

  btnFullscreen.addEventListener("click", () => {
    toggleFullscreen();
  });

  if (btnExitFs) {
    btnExitFs.addEventListener("click", (ev) => {
      ev.stopPropagation();
      if (isFullscreen()) toggleFullscreen();
    });
  }

  if (btnMsaa) {
    btnMsaa.addEventListener("click", () => {
      msaaEnabled = !msaaEnabled;
      btnMsaa.classList.toggle("is-toggled", msaaEnabled);
      btnMsaa.setAttribute("aria-pressed", String(msaaEnabled));
    });
  }
  if (btnSsao) {
    btnSsao.addEventListener("click", () => {
      ssaoEnabled = !ssaoEnabled;
      btnSsao.classList.toggle("is-toggled", ssaoEnabled);
      btnSsao.setAttribute("aria-pressed", String(ssaoEnabled));
    });
  }
  if (btnMblur) {
    btnMblur.addEventListener("click", () => {
      mblurEnabled = !mblurEnabled;
      btnMblur.classList.toggle("is-toggled", mblurEnabled);
      btnMblur.setAttribute("aria-pressed", String(mblurEnabled));
    });
  }
  if (btnBloom) {
    btnBloom.addEventListener("click", () => {
      if (currentDemo === 6 && svg3dCtrl) {
        svg3dCtrl.toggleSlice();
        syncPostFxButtonsForDemo();
        return;
      }
      if (currentDemo === 5 && aetherCtrl) {
        aetherCtrl.setGodRays(!aetherCtrl.isGodRays());
        syncPostFxButtonsForDemo();
        return;
      }
      bloomEnabled = !bloomEnabled;
      btnBloom.classList.toggle("is-toggled", bloomEnabled);
      btnBloom.setAttribute("aria-pressed", String(bloomEnabled));
    });
  }
  if (btnAa) {
    btnAa.addEventListener("click", () => {
      if (currentDemo === 7 && svg3dGameCtrl) {
        svg3dGameCtrl.cycleCompare();
        syncPostFxButtonsForDemo();
        return;
      }
      if (currentDemo === 6 && svg3dCtrl) {
        svg3dCtrl.cycleCompare();
        syncPostFxButtonsForDemo();
        return;
      }
      if (currentDemo === 5 && aetherCtrl) {
        aetherCtrl.toggleTaa();
        syncPostFxButtonsForDemo();
        return;
      }
      aaMode = aaMode === 2 ? 1 : aaMode === 1 ? 0 : 2;
      btnAa.textContent = aaMode === 2 ? "SMAA" : aaMode === 1 ? "FXAA" : "AA Off";
      btnAa.classList.toggle("is-toggled", aaMode !== 0);
      btnAa.setAttribute("aria-pressed", String(aaMode !== 0));
    });
  }
  if (btnTonemap) {
    btnTonemap.addEventListener("click", () => {
      if (currentDemo === 7 && svg3dGameCtrl) {
        svg3dGameCtrl.cycleCamera();
        syncPostFxButtonsForDemo();
        return;
      }
      if (currentDemo === 6 && svg3dCtrl) {
        svg3dCtrl.cycleMaterial();
        syncPostFxButtonsForDemo();
        return;
      }
      if (currentDemo === 5 && aetherCtrl) {
        aetherCtrl.setTonemap(aetherCtrl.getTonemap() === 0 ? 1 : 0);
        syncPostFxButtonsForDemo();
        return;
      }
      tonemapMode = tonemapMode === 0 ? 1 : 0;
      btnTonemap.textContent = tonemapMode === 1 ? "AgX" : "ACES";
      btnTonemap.classList.toggle("is-toggled", tonemapMode === 1);
    });
  }

  if (btnRetry) {
    btnRetry.addEventListener("click", () => {
      boot();
    });
  }

  async function boot() {
    if (rafId) {
      cancelAnimationFrame(rafId);
      rafId = 0;
    }
    renderControlsLegend(currentDemo);
    errorOverlay.hidden = true;
    statusPill.classList.remove("is-error");
    statusPill.textContent = "Loading WASM bundle...";

    const webgpuBtn = backendButtons.find((b) => b.dataset.backend === "webgpu");
    if (webgpuBtn && !(window.VogelleicheGpu && window.VogelleicheGpu.hasWebGpu())) {
      webgpuBtn.disabled = true;
      webgpuBtn.title = "WebGPU (navigator.gpu) is not available in this browser";
    }

    const params = new URLSearchParams(window.location.search);
    const reqBackend = params.get("backend");
    const reqDemo = params.get("demo");
    if (reqDemo !== null) {
      const d = Number(reqDemo);
      if (d >= 0 && d <= 7) currentDemo = d;
    }
    if (reqBackend) preferredBackend = reqBackend;

    // Launch SVG-3D or Aether AAA immediately with zero WASM stall!
    if (currentDemo === 6) {
      statWasm.textContent = "0 KB (GPU)";
      selectDemo(6);
      ensureSvg3d();
      rafId = requestAnimationFrame(frame);
    } else if (currentDemo === 5) {
      statWasm.textContent = "0 KB (GPU)";
      selectDemo(5);
      ensureAether(preferredBackend === "cpu" ? "auto" : preferredBackend);
      rafId = requestAnimationFrame(frame);
    }

    try {
      const resp = await fetch(WASM_URL);
      if (!resp.ok) throw new Error(`HTTP ${resp.status} loading ${WASM_URL}`);
      const bytes = await resp.arrayBuffer();
      statWasm.textContent = `${(bytes.byteLength / 1024).toFixed(1)} KB`;
      const { instance } = await WebAssembly.instantiate(bytes, {});
      wasm = instance.exports;
      if (typeof wasm.__wasm_call_ctors === "function") {
        wasm.__wasm_call_ctors();
      }
      const stateSize = wasm.vl_state_size() >>> 0;
      const streamSize = wasm.vl_gpu_stream_size() >>> 0;
      const shadowSize = wasm.vl_gpu_shadow_size() >>> 0;
      const csmSize = wasm.vl_gpu_csm_size() >>> 0;
      const ssaoSize = wasm.vl_gpu_ssao_size() >>> 0;
      const mblurSize = wasm.vl_gpu_motion_blur_size() >>> 0;
      const atlasSize = wasm.vl_gpu_atlas_size() >>> 0;
      const atlasR2Size = wasm.vl_gpu_atlas_r2_size() >>> 0;
      const postSize = wasm.vl_gpu_post_size() >>> 0;
      const instSize = wasm.vl_gpu_instances_size() >>> 0;
      const uiRichSize = wasm.vl_gpu_ui_rich_size() >>> 0;
      const fontSize = wasm.vl_gpu_font_atlas_size() >>> 0;
      const fontSdfSize = wasm.vl_gpu_font_sdf_size() >>> 0;
      const moteSize = wasm.vl_mote_state_size() >>> 0;
      const moteScratchSize = wasm.vl_mote_cpu_scratch_size() >>> 0;
      const btSize = wasm.vl_bloodtide_state_size() >>> 0;
      const btScratchSize = wasm.vl_bloodtide_cpu_scratch_size() >>> 0;
      statePtr = wasm.blood_alloc(stateSize, 16) >>> 0;
      fbPtr = wasm.blood_alloc(WIDTH * HEIGHT * 4, 16) >>> 0;
      streamPtr = wasm.blood_alloc(streamSize, 16) >>> 0;
      shadowPtr = wasm.blood_alloc(shadowSize, 16) >>> 0;
      csmPtr = wasm.blood_alloc(csmSize, 16) >>> 0;
      ssaoPtr = wasm.blood_alloc(ssaoSize, 16) >>> 0;
      mblurPtr = wasm.blood_alloc(mblurSize, 16) >>> 0;
      prevVpPtr = wasm.blood_alloc(64, 16) >>> 0;
      atlasPtr = wasm.blood_alloc(atlasSize, 16) >>> 0;
      atlasR2Ptr = wasm.blood_alloc(atlasR2Size, 16) >>> 0;
      postPtr = wasm.blood_alloc(postSize, 16) >>> 0;
      instPtr = wasm.blood_alloc(instSize, 16) >>> 0;
      terrainPtr = wasm.blood_alloc(instSize, 16) >>> 0;
      uiRichPtr = wasm.blood_alloc(uiRichSize, 16) >>> 0;
      fontPtr = wasm.blood_alloc(fontSize, 16) >>> 0;
      fontSdfPtr = wasm.blood_alloc(fontSdfSize, 16) >>> 0;
      motePtr = wasm.blood_alloc(moteSize, 16) >>> 0;
      moteScratchPtr = wasm.blood_alloc(moteScratchSize, 16) >>> 0;
      btPtr = wasm.blood_alloc(btSize, 16) >>> 0;
      btScratchPtr = wasm.blood_alloc(btScratchSize, 16) >>> 0;
      wasm.vl_gpu_generate_atlas(atlasPtr);
      wasm.vl_gpu_generate_atlas_r2(atlasR2Ptr);
      wasm.vl_gpu_generate_font_atlas(fontPtr);
      wasm.vl_gpu_generate_font_sdf(fontSdfPtr);
      wasm.vl_mote_init(motePtr, 0);
      moteOffsets = {
        uniforms: wasm.vl_mote_stat(motePtr, 8) >>> 0,
        pages: wasm.vl_mote_stat(motePtr, 9) >>> 0,
        splats: wasm.vl_mote_stat(motePtr, 10) >>> 0,
        hulls: wasm.vl_mote_stat(motePtr, 11) >>> 0,
        chartHeight: wasm.vl_mote_stat(motePtr, 12) >>> 0,
        chartAlbedo: wasm.vl_mote_stat(motePtr, 13) >>> 0,
      };
      wasm.vl_bloodtide_init(btPtr, btScratchPtr, 0);
      btOffsets = {
        uniforms: wasm.vl_bloodtide_stat(btPtr, 8) >>> 0,
        camera: wasm.vl_bloodtide_stat(btPtr, 9) >>> 0,
        buoys: wasm.vl_bloodtide_stat(btPtr, 10) >>> 0,
      };
      streamReader = window.VogelleicheGpu.createStreamReader(wasm.memory, {
        streamPtr, shadowPtr, csmPtr, ssaoPtr, mblurPtr,
        atlasPtr, atlasR2Ptr, postPtr, instPtr, terrainPtr, uiRichPtr, fontPtr, fontSdfPtr,
      });
      cachedBuffer = null;
      imageData = null;
      lastTs = 0;

      if (currentDemo === 7) {
        selectDemo(7);
      } else if (currentDemo !== 5 && currentDemo !== 6) {
        wasmBackendInitDone = true;
        await initBackend(preferredBackend || "auto");
        selectDemo(currentDemo);
      }
      if (!rafId) rafId = requestAnimationFrame(frame);
    } catch (err) {
      if (currentDemo !== 5 && currentDemo !== 6) {
        statusPill.textContent = "WASM failed to load";
        statusPill.classList.add("is-error");
        errorDetail.textContent = err.message;
        errorOverlay.hidden = false;
      }
    }
  }

  boot();
})();
