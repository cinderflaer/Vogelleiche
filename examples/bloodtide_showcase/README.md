# bloodtide_showcase

Interactive / headless demo for **Vogelleiche Bloodtide** (Virtual Pipe-Model 2.5D Shallow Water Equations) running on **Vulkan Compute SPIR-V 1.3** or the **Pure-Blood CPU solver**, complete with canyon waterfalls, analytical refracted caustics, Beer-Lambert depth absorption, Schlick Fresnel reflections, sunlit foam crests, and Archimedes buoyancy coupling.

## Run

```sh
# Render GPU canyon waterfall (120 steps in VRAM) to PNG
blood run bloodtide_showcase.main -- --scene canyon --gpu --steps 120 --save bloodtide_gpu.png

# CPU fallback on coastal shore or closed volcanic caldera
blood run bloodtide_showcase.main -- --scene coastal --cpu --steps 80 --save bloodtide_coastal.png
blood run bloodtide_showcase.main -- --scene caldera --gpu --steps 120 --bench

# Verify tests & build release binary
VL_VK_REQUIRE_VALIDATION=1 blood test examples/bloodtide_showcase
blood build --release bloodtide_showcase.main
```

## Flags

- `--scene canyon|coastal|caldera` — preset heightfield bed & source (default: `canyon`)
- `--gpu` — force Vulkan compute backend (falls back to CPU only in auto mode)
- `--cpu` — force Pure-Blood CPU SWE solver + software water renderer
- `--steps N` — simulation iterations (default: `120`)
- `--grid N` — square simulation grid resolution (default: `128`)
- `--width W` / `--height H` — output image dimensions (default: `640` × `640`)
- `--save <path>.png` — save rendered RGBA8 frame (`.png`, `.ppm`, `.bmp`)
- `--bench` — print throughput, volume drift, foam peak, and buoy elevation
