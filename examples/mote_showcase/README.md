# mote_showcase

Native Pure-Blood procedural density-field Gaussian splatting showcase powered by `vogelleiche_mote` and `vogelleiche_gpu_vulkan` (SPIR-V 1.3 compute).

## Usage

```sh
# Render Aether Caldera hero scene (default) on Vulkan compute and save PNG
blood run --release mote_showcase.main -- --scene caldera --gpu --detail 2 --width 960 --height 540 --save caldera_gpu.png

# Render Planet Terrain on Vulkan compute and save PNG
blood run --release mote_showcase.main -- --scene planet --gpu --save planet_gpu.png

# Render Marbles scene on Vulkan compute
blood run --release mote_showcase.main -- --scene marbles --gpu --save marbles_gpu.png

# Render Overhang Cliff on Pure-Blood CPU reference rasterizer
blood run --release mote_showcase.main -- --scene overhang --cpu --save overhang_cpu.png

# Interactive Wayland/X11 live swapchain window
blood run --release mote_showcase.main -- --scene planet --gpu --window --width 960 --height 600

# Benchmark multi-frame throughput
blood run --release mote_showcase.main -- --scene planet --gpu --bench
```

## Flags

- `--scene caldera|planet|marbles|overhang` — procedural density-field scene (default: `caldera`)
- `--detail <0|1|2|3>` — Caldera brick density level (default: `1`; `2` for ultra-dense hero shot)
- `--gpu` — Vulkan 1.2 / SPIR-V 1.3 compute pipeline (`clear` -> `hull` -> 2-phase `nearest32` `splat` -> `shade_filter` + glacial lake reflection + TAA + AgX)
- `--cpu` — Pure-Blood CPU reference rasterizer (`vogelleiche_mote`)
- `--window` — live Wayland/X11 swapchain presentation (interactive WASD/Q/E/O/H/P/ESC)
- `--save <path>` — write rendered image (`.png`, `.ppm`, or `.bmp`)
- `--width <N>` / `--height <N>` — viewport dimensions (default: `960` x `540`)
- `--bench` — run 12 frames and report frame time & splat/page/hull/tie/gap metrics
