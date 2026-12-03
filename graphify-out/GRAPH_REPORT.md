# Graph Report - FluxIPC  (2026-12-03)

## Corpus Check
- 36 files · ~38,674 words
- Verdict: corpus is large enough that graph structure adds value.

## Summary
- 615 nodes · 1743 edges · 18 communities (15 shown, 3 thin omitted)
- Extraction: 57% EXTRACTED · 43% INFERRED · 0% AMBIGUOUS · INFERRED: 753 edges (avg confidence: 0.8)
- Token cost: 0 input · 0 output

## Graph Freshness
- Built from commit: `4b73fa04`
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
- [[_COMMUNITY_Community 16|Community 16]]
- [[_COMMUNITY_Community 17|Community 17]]
- [[_COMMUNITY_Community 21|Community 21]]
- [[_COMMUNITY_Community 23|Community 23]]
- [[_COMMUNITY_Community 33|Community 33]]
- [[_COMMUNITY_Community 35|Community 35]]
- [[_COMMUNITY_Community 36|Community 36]]

## God Nodes (most connected - your core abstractions)
1. `fluxipc_node_leaf()` - 41 edges
2. `fluxipc_tree_root()` - 40 edges
3. `fluxipc_json_obj_begin()` - 31 edges
4. `ut_capture_begin()` - 30 edges
5. `ut_capture_end()` - 30 edges
6. `fluxipc_call()` - 29 edges
7. `fluxipc_json_obj_end()` - 28 edges
8. `fluxipc_json_begin()` - 26 edges
9. `dispatch()` - 23 edges
10. `fluxipc_json_t` - 23 edges

## Surprising Connections (you probably didn't know these)
- `Six-Layer Bottom-Up Component Architecture` --semantically_similar_to--> `Four Core Design Principles of FluxIPC`  [INFERRED] [semantically similar]
  CLAUDE.md → FluxIPC_CSDN.md
- `Compile-Time Registration via ELF Section (FLUXIPC_STATIC)` --semantically_similar_to--> `Compile-time + Runtime Dual Registration Mechanism`  [INFERRED] [semantically similar]
  CLAUDE.md → FluxIPC_CSDN.md
- `Zero External Dependencies Design Principle` --semantically_similar_to--> `Design Notes — No Daemon, Symlink Resolution, Hand-rolled MCP`  [INFERRED] [semantically similar]
  CLAUDE.md → README.md
- `FluxIPC CSDN Article — Lightweight Linux IPC Framework` --semantically_similar_to--> `FluxIPC — Lightweight namespace-tree IPC library for Linux (README)`  [INFERRED] [semantically similar]
  FluxIPC_CSDN.md → README.md
- `Compile-time + Runtime Dual Registration Mechanism` --semantically_similar_to--> `FLUXIPC_STATIC Compile-time Registration Macro`  [INFERRED] [semantically similar]
  FluxIPC_CSDN.md → README.md

## Import Cycles
- None detected.

## Hyperedges (group relationships)
- **Four Core Design Principles of FluxIPC** — fluxipc_fluxipc_csdn_namespace_tree_design, fluxipc_fluxipc_csdn_dual_registration, fluxipc_fluxipc_csdn_symlink_zero_config, fluxipc_fluxipc_csdn_mcp_ai_integration [EXTRACTED 1.00]

## Communities (18 total, 3 thin omitted)

### Community 0 - "Community 0"
Cohesion: 0.05
Nodes (105): fluxipc_endpoint_t, fluxipc_entry_t, fluxipc_handler_fn, fluxipc_leaf_cb, fluxipc_request_hook_fn, fluxipc_node_t, node_is_leaf(), fluxipc_ctx_t (+97 more)

### Community 1 - "Community 1"
Cohesion: 0.10
Nodes (78): cmd_call_json(), fluxipc_json_t, fluxipc_json_arr_begin(), fluxipc_json_arr_end(), fluxipc_json_begin(), fluxipc_json_bool(), fluxipc_json_finish(), fluxipc_json_int() (+70 more)

### Community 2 - "Community 2"
Cohesion: 0.05
Nodes (105): arg_spec_t, path_node_t, fluxipc_usage(), build_candidates(), builtin_generator(), fluxipc_node_t, cmd_cd(), cmd_help() (+97 more)

### Community 3 - "Community 3"
Cohesion: 0.06
Nodes (62): bench_parallel(), bench_seq(), env_long(), finish(), ipc_math_once(), ipc_once(), main(), now_ns() (+54 more)

