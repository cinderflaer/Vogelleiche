# `vogelleiche_animation`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,655-b8142c?style=flat-square" alt="2,655 lines">
  <img src="https://img.shields.io/badge/Tests-9%2F9-2f855a?style=flat-square" alt="9/9 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Skeletal and property animation engine with keyframe tracks, timed clip events, hierarchical blend/additive DAG graphs with bone masking, playback control, smooth cross-fade transitions, and full pose evaluation.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `9` `.blood` files · `2,655` lines · `9/9` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_color`](../vogelleiche_color/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_asset`](../vogelleiche_asset/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/target.blood` | `AnimationTargetId` (deterministic 128-bit FNV-1a bone path hashing via `from_names` / `from_name`), `AnimationTarget` |
| `src/track.blood` | `KeyframeInterpolation` (`Linear`, `Step`, `CubicSpline`), `AnimationProperty` (`Translation`, `Rotation`, `Scale`, `MorphWeights`, `Color`, `Scalar`), `Keyframe`, `KeyframeTrack` (linear, step, shortest-arc `Quat.slerp`, and cubic Hermite spline evaluation) |
| `src/clip.blood` | `AnimationEvent`, `AnimationClip` (`duration`, `set_duration`, `add_track`, `tracks_for_target`, `add_event`, forward/reverse `events_in_range`) |
| `src/graph.blood` | `AnimationMask` (64-group bitmask), `AnimationNodeIndex`, `AnimationNodeType` (`Clip`, `Blend`, `Add`), `AnimationGraphNode`, `EffectiveClipWeight`, `AnimationGraph` (DAG construction, mask groups, and `effective_weights` traversal) |
| `src/player.blood` | `RepeatAnimation` (`Never`, `Count`, `Forever`), `ActiveAnimation` (forward/reverse looping, pause, completion counting), `AnimationPlayer` (`play`, `start`, `stop`, `stop_all`, `pause_all`, `resume_all`, `adjust_speeds`, `advance`) |
| `src/transition.blood` | `AnimationTransition`, `AnimationTransitions` (greedy-layer cross-fade weight ramp-in/ramp-out, automatic clip stop vs interior node silencing on expiry) |
| `src/evaluator.blood` | `EvaluatedTarget`, `AnimationEvaluation`, `AnimationEvaluator` (normalized weighted blend + shortest-arc quaternion slerp + additive layer composition + bone mask filtering) |
| `src/vogelleiche_animation_tests.blood` | Unit tests covering target hashing, keyframe interpolation, clip events, graph weight/mask propagation, player looping/reverse/pause, transitions, and full pose evaluation |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_animation
blood check crates/vogelleiche_animation
blood lint crates/vogelleiche_animation
```
