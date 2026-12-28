# `vogelleiche_picking`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.25-e51e3b?style=flat-square" alt="Pure Blood v0.0.25">
  <img src="https://img.shields.io/badge/LOC-2,461-b8142c?style=flat-square" alt="2,461 lines">
  <img src="https://img.shields.io/badge/Tests-9%2F9-2f855a?style=flat-square" alt="9/9 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pointer abstraction, multi-backend hit coalescing, hover & capture state, click/drag-and-drop event state machine, and Möller–Trumbore 3D mesh raycasting.

- **Workspace:** [`/blood/workspace.blood`](../../workspace.blood) · **Index:** [`/blood/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.20.0"`, `caps: []`)
- **Stats:** `6` `.blood` files · `2,461` lines · `9/9` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_mesh`](../vogelleiche_mesh/README.md), [`vogelleiche_camera`](../vogelleiche_camera/README.md), [`vogelleiche_window`](../vogelleiche_window/README.md), [`vogelleiche_input`](../vogelleiche_input/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/pointer.blood` | `PointerId`, `PointerButton`, `PressDirection`, `Location`, `PointerLocation`, `PointerPress`, `PointerAction`, `PointerInput`, `PointerInteraction`, `PointerMap` |
| `src/backend.blood` | `HitData`, `PointerHits`, `Pickable`, `PICKABLE_IGNORE`, `PickingBehavior`, `RayId`, `RayMap` |
| `src/hover.blood` | `HoverMap`, `PreviousHoverMap`, `PointerCaptureMap`, `PickingInteraction`, `generate_hovermap` (`(order DESC, depth ASC)` + `Pickable.should_block_lower`), `compute_interactions` |
| `src/events.blood` | `PointerEventKind`, `PointerEvent`, `DragState`, `PointerEventState` (`update_events` driving `Over`, `Out`, `Press`, `Release`, `Click`, `Move`, `DragStart`, `Drag`, `DragEnd`, `DragEnter`, `DragOver`, `DragLeave`, `DragDrop`, `Cancel`, `Scroll`) |
| `src/mesh_ray_cast.blood` | `Backfaces`, `RayTriangleHit`, `RayMeshHit`, `ray_triangle_intersection` (Möller–Trumbore with backface culling & barycentrics), `ray_aabb_intersection_3d`, `ray_mesh_intersection` (`Aabb3d` early-out + indexed/unindexed `Mesh`), `MeshRayCastSettings`, `MeshRayCastEntry`, `MeshRayCast` |
| `src/vogelleiche_picking_tests.blood` | Unit tests for pointers, `HoverMap` order/depth sorting & `Pickable` blocking, pointer capture, click/drag-and-drop/scroll/cancel event sequences, Möller–Trumbore ray-triangle hit/miss/backface culling, `ray_mesh_intersection` on `mesh_cuboid` & `mesh_sphere`, and `MeshRayCast` distance sorting |

## Verify

Run from [`/blood`](../../):

```sh
blood test crates/vogelleiche_picking
blood check crates/vogelleiche_picking
blood lint crates/vogelleiche_picking
```
