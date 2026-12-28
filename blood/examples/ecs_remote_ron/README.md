# `ecs_remote_ron`

Pure game-engine API showcase for ECS reflection, VRP JSON-RPC 2.0 remote control, RON scene serialization, and deterministic CI frame scripting.

Demonstrates:
- `vogelleiche_ecs.World` + `vogelleiche_reflect` / `vogelleiche_reflect2` dynamic path mutation
- VRP JSON-RPC 2.0 `rpc.discover`, `world.spawn_entity`, `world.mutate_components`, `world.get_components`, and `world.query` (`vogelleiche_remote`)
- Pretty RON encoding & lossless round-trip parsing (`vogelleiche_world_serialization`)
- Deterministic frame-scripted testing via `CiTestingConfig` + `CiTestingRunner` (`vogelleiche_dev_tools`)

## Run

```sh
cd blood
blood test ecs_remote_ron
blood build ecs_remote_ron.main -o /tmp/vl_ecs_remote_ron && /tmp/vl_ecs_remote_ron
```
