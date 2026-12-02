# Graph Report - FluxIPC  (2026-12-02)

## Corpus Check
- 38 files · ~34,668 words
- Verdict: corpus is large enough that graph structure adds value.

## Summary
- 556 nodes · 1399 edges · 22 communities (19 shown, 3 thin omitted)
- Extraction: 59% EXTRACTED · 41% INFERRED · 0% AMBIGUOUS · INFERRED: 572 edges (avg confidence: 0.8)
- Token cost: 0 input · 0 output

## Graph Freshness
- Built from commit: `5e2aa7b3`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- [[_COMMUNITY_Community 0|Community 0]]
- [[_COMMUNITY_Community 1|Community 1]]
- [[_COMMUNITY_Community 2|Community 2]]
- [[_COMMUNITY_Community 3|Community 3]]
- [[_COMMUNITY_Community 4|Community 4]]
- [[_COMMUNITY_Community 5|Community 5]]
- [[_COMMUNITY_Community 7|Community 7]]
- [[_COMMUNITY_Community 8|Community 8]]
- [[_COMMUNITY_Community 9|Community 9]]
- [[_COMMUNITY_Community 11|Community 11]]
- [[_COMMUNITY_Community 12|Community 12]]
- [[_COMMUNITY_Community 13|Community 13]]
- [[_COMMUNITY_Community 15|Community 15]]
- [[_COMMUNITY_Community 16|Community 16]]
- [[_COMMUNITY_Community 17|Community 17]]
- [[_COMMUNITY_Community 20|Community 20]]
- [[_COMMUNITY_Community 21|Community 21]]
- [[_COMMUNITY_Community 23|Community 23]]
- [[_COMMUNITY_Community 33|Community 33]]
- [[_COMMUNITY_Community 35|Community 35]]
- [[_COMMUNITY_Community 36|Community 36]]

## God Nodes (most connected - your core abstractions)
1. `fluxipc_node_leaf()` - 37 edges
2. `fluxipc_tree_root()` - 36 edges
3. `ut_capture_begin()` - 28 edges
4. `ut_capture_end()` - 28 edges
5. `fluxipc_call()` - 26 edges
6. `dispatch()` - 23 edges
7. `tree_insert_path()` - 21 edges
8. `fluxipc_node_t` - 19 edges
9. `fluxipc_register_method()` - 19 edges
10. `ut_server_down()` - 19 edges

## Surprising Connections (you probably didn't know these)
- `poll_thread()` --calls--> `fluxipc_poll()`  [INFERRED]
  tests/unit/test_core.c → src/fluxipc_core.c
- `pump_fn()` --calls--> `fluxipc_poll()`  [INFERRED]
  tests/unit/ut_common.c → src/fluxipc_core.c
- `sig_handler()` --calls--> `fluxipc_stop()`  [INFERRED]
  tests/example_server.c → src/fluxipc_core.c
- `stop_after_delay()` --calls--> `fluxipc_stop()`  [INFERRED]
  tests/unit/test_core.c → src/fluxipc_core.c
- `ipc_math_once()` --calls--> `fluxipc_call()`  [INFERRED]
  tests/bench/bench.c → src/fluxipc_sock.c

## Import Cycles
- None detected.

## Hyperedges (group relationships)
- **Four Core Design Principles of FluxIPC** — fluxipc_fluxipc_csdn_namespace_tree_design, fluxipc_fluxipc_csdn_dual_registration, fluxipc_fluxipc_csdn_symlink_zero_config, fluxipc_fluxipc_csdn_mcp_ai_integration [EXTRACTED 1.00]

## Communities (22 total, 3 thin omitted)

### Community 0 - "Community 0"
Cohesion: 0.07
Nodes (73): fluxipc_endpoint_t, fluxipc_entry_t, fluxipc_handler_fn, fluxipc_leaf_cb, fluxipc_request_hook_fn, fluxipc_node_t, node_is_leaf(), fluxipc_ctx_t (+65 more)

### Community 1 - "Community 1"
Cohesion: 0.22
Nodes (18): bench_parallel(), bench_seq(), env_long(), finish(), ipc_math_once(), ipc_once(), main(), now_ns() (+10 more)

### Community 2 - "Community 2"
Cohesion: 0.05
Nodes (99): arg_spec_t, path_node_t, build_candidates(), builtin_generator(), fluxipc_node_t, cmd_cd(), cmd_help(), cmd_ls() (+91 more)

### Community 3 - "Community 3"
Cohesion: 0.15
Nodes (6): ut_cli(), ut_core(), ut_interactive(), ut_protocol(), ut_sock(), main()

### Community 4 - "Community 4"
Cohesion: 0.15
Nodes (23): Compile-Time Registration via ELF Section (FLUXIPC_STATIC), Six-Layer Bottom-Up Component Architecture, FluxIPC — Namespace-tree IPC library for Linux (CLAUDE.md), Global Server State (fluxipc_ctx_t *g_ctx), Server Lifecycle Flow (client_dispatch → server_init → register → poll → destroy), Zero External Dependencies Design Principle, Single-Threaded select() Event Loop, Codebase File Index (CODEBASE_INDEX.md) (+15 more)

