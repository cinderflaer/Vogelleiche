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
  const BTN_AUTOPILOT = 64;
  const BTN_ALT = 128;
  const BTN_TURN_L = 256;
  const BTN_TURN_R = 512;

  const CONTROLS_BY_DEMO = {
    0: [
      ["WASD + MOUSE", "Move, air-strafe & look (Q/E or Arrows turn)"],
      ["SPACE", "Bunny-hop chain & airborne Wall-Kick"],
      ["SHIFT / C", "Ground Dash (on floor) / Slam-Storage dive (midair + SPACE)"],
      ["LMB / F", "Rocket launcher (aim straight down at feet = Rocket Jump)"],
      ["RMB / G", "Low-G air-glide hover (+ emerald jump-pads)"],
      ["F11 / TAB / R / M", "Fullscreen / AI Auto-Pilot / Restart / Audio"],
    ],
    1: [
      ["A / D or ARROWS", "Strafe starfighter across sector"],
      ["SPACE / LMB", "Rapid twin-laser cannons"],
      ["SHIFT", "Invulnerable phase-dash burst"],
      ["TAB / R / M", "Toggle AI Auto-Pilot / Restart / Audio"],
    ],
    2: [
      ["DRAG / WASD", "Orbit 3D camera yaw & pitch"],
      ["SPACE", "Toggle continuous turntable spin"],
      ["F / CLICK", "Toggle SOLID shaded vs WIREFRAME mode"],
      ["R", "Reset orbit camera"],
    ],
  };

  const canvas = document.getElementById("vl-canvas");
  const ctx = canvas.getContext("2d", { alpha: false });
  const viewportFrame = document.getElementById("viewport-frame");
  const statusPill = document.getElementById("status-pill");
  const controlsBar = document.getElementById("controls-bar");
  const statFps = document.getElementById("stat-fps");
  const statUps = document.getElementById("stat-ups");
  const statScore = document.getElementById("stat-score");
  const statWasm = document.getElementById("stat-wasm");
  const btnPlay = document.getElementById("btn-play");
  const btnAuto = document.getElementById("btn-auto");
  const btnAudio = document.getElementById("btn-audio");
  const btnRestart = document.getElementById("btn-restart");
  const btnFullscreen = document.getElementById("btn-fullscreen");
  const btnExitFs = document.getElementById("btn-exit-fs");
  const tabButtons = Array.from(document.querySelectorAll(".tab-btn"));

  let wasm = null;
  let statePtr = 0;
  let fbPtr = 0;
  let cachedBuffer = null;
  let imageData = null;
  let currentDemo = 0;
  let audioEnabled = true;
  let audioCtx = null;
  let dragging = false;

  const keys = new Set();
  let mouseButtons = 0;
  let mouseDx = 0;
  let mouseDy = 0;
  let pulseButtons = 0;
  let bhopPitchStep = 0;

  let lastTs = 0;
  let fpsFrames = 0;
  let fpsAccum = 0;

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
      case 1: // ROCKET
        playNoise(0.22, 0.16, 620);
        playTone("sawtooth", 145, 42, 0.2, 0.12);
        break;
      case 2: // LASER
        playTone("square", 820, 240, 0.075, 0.055);
        break;
      case 3: // HIT
        playTone("triangle", 220, 90, 0.06, 0.08);
        break;
      case 4: // KILL
        playNoise(0.16, 0.12, 1200);
        playTone("sawtooth", 340, 88, 0.16, 0.09);
        break;
      case 5: { // BHOP
        const f = 330 + (bhopPitchStep % 8) * 55;
        bhopPitchStep++;
        playTone("triangle", f, f * 1.25, 0.08, 0.07);
        break;
      }
      case 6: // SLAM
        playNoise(0.26, 0.2, 420);
        playTone("sine", 130, 34, 0.24, 0.16);
        break;
      case 7: // SLAM_LAUNCH
        playTone("sawtooth", 190, 760, 0.19, 0.1);
        break;
      case 8: // WALL_KICK
        playTone("triangle", 180, 440, 0.09, 0.085);
        break;
      case 9: // GRAV_FLIP
        playTone("sine", 260, 620, 0.22, 0.09);
        playTone("triangle", 520, 280, 0.22, 0.06);
        break;
      case 10: // WAVE_CLEAR
        playTone("square", 440, 660, 0.12, 0.07);
        setTimeout(() => playTone("square", 660, 880, 0.18, 0.07), 90);
        break;
      case 11: // PLAYER_HIT
        playNoise(0.14, 0.15, 500);
        playTone("sawtooth", 120, 55, 0.14, 0.11);
        break;
      case 12: // PICKUP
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
      const k = document.createElement("span");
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

  function syncButtonsUi() {
    if (!wasm) return;
    const isAuto = wasm.vl_stat(statePtr, 8) !== 0;
    const locked = document.pointerLockElement === canvas;
    const fs = isFullscreen();
    viewportFrame.classList.toggle("is-fs-locked", fs && locked);

    btnAuto.textContent = isAuto ? "AUTO-PILOT: ON [TAB]" : "AUTO-PILOT: OFF [TAB]";
    btnAuto.classList.toggle("is-toggled", isAuto);
    btnAudio.textContent = audioEnabled ? "AUDIO: ON [M]" : "AUDIO: OFF [M]";
    btnAudio.classList.toggle("is-toggled", audioEnabled);
    btnFullscreen.textContent = fs ? "EXIT FULLSCREEN [F11]" : "FULLSCREEN [F11]";
    btnFullscreen.classList.toggle("is-toggled", fs);

    if (fs && !locked) {
      statusPill.textContent = "CLICK CANVAS TO LOCK MOUSE \u00B7 ESC EXIT \u00B7 TAB AI \u00B7 R RESTART";
    } else if (locked) {
      statusPill.textContent = "POINTER LOCKED — ESC TO RELEASE";
    } else if (currentDemo === 2) {
      statusPill.textContent = "DRAG CANVAS OR WASD TO ORBIT";
    } else if (isAuto) {
      statusPill.textContent = "AI AUTO-PILOT ACTIVE — CLICK CANVAS TO PLAY";
    } else {
      statusPill.textContent = "MANUAL CONTROL ACTIVE";
    }
  }

  function selectDemo(demoId) {
    currentDemo = demoId;
    bhopPitchStep = 0;
    for (const btn of tabButtons) {
      btn.classList.toggle("is-active", Number(btn.dataset.demo) === demoId);
    }
    renderControlsLegend(demoId);
    if (wasm) {
      wasm.vl_init(statePtr, demoId, WIDTH, HEIGHT);
      syncButtonsUi();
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
    if (!wasm) return;
    if (!lastTs) lastTs = ts;
    const dtMs = Math.min(50, Math.max(1, ts - lastTs));
    lastTs = ts;

    const { forward, right, dx, dy, btn } = collectInputs();
    wasm.vl_tick(statePtr, fbPtr, WIDTH * HEIGHT, dtMs, forward, right, dx, dy, btn);

    let guard = 0;
    while (guard < 16) {
      const code = wasm.vl_pop_sfx(statePtr);
      if (code === 0) break;
      playSfx(code);
      guard++;
    }

    refreshView();
    ctx.putImageData(imageData, 0, 0);

    fpsFrames++;
    fpsAccum += dtMs;
    if (fpsAccum >= 250) {
      statFps.textContent = String(Math.round((fpsFrames * 1000) / fpsAccum));
      statUps.textContent = String(wasm.vl_stat(statePtr, 3));
      statScore.textContent = String(wasm.vl_stat(statePtr, 0));
      syncButtonsUi();
      fpsFrames = 0;
      fpsAccum = 0;
    }

    requestAnimationFrame(frame);
  }

  // Input listeners
  window.addEventListener("keydown", (ev) => {
    if (["Space", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "Tab", "F11"].includes(ev.code)) {
      ev.preventDefault();
    }
    ensureAudio();
    if (ev.code === "F11") {
      toggleFullscreen();
      return;
    }
    if (ev.code === "Tab") {
      pulseButtons |= BTN_AUTOPILOT;
      return;
    }
    if (ev.code === "KeyR") {
      pulseButtons |= BTN_RESTART;
      return;
    }
    if (ev.code === "KeyM") {
      audioEnabled = !audioEnabled;
      syncButtonsUi();
      return;
    }
    if (ev.code === "KeyF" && currentDemo === 2) {
      pulseButtons |= BTN_ALT;
    }
    if (ev.code === "Digit1") selectDemo(0);
    if (ev.code === "Digit2") selectDemo(1);
    if (ev.code === "Digit3") selectDemo(2);
    keys.add(ev.code);
  });

  window.addEventListener("keyup", (ev) => {
    keys.delete(ev.code);
  });

  window.addEventListener("blur", () => {
    keys.clear();
    mouseButtons = 0;
    dragging = false;
  });

  viewportFrame.addEventListener("contextmenu", (ev) => ev.preventDefault());
  canvas.addEventListener("contextmenu", (ev) => ev.preventDefault());

  canvas.addEventListener("mousedown", (ev) => {
    ensureAudio();
    if (ev.button === 0) mouseButtons |= 1;
    if (ev.button === 2) mouseButtons |= 2;
    if (wasm && currentDemo !== 2 && wasm.vl_stat(statePtr, 8) !== 0) {
      pulseButtons |= BTN_AUTOPILOT;
    }
    if (currentDemo === 0 && document.pointerLockElement !== canvas && canvas.requestPointerLock) {
      canvas.requestPointerLock();
    } else if (currentDemo === 2) {
      dragging = true;
    }
  });

  window.addEventListener("mouseup", (ev) => {
    if (ev.button === 0) mouseButtons &= ~1;
    if (ev.button === 2) mouseButtons &= ~2;
    dragging = false;
  });

  window.addEventListener("mousemove", (ev) => {
    if (document.pointerLockElement === canvas || dragging) {
      if (Math.abs(ev.movementX) > 120 || Math.abs(ev.movementY) > 120) return;
      mouseDx += ev.movementX;
      mouseDy += ev.movementY;
    }
  });

  document.addEventListener("pointerlockchange", syncButtonsUi);
  document.addEventListener("fullscreenchange", syncButtonsUi);
  document.addEventListener("webkitfullscreenchange", syncButtonsUi);

  for (const btn of tabButtons) {
    btn.addEventListener("click", () => {
      ensureAudio();
      selectDemo(Number(btn.dataset.demo));
    });
  }

  btnPlay.addEventListener("click", () => {
    ensureAudio();
    if (wasm && currentDemo !== 2 && wasm.vl_stat(statePtr, 8) !== 0) {
      pulseButtons |= BTN_AUTOPILOT;
    }
    canvas.focus();
    if (currentDemo === 0 && canvas.requestPointerLock) {
      canvas.requestPointerLock();
    }
  });

  btnAuto.addEventListener("click", () => {
    ensureAudio();
    pulseButtons |= BTN_AUTOPILOT;
  });

  btnAudio.addEventListener("click", () => {
    audioEnabled = !audioEnabled;
    if (audioEnabled) ensureAudio();
    syncButtonsUi();
  });

  btnRestart.addEventListener("click", () => {
    ensureAudio();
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

  async function boot() {
    renderControlsLegend(0);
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
      statePtr = wasm.blood_alloc(stateSize, 16) >>> 0;
      fbPtr = wasm.blood_alloc(WIDTH * HEIGHT * 4, 16) >>> 0;
      selectDemo(0);
      requestAnimationFrame(frame);
    } catch (err) {
      statusPill.textContent = `WASM ERROR: ${err.message}`;
      statusPill.classList.add("is-error");
    }
  }

  boot();
})();
