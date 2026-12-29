(() => {
  "use strict";

  const WASM_URL = "dist/vogelleiche_demos.wasm?v=solaris3";

  const BTN_JUMP = 1;
  const BTN_FIRE = 2;
  const BTN_SLAM = 4;
  const BTN_GRAV_FLIP = 8;
  const BTN_DASH = 16;
  const BTN_RESTART = 32;
  const BTN_TURN_L = 256;
  const BTN_TURN_R = 512;

  const CONTROLS_BY_DEMO = {
    7: [
      ["WASD / Arrows", "Omnidirectional 3D hover-thrust & banking roll"],
      ["Mouse + LMB / Space", "3D Aim & Rapid Twin-Plasma Blasters"],
      ["RMB / G", "Solaris Rail-Nova piercing 5-bolt spread"],
      ["Shift", "Invulnerable Phase-Dash burst"],
      ["V / C", "Toggle Split Dot|Tri proof / Camera (Chase · Macro · High)"],
      ["R / M / F11", "Restart sortie / Audio / Fullscreen (100% Pure Blood WASM32)"],
    ],
    6: [
      ["Drag / Wheel", "Orbit sculpture & macro zoom (1x-80x onto bevels)"],
      ["M / 1-5", "Material: Gold / Marble / Titanium / Porcelain / Zebra C2"],
      ["C", "Compare: Split Dot|Tri / Nano-Dot / Raw Tris (Shift+move)"],
      ["X / Z", "Cross-section slicer / Step macro zoom"],
      ["O", "Cinematic macro-zoom turntable showcase"],
      ["Drop .obj / .v3p", "Convert ANY Blender .obj live into Cubic Bezier Nano-Dots"],
    ],
    5: [
      ["WASD + Drag", "Fly camera (Space up, Shift down, Arrows turn)"],
      ["1-5 / N", "World: Caldera / Matterhorn / Canyon / Archipelago / Fjord"],
      ["O", "10s cinematic flythrough"],
      ["T", "Animate sun time-of-day arc"],
      ["Q", "Preset: AAA-Ultra / 1K-Fast"],
      ["R / F11", "Reset hero shot or toggle fullscreen"],
    ],
  };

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
  const btnBloom = document.getElementById("btn-bloom");
  const btnAa = document.getElementById("btn-aa");
  const btnTonemap = document.getElementById("btn-tonemap");
  const tabButtons = Array.from(document.querySelectorAll(".tab-btn"));

  let wasm = null;
  let wasmBytes = 0;
  let currentDemo = 7;
  let svg3dGameCtrl = null;
  let svg3dGameErr = "";
  let svg3dCtrl = null;
  let svg3dReady = false;
  let svg3dInitPromise = null;
  let svg3dErr = "";
  let aetherCtrl = null;
  let aetherReady = false;
  let aetherInitPromise = null;
  let aetherErr = "";

  let audioEnabled = true;
  let audioCtx = null;
  let dragging = false;
  let rafId = 0;
  const keys = new Set();
  let mouseButtons = 0;
  let mouseDx = 0;
  let mouseDy = 0;
  let pulseButtons = 0;

  let lastTs = 0;
  let fpsFrames = 0;
  let fpsAccum = 0;

  // Minimal Web Audio synth for Pure-Blood SFX event codes
  function ensureAudio() {
    if (!audioEnabled) return null;
    if (!audioCtx) {
      const AC = window.AudioContext || window.webkitAudioContext;
      if (AC) audioCtx = new AC();
    }
    if (audioCtx && audioCtx.state === "suspended") audioCtx.resume().catch(() => {});
    return audioCtx;
  }

  function playTone(type, f0, f1, dur, gainPeak) {
    const ctx = ensureAudio();
    if (!ctx) return;
    const now = ctx.currentTime;
    const osc = ctx.createOscillator();
    const g = ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(f0, now);
    osc.frequency.exponentialRampToValueAtTime(Math.max(20, f1), now + dur);
    g.gain.setValueAtTime(gainPeak, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + dur);
    osc.connect(g);
    g.connect(ctx.destination);
    osc.start(now);
    osc.stop(now + dur + 0.01);
  }

  function playSfx(code) {
    if (!audioEnabled || code === 0) return;
    switch (code) {
      case 1: playTone("sawtooth", 180, 48, 0.20, 0.14); break;
      case 2: playTone("triangle", 860, 260, 0.075, 0.08); break;
      case 3: playTone("square", 320, 140, 0.055, 0.07); break;
      case 4: playTone("sawtooth", 260, 55, 0.22, 0.13); playTone("sine", 540, 120, 0.18, 0.08); break;
      case 9: playTone("sine", 240, 920, 0.14, 0.10); break;
      case 10: playTone("triangle", 440, 880, 0.28, 0.11); break;
      case 11: playTone("sawtooth", 130, 52, 0.24, 0.16); break;
      case 12: playTone("sine", 620, 1240, 0.11, 0.09); break;
      default: break;
    }
  }

  function updateBackendUi(badge, adapterText) {
    if (statBackend) statBackend.textContent = badge;
    if (adapterNameEl) adapterNameEl.textContent = adapterText;
  }

  function renderControlsLegend(demoId) {
    const items = CONTROLS_BY_DEMO[demoId] || CONTROLS_BY_DEMO[7];
    controlsBar.textContent = "";
    for (const [k, desc] of items) {
      const chip = document.createElement("div");
      chip.className = "ctrl-chip";
      const kbd = document.createElement("kbd");
      kbd.textContent = k;
      const span = document.createElement("span");
      span.textContent = desc;
      chip.appendChild(kbd);
      chip.appendChild(span);
      controlsBar.appendChild(chip);
    }
  }

  function setButtonLabelWithKbd(btn, label, keyText) {
    btn.textContent = "";
    btn.appendChild(document.createTextNode(`${label} `));
    const kbd = document.createElement("kbd");
    kbd.textContent = keyText;
    btn.appendChild(kbd);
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

  function ensureSvg3dGame() {
    if (!window.VogelleicheSvg3dGame) {
      svg3dGameErr = "svg3d_game_gpu.js missing";
      return;
    }
    if (!svg3dGameCtrl) svg3dGameCtrl = window.VogelleicheSvg3dGame.createController(viewportFrame);
    const active = currentDemo === 7;
    svg3dGameCtrl.setVisible(active);
    if (active && svg3dCtrl) svg3dCtrl.setVisible(false);
    if (active && aetherCtrl) aetherCtrl.setVisible(false);
    if (wasm && !svg3dGameCtrl.isReady()) {
      try {
        svg3dGameCtrl.init(wasm);
        svg3dGameErr = "";
      } catch (err) {
        svg3dGameErr = err.message;
      }
    }
    if (active && svg3dGameCtrl.isReady()) {
      updateBackendUi("WebGL2", "Pure-Blood WASM32 + WebGL2 Nano-Dot Engine [0 Tris · FXAA 3.11]");
      if (wasmBytes > 0) statWasm.textContent = `${(wasmBytes / 1024).toFixed(1)} KB`;
      syncUi();
    }
  }

  function ensureSvg3d() {
    if (!window.VogelleicheSvg3d) {
      svg3dErr = "svg3d_viewer.js missing";
      return Promise.resolve();
    }
    if (!svg3dCtrl) svg3dCtrl = window.VogelleicheSvg3d.createController(viewportFrame);
    const active = currentDemo === 6;
    svg3dCtrl.setVisible(active);
    if (active && svg3dGameCtrl) svg3dGameCtrl.setVisible(false);
    if (active && aetherCtrl) aetherCtrl.setVisible(false);
    if (svg3dReady) {
      if (active) updateBackendUi("WebGL2", "WebGL2 Cubic Bezier PN-Patch Nano-Dot [Split Dot|Tri · FXAA 3.11]");
      return Promise.resolve();
    }
    if (svg3dInitPromise) return svg3dInitPromise;
    svg3dInitPromise = svg3dCtrl.init().then((b) => {
      svg3dReady = true;
      const show = currentDemo === 6;
      svg3dCtrl.setVisible(show);
      if (show && b) {
        updateBackendUi(b.shortLabel, `${b.label} — ${b.adapterName} [${b.features}]`);
        syncUi();
      }
    }).catch((err) => {
      svg3dErr = err.message;
      if (currentDemo === 6) syncUi();
    });
    return svg3dInitPromise;
  }

  function ensureAether() {
    if (!window.VogelleicheAether) {
      aetherErr = "aether_aaa.js missing";
      return Promise.resolve();
    }
    if (!aetherCtrl) aetherCtrl = window.VogelleicheAether.createController(viewportFrame);
    const active = currentDemo === 5;
    aetherCtrl.setVisible(active);
    if (active && svg3dGameCtrl) svg3dGameCtrl.setVisible(false);
    if (active && svg3dCtrl) svg3dCtrl.setVisible(false);
    if (aetherReady) {
      if (active && aetherCtrl.getBackend()) {
        const b = aetherCtrl.getBackend();
        updateBackendUi(b.shortLabel, `${b.label} — ${b.adapterName} [${b.features}]`);
      }
      return Promise.resolve();
    }
    if (aetherInitPromise) return aetherInitPromise;
    aetherInitPromise = aetherCtrl.init("auto").then((b) => {
      aetherReady = true;
      const show = currentDemo === 5;
      aetherCtrl.setVisible(show);
      if (show && b) {
        updateBackendUi(b.shortLabel, `${b.label} — ${b.adapterName} [${b.features}]`);
        syncUi();
      }
    }).catch((err) => {
      aetherErr = err.message;
      if (currentDemo === 5) syncUi();
    });
    return aetherInitPromise;
  }

  function syncUi() {
    const fs = isFullscreen();
    setButtonLabelWithKbd(btnAudio, audioEnabled ? "Audio: On" : "Audio: Off", "M");
    btnAudio.classList.toggle("is-toggled", audioEnabled);
    btnAudio.setAttribute("aria-pressed", String(audioEnabled));

    setButtonLabelWithKbd(btnFullscreen, fs ? "Exit Fullscreen" : "Fullscreen", "F11");
    btnFullscreen.classList.toggle("is-toggled", fs);
    btnFullscreen.setAttribute("aria-pressed", String(fs));

    if (currentDemo === 7) {
      btnPlay.textContent = "Focus Solaris 3D";
      btnBloom.textContent = "FXAA 3.11";
      btnBloom.classList.add("is-toggled");
      btnAa.textContent = "Dot|Tri (V)";
      btnAa.classList.add("is-toggled");
      btnTonemap.textContent = "Cam (C)";
      btnTonemap.classList.add("is-toggled");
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
    } else if (currentDemo === 6) {
      btnPlay.textContent = svg3dCtrl && svg3dCtrl.isShowcaseActive() ? "Stop Showcase (O)" : "Macro Showcase (O)";
      if (svg3dCtrl) {
        const sOn = svg3dCtrl.isSliceActive();
        btnBloom.textContent = sOn ? "Slice: On" : "Slice";
        btnBloom.classList.toggle("is-toggled", sOn);
        btnAa.textContent = svg3dCtrl.getCompareShort();
        btnAa.classList.add("is-toggled");
        btnTonemap.textContent = svg3dCtrl.getMaterialShort();
        btnTonemap.classList.add("is-toggled");
      }
      if (svg3dErr) {
        statusPill.textContent = `SVG-3D error: ${svg3dErr}`;
        statusPill.classList.add("is-error");
      } else if (!svg3dReady) {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "Loading 1.27M-tri Blender CNC Hero (.v3p)...";
      } else {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "SVG-3D (Cubic Bezier Nano-Dots) — Drag/wheel 1x-80x, M mat, C compare, X slice, O orbit, drop .obj";
      }
    } else if (currentDemo === 5) {
      btnPlay.textContent = aetherCtrl && aetherCtrl.isFlythrough() ? "Stop Flythrough (O)" : "Flythrough (O)";
      if (aetherCtrl) {
        const gr = aetherCtrl.isGodRays();
        btnBloom.textContent = "God Rays";
        btnBloom.classList.toggle("is-toggled", gr);
        const on = aetherCtrl.isTaa();
        btnAa.textContent = on ? "TAA" : "TAA Off";
        btnAa.classList.toggle("is-toggled", on);
        btnTonemap.textContent = aetherCtrl.getTonemap() === 0 ? "AgX" : "ACES";
      }
      if (aetherErr) {
        statusPill.textContent = `Aether AAA error: ${aetherErr}`;
        statusPill.classList.add("is-error");
      } else if (!aetherReady) {
        statusPill.classList.remove("is-error");
        statusPill.textContent = "Compiling Aether AAA shaders...";
      } else {
        statusPill.classList.remove("is-error");
        statusPill.textContent = `${aetherCtrl.getSceneName()} (${aetherCtrl.getPresetName()}) — 1-5/N world, O flythrough, T sun, Q preset`;
      }
    }
  }

  function selectDemo(demoId) {
    currentDemo = (demoId === 5 || demoId === 6 || demoId === 7) ? demoId : 7;
    dragging = false;
    for (const btn of tabButtons) {
      const active = Number(btn.dataset.demo) === currentDemo;
      btn.classList.toggle("is-active", active);
      btn.setAttribute("aria-selected", String(active));
    }
    renderControlsLegend(currentDemo);
    errorOverlay.hidden = true;
    if (svg3dGameCtrl) svg3dGameCtrl.setVisible(currentDemo === 7);
    if (svg3dCtrl) svg3dCtrl.setVisible(currentDemo === 6);
    if (aetherCtrl) aetherCtrl.setVisible(currentDemo === 5);

    if (currentDemo === 7) ensureSvg3dGame();
    else if (currentDemo === 6) ensureSvg3d();
    else if (currentDemo === 5) ensureAether();
    syncUi();
  }

  function collectInputs() {
    let forward = 0;
    let right = 0;
    if (keys.has("KeyW") || keys.has("ArrowUp")) forward += 1;
    if (keys.has("KeyS") || keys.has("ArrowDown")) forward -= 1;
    if (keys.has("KeyD") || keys.has("ArrowRight")) right += 1;
    if (keys.has("KeyA") || keys.has("ArrowLeft")) right -= 1;
    let btn = pulseButtons;
    pulseButtons = 0;
    if (keys.has("Space")) btn |= BTN_JUMP;
    if ((mouseButtons & 1) !== 0 || keys.has("KeyF")) btn |= BTN_FIRE;
    if (keys.has("ShiftLeft") || keys.has("ShiftRight")) btn |= BTN_SLAM | BTN_DASH;
    if ((mouseButtons & 2) !== 0 || keys.has("KeyG")) btn |= BTN_GRAV_FLIP;
    if (keys.has("KeyQ")) btn |= BTN_TURN_L;
    if (keys.has("KeyE")) btn |= BTN_TURN_R;
    return { forward, right, btn };
  }

  function frame(ts) {
    if (!lastTs) lastTs = ts;
    const dtMs = Math.min(50, Math.max(1, ts - lastTs));
    lastTs = ts;
    const rect = viewportFrame.getBoundingClientRect();

    if (currentDemo === 7 && wasm && svg3dGameCtrl && svg3dGameCtrl.isReady()) {
      const inp = collectInputs();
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
          adapterDrawsEl.textContent = `${stats.cw}x${stats.ch}  Pure Blood WASM32 · ${dTxt} Nano-Dots (S\u2264${stats.maxS}) \u2192 0 tris`;
          fpsFrames = 0;
          fpsAccum = 0;
        }
      }
    } else if (currentDemo === 6 && svg3dCtrl && svg3dReady) {
      const dx = mouseDx, dy = mouseDy;
      mouseDx = 0; mouseDy = 0; pulseButtons = 0;
      const stats = svg3dCtrl.stepAndRender(dtMs, dx, dy, rect);
      if (stats) {
        fpsFrames++;
        fpsAccum += dtMs;
        if (fpsAccum >= 250) {
          statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
          statTris.textContent = "0";
          statUps.textContent = `${stats.zoom.toFixed(1)}x`;
          statScore.textContent = svg3dCtrl.getMaterialShort();
          statWasm.textContent = `${(stats.byteLength / (1024 * 1024)).toFixed(1)} MB (.v3p)`;
          adapterDrawsEl.textContent = `${stats.cw}x${stats.ch}  Src ${stats.srcTris.toLocaleString()} tris \u2192 0 tris  ${stats.compareName}`;
          fpsFrames = 0;
          fpsAccum = 0;
        }
      }
    } else if (currentDemo === 5 && aetherCtrl && aetherReady) {
      let fwd = 0, rgt = 0, up = 0, turn = 0;
      if (keys.has("KeyW") || keys.has("ArrowUp")) fwd += 1;
      if (keys.has("KeyS") || keys.has("ArrowDown")) fwd -= 1;
      if (keys.has("KeyD")) rgt += 1;
      if (keys.has("KeyA")) rgt -= 1;
      if (keys.has("Space")) up += 1;
      if (keys.has("ShiftLeft") || keys.has("ShiftRight") || keys.has("KeyC")) up -= 1;
      if (keys.has("ArrowRight")) turn += 1;
      if (keys.has("ArrowLeft")) turn -= 1;
      const dx = mouseDx, dy = mouseDy;
      mouseDx = 0; mouseDy = 0; pulseButtons = 0;
      const stats = aetherCtrl.stepAndRender(dtMs, fwd, rgt, up, dx, dy, turn, rect);
      if (stats) {
        fpsFrames++;
        fpsAccum += dtMs;
        if (fpsAccum >= 250) {
          statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
          statTris.textContent = "0";
          statUps.textContent = `${stats.sceneIndex + 1}/5`;
          statScore.textContent = stats.presetName;
          adapterDrawsEl.textContent = `${stats.cw}x${stats.ch}  ${stats.sceneName} · ${stats.presetName}`;
          fpsFrames = 0;
          fpsAccum = 0;
        }
      }
    }

    rafId = requestAnimationFrame(frame);
  }

  window.addEventListener("keydown", (ev) => {
    if (["Space", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight"].includes(ev.code)) {
      ev.preventDefault();
    }
    if (ev.code === "F11") { ev.preventDefault(); toggleFullscreen(); return; }
    ensureAudio();

    if (ev.code === "KeyR") {
      if (currentDemo === 7 && svg3dGameCtrl) svg3dGameCtrl.restart();
      else if (currentDemo === 6 && svg3dCtrl) svg3dCtrl.resetView();
      else if (currentDemo === 5 && aetherCtrl) aetherCtrl.resetScene();
      syncUi();
      return;
    }

    if (currentDemo === 7 && svg3dGameCtrl) {
      if (ev.code === "KeyV") { svg3dGameCtrl.cycleCompare(); syncUi(); return; }
      if (ev.code === "KeyC") { svg3dGameCtrl.cycleCamera(); syncUi(); return; }
      if (ev.code === "KeyM") { audioEnabled = !audioEnabled; syncUi(); return; }
      keys.add(ev.code);
      return;
    }

    if (currentDemo === 6 && svg3dCtrl) {
      if (ev.code === "KeyM") { svg3dCtrl.cycleMaterial(); syncUi(); return; }
      if (ev.code === "KeyC") { svg3dCtrl.cycleCompare(); syncUi(); return; }
      if (ev.code === "KeyX") { svg3dCtrl.toggleSlice(); syncUi(); return; }
      if (ev.code === "KeyZ") { svg3dCtrl.stepMacroZoom(); syncUi(); return; }
      if (ev.code === "KeyO") { svg3dCtrl.toggleShowcase(); syncUi(); return; }
      if (ev.code === "Equal" || ev.code === "NumpadAdd") { svg3dCtrl.adjustZoom(1.4); return; }
      if (ev.code === "Minus" || ev.code === "NumpadSubtract") { svg3dCtrl.adjustZoom(1.0 / 1.4); return; }
      if (ev.code >= "Digit1" && ev.code <= "Digit5") { svg3dCtrl.setMaterial(Number(ev.code[5]) - 1); syncUi(); return; }
      return;
    }

    if (ev.code === "KeyM") { audioEnabled = !audioEnabled; syncUi(); return; }
    if (currentDemo === 5 && aetherCtrl) {
      if (ev.code === "KeyN") { aetherCtrl.nextScene(); syncUi(); return; }
      if (ev.code === "KeyO") { aetherCtrl.toggleFlythrough(); syncUi(); return; }
      if (ev.code === "KeyT") { aetherCtrl.toggleSunAnim(); syncUi(); return; }
      if (ev.code === "KeyQ") { aetherCtrl.toggleQuality(); syncUi(); return; }
      if (ev.code >= "Digit1" && ev.code <= "Digit5") { aetherCtrl.setScene(Number(ev.code[5]) - 1); syncUi(); return; }
      keys.add(ev.code);
    }
  });

  window.addEventListener("keyup", (ev) => keys.delete(ev.code));
  window.addEventListener("blur", () => { keys.clear(); mouseButtons = 0; dragging = false; });

  viewportFrame.addEventListener("contextmenu", (ev) => ev.preventDefault());
  viewportFrame.addEventListener("mousedown", (ev) => {
    ensureAudio();
    if (currentDemo === 7) {
      if (ev.button === 0) mouseButtons |= 1;
      if (ev.button === 2) mouseButtons |= 2;
      if (svg3dGameCtrl) svg3dGameCtrl.getCanvas().focus();
    } else if (ev.button === 0) {
      dragging = true;
      if (currentDemo === 6 && svg3dCtrl) svg3dCtrl.getCanvas().focus();
      if (currentDemo === 5 && aetherCtrl) aetherCtrl.getCanvas().focus();
    }
  });
  window.addEventListener("mouseup", (ev) => {
    if (ev.button === 0) mouseButtons &= ~1;
    if (ev.button === 2) mouseButtons &= ~2;
    dragging = false;
  });
  window.addEventListener("mousemove", (ev) => {
    if (dragging) {
      if (Math.abs(ev.movementX) > 120 || Math.abs(ev.movementY) > 120) return;
      mouseDx += ev.movementX;
      mouseDy += ev.movementY;
    }
  });

  for (const btn of tabButtons) {
    btn.addEventListener("click", () => { ensureAudio(); selectDemo(Number(btn.dataset.demo)); });
  }
  btnPlay.addEventListener("click", () => {
    ensureAudio();
    if (currentDemo === 7 && svg3dGameCtrl) svg3dGameCtrl.getCanvas().focus();
    else if (currentDemo === 6 && svg3dCtrl) { svg3dCtrl.toggleShowcase(); svg3dCtrl.getCanvas().focus(); }
    else if (currentDemo === 5 && aetherCtrl) { aetherCtrl.toggleFlythrough(); aetherCtrl.getCanvas().focus(); }
    syncUi();
  });
  btnAudio.addEventListener("click", () => { audioEnabled = !audioEnabled; if (audioEnabled) ensureAudio(); syncUi(); });
  btnRestart.addEventListener("click", () => {
    ensureAudio();
    if (currentDemo === 7 && svg3dGameCtrl) svg3dGameCtrl.restart();
    else if (currentDemo === 6 && svg3dCtrl) svg3dCtrl.resetView();
    else if (currentDemo === 5 && aetherCtrl) aetherCtrl.resetScene();
    syncUi();
  });
  btnFullscreen.addEventListener("click", toggleFullscreen);
  if (btnExitFs) btnExitFs.addEventListener("click", (ev) => { ev.stopPropagation(); if (isFullscreen()) toggleFullscreen(); });

  btnBloom.addEventListener("click", () => {
    if (currentDemo === 6 && svg3dCtrl) svg3dCtrl.toggleSlice();
    else if (currentDemo === 5 && aetherCtrl) aetherCtrl.setGodRays(!aetherCtrl.isGodRays());
    syncUi();
  });
  btnAa.addEventListener("click", () => {
    if (currentDemo === 7 && svg3dGameCtrl) svg3dGameCtrl.cycleCompare();
    else if (currentDemo === 6 && svg3dCtrl) svg3dCtrl.cycleCompare();
    else if (currentDemo === 5 && aetherCtrl) aetherCtrl.toggleTaa();
    syncUi();
  });
  btnTonemap.addEventListener("click", () => {
    if (currentDemo === 7 && svg3dGameCtrl) svg3dGameCtrl.cycleCamera();
    else if (currentDemo === 6 && svg3dCtrl) svg3dCtrl.cycleMaterial();
    else if (currentDemo === 5 && aetherCtrl) aetherCtrl.setTonemap(aetherCtrl.getTonemap() === 0 ? 1 : 0);
    syncUi();
  });
  if (btnRetry) btnRetry.addEventListener("click", boot);

  async function boot() {
    if (rafId) { cancelAnimationFrame(rafId); rafId = 0; }
    const params = new URLSearchParams(window.location.search);
    const reqDemo = params.get("demo");
    if (reqDemo !== null) {
      const d = Number(reqDemo);
      if (d === 5 || d === 6 || d === 7) currentDemo = d;
    }
    selectDemo(currentDemo);
    rafId = requestAnimationFrame(frame);

    try {
      const resp = await fetch(WASM_URL, { cache: "no-store" });
      if (!resp.ok) throw new Error(`HTTP ${resp.status} loading ${WASM_URL}`);
      const bytes = await resp.arrayBuffer();
      wasmBytes = bytes.byteLength;
      statWasm.textContent = `${(wasmBytes / 1024).toFixed(1)} KB`;
      const { instance } = await WebAssembly.instantiate(bytes, {});
      wasm = instance.exports;
      if (typeof wasm.__wasm_call_ctors === "function") wasm.__wasm_call_ctors();
      if (currentDemo === 7) ensureSvg3dGame();
    } catch (err) {
      if (currentDemo === 7) {
        statusPill.textContent = "Pure-Blood WASM failed to load";
        statusPill.classList.add("is-error");
        errorDetail.textContent = err.message;
        errorOverlay.hidden = false;
      }
    }
  }

  boot();
})();