### Community 5 - "Community 5"
Cohesion: 0.14
Nodes (24): fluxipc_run(), arg_int(), fluxipc_request_t, compiled_info_ipc(), config_log_level_ipc(), config_max_clients_ipc(), demo_add_ipc(), demo_counter_ipc() (+16 more)

### Community 7 - "Community 7"
Cohesion: 0.05
Nodes (36): Build, CLI, Client API, Dependencies, Design Notes, Features, File Locations, FluxIPC (+28 more)

### Community 8 - "Community 8"
Cohesion: 0.15
Nodes (40): accept_unix(), fluxipc_conn_t, fluxipc_ctx_t, conn_alloc(), conn_close(), conn_effective_wait_ms(), conn_idle_wait_ms(), conn_poll() (+32 more)

### Community 9 - "Community 9"
Cohesion: 0.83
Nodes (3): install.sh script, install_fluxipc(), uninstall_fluxipc()

### Community 11 - "Community 11"
Cohesion: 0.15
Nodes (12): 1. 一次调用长什么样, 2. 线程模型：库不拥有线程, 3. 线协议, 4. 非阻塞连接层, 5. 命名空间树, 6. 兼容 main 分支, 7. 测试, 8. 小结 (+4 more)

### Community 12 - "Community 12"
Cohesion: 0.21
Nodes (27): fluxipc_method_t, fluxipc_node_t, dup_or_null(), node_alloc(), set_full_path(), tree_destroy(), tree_find_child(), tree_find_child_n() (+19 more)

### Community 13 - "Community 13"
Cohesion: 0.17
Nodes (10): Architecture, Codebase Navigation, Commands, Component layers (bottom-up), Conventions, graphify, Key global state, Lifecycle flow (+2 more)

### Community 15 - "Community 15"
Cohesion: 0.40
Nodes (4): Codebase Index, Config, Docs, Source

### Community 16 - "Community 16"
Cohesion: 0.13
Nodes (25): cmd_call(), cmd_list(), main(), print_help(), fluxipc_list_cb, ipc(), main(), server_path() (+17 more)

### Community 17 - "Community 17"
Cohesion: 0.10
Nodes (45): apply_client_timeouts(), fluxipc_conn_t, fluxipc_ctx_t, call_timeout_ms(), client_connect(), client_send_request(), fluxipc_call(), norm_timeout() (+37 more)

### Community 20 - "Community 20"
Cohesion: 0.14
Nodes (30): ctx_free(), fluxipc_destroy(), fluxipc_is_running(), fluxipc_poll(), fluxipc_poll_timeout(), fluxipc_server_init(), fluxipc_stop(), fluxipc_wakeup() (+22 more)

### Community 21 - "Community 21"
Cohesion: 0.12
Nodes (15): 1. 测试入口, 2. 目录结构, 3. 测试策略, 4. 关键覆盖点, 5. 基准, 6. 工具链, cmocka 约定, FluxIPC 测试说明 (+7 more)

### Community 23 - "Community 23"
Cohesion: 0.25
Nodes (7): env.sh script, CMOCKA_PREFIX, FLUXIPC_TOOLS, LD_LIBRARY_PATH, MULL_FRONTEND, MULL_RUNNER, PATH

## Knowledge Gaps
- **85 isolated node(s):** `fluxipc_node_t`, `fluxipc_endpoint_t`, `fluxipc_handler_fn`, `fluxipc_entry_t`, `fluxipc_request_hook_fn` (+80 more)
  These have ≤1 connection - possible missing edges or undocumented components.
- **3 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `fluxipc_call()` connect `Community 17` to `Community 16`, `Community 1`, `Community 2`?**
  _High betweenness centrality (0.098) - this node is a cross-community bridge._
- **Why does `fluxipc_node_leaf()` connect `Community 0` to `Community 17`, `Community 2`, `Community 12`?**
  _High betweenness centrality (0.091) - this node is a cross-community bridge._
- **Why does `fluxipc_tree_root()` connect `Community 0` to `Community 17`, `Community 2`?**
  _High betweenness centrality (0.053) - this node is a cross-community bridge._
- **Are the 33 inferred relationships involving `fluxipc_node_leaf()` (e.g. with `node_is_leaf()` and `tree_leaf()`) actually correct?**
  _`fluxipc_node_leaf()` has 33 INFERRED edges - model-reasoned connections that need verification._
- **Are the 34 inferred relationships involving `fluxipc_tree_root()` (e.g. with `register_endpoints()` and `test_call_success()`) actually correct?**
  _`fluxipc_tree_root()` has 34 INFERRED edges - model-reasoned connections that need verification._
- **Are the 27 inferred relationships involving `ut_capture_begin()` (e.g. with `test_call_success()` and `test_cmd_list_missing_server()`) actually correct?**
  _`ut_capture_begin()` has 27 INFERRED edges - model-reasoned connections that need verification._
- **Are the 27 inferred relationships involving `ut_capture_end()` (e.g. with `test_call_success()` and `test_cmd_list_missing_server()`) actually correct?**
  _`ut_capture_end()` has 27 INFERRED edges - model-reasoned connections that need verification._