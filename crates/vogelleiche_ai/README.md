# `vogelleiche_ai`

Pure-Blood AI and navigation primitives: weighted graph & 2D grid A*, 3D `NavMesh` with Simple Stupid Funnel string-pulling and off-mesh links, `NavMeshAgent` steering, stateful `BehaviorTree` + typed `Blackboard`, and `AiPlugin`.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`)
- **Workspace Dependencies:** [`vogelleiche_math`](../vogelleiche_math/README.md), [`vogelleiche_shape`](../vogelleiche_shape/README.md), [`vogelleiche_spatial`](../vogelleiche_spatial/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_transform`](../vogelleiche_transform/README.md), [`vogelleiche_app`](../vogelleiche_app/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/astar.blood` | `AStarGraph`, `VertexId`, `AStarPath`, `GridAStar`, `GridCoord`, `GridConnectivity`, `GridPath` |
| `src/navmesh.blood` | `NavMesh`, `NavTriangle`, `NavPoint`, `OffMeshLink`, `NavMeshAgent`, `closest_point_on_triangle_3d` |
| `src/behavior_tree.blood` | `BehaviorTree`, `BtNodeId`, `BtStatus`, `ParallelPolicy`, `Blackboard`, `BlackboardValue` |
| `src/plugin.blood` | `AiPlugin`, `AI_PLUGIN_NAME`, `AiAgentStore` |
| `src/vogelleiche_ai_tests.blood` | Unit tests for graph/grid A*, NavMesh funnel + off-mesh links + agent steering, BehaviorTree state transitions, and `AiPlugin` |

## Verify

Run from the repository root:

```sh
blood test vogelleiche_ai
blood check vogelleiche_ai
blood lint vogelleiche_ai
```