### Community 4 - "Community 4"
Cohesion: 0.15
Nodes (23): Compile-Time Registration via ELF Section (FLUXIPC_STATIC), Six-Layer Bottom-Up Component Architecture, FluxIPC — Namespace-tree IPC library for Linux (CLAUDE.md), Global Server State (fluxipc_ctx_t *g_ctx), Server Lifecycle Flow (client_dispatch → server_init → register → poll → destroy), Zero External Dependencies Design Principle, Single-Threaded select() Event Loop, Codebase File Index (CODEBASE_INDEX.md) (+15 more)

### Community 5 - "Community 5"
Cohesion: 0.21
Nodes (27): fluxipc_method_t, fluxipc_node_t, dup_or_null(), node_alloc(), set_full_path(), tree_destroy(), tree_find_child(), tree_find_child_n() (+19 more)

### Community 7 - "Community 7"
Cohesion: 0.05
Nodes (40): Build, CLI, Client API, Dependencies, Design Notes, Features, File Locations, FluxIPC (+32 more)

### Community 8 - "Community 8"
Cohesion: 0.15
Nodes (40): accept_unix(), fluxipc_conn_t, fluxipc_ctx_t, conn_alloc(), conn_close(), conn_effective_wait_ms(), conn_idle_wait_ms(), conn_poll() (+32 more)

### Community 9 - "Community 9"
Cohesion: 0.83
Nodes (3): install.sh script, install_fluxipc(), uninstall_fluxipc()

### Community 11 - "Community 11"
Cohesion: 0.15
Nodes (12): 1. 一次调用长什么样, 2. 线程模型：库不拥有线程, 3. 线协议, 4. 非阻塞连接层, 5. 命名空间树, 6. 兼容 main 分支, 7. 测试, 8. 小结 (+4 more)

### Community 16 - "Community 16"
Cohesion: 0.14
Nodes (7): ut_cli(), ut_core(), ut_interactive(), ut_json(), ut_protocol(), ut_sock(), main()

### Community 17 - "Community 17"
Cohesion: 0.12
Nodes (33): fluxipc_conn_t, send_unix_response(), sock_conn_process(), fluxipc_conn_t, cli_setup(), cli_teardown(), test_concurrent_registration(), test_list_endpoints_success() (+25 more)

### Community 21 - "Community 21"
Cohesion: 0.12
Nodes (15): 1. 测试入口, 2. 目录结构, 3. 测试策略, 4. 关键覆盖点, 5. 基准, 6. 工具链, cmocka 约定, FluxIPC 测试说明 (+7 more)

### Community 23 - "Community 23"
Cohesion: 0.25
Nodes (7): env.sh script, CMOCKA_PREFIX, FLUXIPC_TOOLS, LD_LIBRARY_PATH, MULL_FRONTEND, MULL_RUNNER, PATH

## Knowledge Gaps
- **80 isolated node(s):** `FILE`, `fluxipc_node_t`, `fluxipc_endpoint_t`, `fluxipc_handler_fn`, `fluxipc_entry_t` (+75 more)
  These have ≤1 connection - possible missing edges or undocumented components.
- **3 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `fluxipc_call()` connect `Community 3` to `Community 0`, `Community 17`, `Community 2`?**
  _High betweenness centrality (0.099) - this node is a cross-community bridge._
- **Why does `fluxipc_node_leaf()` connect `Community 0` to `Community 17`, `Community 2`, `Community 5`?**
  _High betweenness centrality (0.087) - this node is a cross-community bridge._
- **Why does `fluxipc_tree_root()` connect `Community 0` to `Community 17`, `Community 2`?**
  _High betweenness centrality (0.052) - this node is a cross-community bridge._
- **Are the 37 inferred relationships involving `fluxipc_node_leaf()` (e.g. with `node_is_leaf()` and `tree_leaf()`) actually correct?**
  _`fluxipc_node_leaf()` has 37 INFERRED edges - model-reasoned connections that need verification._
- **Are the 38 inferred relationships involving `fluxipc_tree_root()` (e.g. with `register_endpoints()` and `test_call_json()`) actually correct?**
  _`fluxipc_tree_root()` has 38 INFERRED edges - model-reasoned connections that need verification._
- **Are the 27 inferred relationships involving `fluxipc_json_obj_begin()` (e.g. with `cmd_call_json()` and `json_envelope()`) actually correct?**
  _`fluxipc_json_obj_begin()` has 27 INFERRED edges - model-reasoned connections that need verification._
- **Are the 29 inferred relationships involving `ut_capture_begin()` (e.g. with `test_call_json()` and `test_call_json_error()`) actually correct?**
  _`ut_capture_begin()` has 29 INFERRED edges - model-reasoned connections that need verification._