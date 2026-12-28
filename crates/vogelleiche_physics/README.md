# `vogelleiche_physics`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.26-e51e3b?style=flat-square" alt="Pure Blood v0.0.26">
  <img src="https://img.shields.io/badge/LOC-6,078-b8142c?style=flat-square" alt="6,078 lines">
  <img src="https://img.shields.io/badge/Tests-13%2F13-2f855a?style=flat-square" alt="13/13 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Deterministic Pure-Blood 2D and 3D rigid-body physics engine, joints, spatial queries, collision events, articulated ragdolls, and ECS plugin.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Stats:** `11` `.blood` files · `6,078` lines · `13/13` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_time`](../vogelleiche_time/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/types.blood` | `BodyId`, `ColliderId`, `JointId`, `RigidBodyType`, `PhysicsMaterial`, `CombineRule`, `CollisionGroups`, `LockedAxes2d/3d`, `CollisionEvent`, `PhysicsConfig` |
| `src/body.blood` | `RigidBody2d`, `RigidBody3d` (dynamic/static/kinematic, inertia tensors, forces, impulses, damping, sleeping) |
| `src/collider.blood` | `ColliderShape2d` (`Ball`, `Cuboid`, `Capsule`, `Segment`, `ConvexPolygon`, `Heightfield2d`), `ColliderShape3d` (`Ball`, `Cuboid`, `Capsule`, `Cylinder`, `Segment`, `TriMesh`, `Heightfield3d`), `trimesh_from_mesh`, AABB & support maps |
| `src/broadphase.blood` | Deterministic X-axis Sweep-and-Prune (`broadphase_sap_2d/3d`) with group/sleep filtering + brute-force reference |
| `src/narrowphase.blood` | Analytical 2D/3D collision pairs, 2D/3D SAT cuboid manifolds, TriMesh & Heightfield contacts, GJK/EPA convex fallback |
| `src/joint.blood` | `Joint2d`, `Joint3d` (`Fixed`, `Ball`, `Revolute` with limits/motor, `Prismatic` with limits/motor) velocity + positional solvers |
| `src/queries.blood` | `raycast_collider_2d/3d`, `point_project_collider_2d/3d`, `RayHit2d/3d`, `PointProjection2d/3d` |
| `src/world.blood` | `PhysicsWorld2d`, `PhysicsWorld3d` Sequential-Impulse solver, Baumgarte correction, collision/sensor events, raycast/shapecast/point_project |
| `src/ragdoll.blood` | `RagdollLimb`, `Ragdoll` (`activate`, `deactivate`, `sync_from_pose`, `sync_to_pose`, `build_humanoid`) |
| `src/plugin.blood` | `PhysicsPluginConfig`, `physics_plugin()`, `physics_fixed_step_system`, `physics_step_count` |
| `src/vogelleiche_physics_tests.blood` | 13 unit & differential tests (kinematics, restitution, stacking, friction, sleep/wake, sensors, joints, heightfield/trimesh, ragdoll, broadphase SAP vs brute-force, GJK/EPA, bit-identical determinism, plugin) |

## Verify

Run from the repository root:

```sh
blood test vogelleiche_physics
blood check vogelleiche_physics
blood lint vogelleiche_physics
blood run physics_sandbox.main
```
