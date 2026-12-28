# `vogelleiche_particles`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Deterministic ECS particle system with geometric emitters, color gradients, size curves, swap-remove compaction, and camera-facing sorted billboard batching.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_curve`](../vogelleiche_curve/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/prng.blood` | `ParticleRng` (deterministic SplitMix64), `NumericRange` |
| `src/color_gradient.blood` | `GradientPoint`, `ColorGradient` (sorted stops, linear RGBA sampling) |
| `src/emitter.blood` | `EmitterShape` (`Point`, `Sphere`, `Cuboid`, `Cylinder`, `Cone`), `Burst`, `SimulationSpace`, `ParticleEmitter` |
| `src/particle.blood` | `Particle`, `SizeCurve`, `ParticleSystem` (gravity, drag, swap-remove compaction) |
| `src/billboard.blood` | `BillboardVertex`, `BillboardBatch` (back-to-front depth-sorted quads) |
| `src/plugin.blood` | `ParticleSystems`, `ParticlesPlugin` |
| `src/vogelleiche_particles_tests.blood` | Unit tests for gradients, PRNG determinism, emission, compaction, physics, billboards, and plugin registration |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_particles
blood check crates/vogelleiche_particles
blood lint crates/vogelleiche_particles
```
