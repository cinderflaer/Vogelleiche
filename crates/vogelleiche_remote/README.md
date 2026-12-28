# `vogelleiche_remote`

<p>
  <img src="https://img.shields.io/badge/Pure%20Blood-v0.0.26-e51e3b?style=flat-square" alt="Pure Blood v0.0.26">
  <img src="https://img.shields.io/badge/LOC-4,498-b8142c?style=flat-square" alt="4,498 lines">
  <img src="https://img.shields.io/badge/Tests-9%2F9-2f855a?style=flat-square" alt="9/9 tests">
  <img src="https://img.shields.io/badge/caps-%5B%5D%20%C2%B7%200%20Unsafe-2f855a?style=flat-square" alt="caps empty zero unsafe">
</p>

Pure-Blood implementation of the Vogelleiche Remote Protocol (VRP): JSON-RPC 2.0 single and batch framing, live ECS/reflection method routing (`world.*`, `registry.schema`, `rpc.discover`, and custom `vogelleiche/*` handlers), tick-to-tick watch delta subscriptions, JSON Schema & OpenRPC 1.3.2 discovery, pure-Blood HTTP/1.1 framing, live OS TCP HTTP/1.1 server & client (`std.sys.Net`), and `RemotePlugin` schedule integration.

- **Workspace:** [`/workspace.blood`](../../workspace.blood) · **Index:** [`/README.md`](../../README.md)
- **Manifest:** [`package.blood`](package.blood) (`version: "0.21.0"`, `caps: []`, `test_caps: [.Net]`)
- **Stats:** `11` `.blood` files · `4,498` lines · `9/9` passing tests · `0` `std.Unsafe`
- **Workspace Dependencies:** [`vogelleiche_app`](../vogelleiche_app/README.md), [`vogelleiche_ecs`](../vogelleiche_ecs/README.md), [`vogelleiche_platform`](../vogelleiche_platform/README.md), [`vogelleiche_reflect`](../vogelleiche_reflect/README.md), [`vogelleiche_utils`](../vogelleiche_utils/README.md)

## Modules

| Module | Contents |
| :--- | :--- |
| `src/protocol.blood` | JSON-RPC 2.0 & VRP protocol types (`VrpRequest`, `VrpResponse`, `VrpResult`, `VrpPayload`, `VrpError`, `VrpBatchRequest`, `VrpBatchResponse`), standard (`-32700`..`-32603`) and VRP domain (`-23401`..`-23502`) error codes, entity ID encoding/decoding, and `std.json` <-> `ReflectValue` helpers |
| `src/schemas.blood` | `SchemaTypesMetadata`, `JsonSchemaVrp` export (`export_type_schema`, `export_registry_schemas` with crate & reflect-type filters), and OpenRPC 1.3.2 discovery document generation (`OpenRpcDocument`, `OpenRpcInfo`, `OpenRpcMethod`, `OpenRpcServer`) |
| `src/watch.blood` | `WatchKind`, `WatchSubscription`, `WatchDelta`, `WatchRegistry`, and `poll_watch_deltas` for tick-to-tick `world.get_components+watch` and `world.list_components+watch` delta notifications |
| `src/methods.blood` | `RemoteWorldBridge` (live `World`, `HierarchyComponents`, `TypeRegistry`, reflected component/resource stores, event log, and watch registry) and `RemoteMethods` single/batch JSON-RPC 2.0 dispatcher |
| `src/builtin_verbs.blood` | Built-in VRP handlers: `world.get_components`, `world.query`, `world.spawn_entity`, `world.insert_components`, `world.remove_components`, `world.despawn_entity`, `world.reparent_entities`, `world.list_components`, `world.mutate_components`, `world.get_components+watch`, `world.list_components+watch`, `world.get_resources`, `world.insert_resources`, `world.remove_resources`, `world.mutate_resources`, `world.list_resources`, `world.trigger_event`, `registry.schema`, and `rpc.discover` |
| `src/http.blood` | `RemoteHttpConfig`, case-insensitive `HttpHeaders`, HTTP/1.1 request/response wire parser & serializer (`parse_http_request`, `format_http_request`, `parse_http_response`, `format_http_response`), and `handle_http_rpc` |
| `src/tcp_server.blood` | Live OS TCP HTTP/1.1 server & client via `std.sys.Net`: linear `VrpTcpListener` (`bind`, `bind_with_config`, `local_port`, `serve_one`, `close`), `read_http_frame_from_fd`, `build_vrp_http_post`, `vrp_tcp_post`, `VrpServedRequest`, and `VrpTcpError` |
| `src/plugin.blood` | `RemotePlugin`, `RemoteSystems`, `remote_last_schedule`, and `vogelleiche_app.App` `RemoteLast` schedule/set wiring |
| `src/vogelleiche_remote_tests.blood` | 7 end-to-end test suites covering JSON-RPC 2.0 single/batch parsing & error codes, entity CRUD + reparenting, resource CRUD + events, `world.query` filtering, watch delta tracking, `registry.schema` & `rpc.discover`, HTTP/1.1 framing, and `RemotePlugin` setup |
| `src/tcp_server_tests.blood` | Live kernel TCP loopback (`127.0.0.1:0`) round-trip tests for `rpc.discover` and `world.spawn_entity`, plus HTTP/1.1 request builder and error formatting tests |

## Verify

Run from the repository root:

```sh
blood test crates/vogelleiche_remote
blood check crates/vogelleiche_remote
blood lint crates/vogelleiche_remote
```
