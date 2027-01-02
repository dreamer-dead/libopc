# Testing in `libopc`

Testing a Win32/COM OPC Data Access (DA) client library is tricky: most OPC DA bugs live at the boundaries between C++ RAII wrappers, COM reference counting, Windows Registry discovery, and cross-process RPC marshaling. Relying on unit tests alone leaves the Windows COM layer untested, while relying only on an external server makes local development slow and fragile.

To cover every layer without sacrificing speed or determinism, `libopc` uses a **three-tier test architecture**, all powered by GoogleTest and sharing a common Win32 COM test harness (`tests/test_main.cpp`, which calls `opc::initialize()` / `opc::shutdown()` once per process):

| Layer | Files | Target | External Dependencies | What It Verifies |
| --- | --- | --- | --- | --- |
| **1. Unit tests** | `tests/test_utils.cpp`, `tests/test_opc_com.cpp` | `libopc_tests` (default `ON`) | None | Pure C++ utilities, `VARIANT`/COM memory RAII, wrapper logic, error propagation, refcount safety |
| **2. Hermetic COM + Registry integration tests** | `tests/test_com_integration.cpp` | `libopc_tests` (default `ON`) | None (per-user `HKCU` registry) | Real Windows COM discovery (`ICatInformation`, `ProgIDFromCLSID`, `CoRegisterClassObject`, `CoGetClassObject`) |
| **3. Standalone OPC DA server tests** | `tests/test_live_server.cpp` | `libopc_live_tests` (`LIBOPC_BUILD_LIVE_TESTS=ON`) | Real OPC DA 2.0 server (`LightOPC`) + Win32 `opcproxy.dll` | True out-of-process COM/RPC marshaling, independent OPC DA 2.0 protocol conformance, async RPC callbacks |

---

## 1. Unit Tests

Unit tests live in `tests/test_utils.cpp` and `tests/test_opc_com.cpp` and are compiled into `libopc_tests` whenever `LIBOPC_BUILD_TESTS=ON` (the default). They run fast, require no registry edits or external software, and isolate individual classes and edge cases.

### Core Utilities and Value Types (`tests/test_utils.cpp`)

These tests cover foundational types that do not require an OPC server:

- **String encoding (`EncodeTest`)**: Tests `utils::encode` identity conversions, narrow (`std::string`) ↔ wide (`std::wstring`) round-trips, and empty-string handling.
- **Allocation-free exceptions (`ExceptionTest`)**: Verifies `opc::opc_exception` construction from an `HRESULT`, a message, or both; verifies compile-time `noexcept` guarantees (`static_assert` on constructors, copy, and move); checks null-pointer handling and safe truncation into the fixed stack buffer (`max_message_length`) when formatting long messages.
- **COM memory RAII (`MemoryTest`)**: Tests `opc::cotask_holder` (`CoTaskMemAlloc` / `CoTaskMemFree`) and `opc::memory_holder` / `opc::memory_manager` using a custom `MockMalloc` (`IMalloc`) to verify exact deallocation counts and null safety.
- **Item payload semantics (`ItemDataTest`)**: Tests `opc::item::data` default/error constructors, `set(const OPCITEMSTATE&)`, and Rule-of-Five ownership for heap-owning `VARIANT` values (`VT_BSTR`), confirming that copy construction, copy assignment, self-assignment, and move operations deep-copy or transfer ownership without leaks or double-frees.

### In-Process COM Wrapper Unit Tests (`tests/test_opc_com.cpp`)

These tests inject hand-written in-process COM mocks from `tests/mock_opc_server.hpp` (`MockOpcServer`, `MockOpcGroup`, `MockConnectionPoint`, `RecordingDataChanged`) directly into `libopc` classes—skipping Windows Registry lookup and class-factory activation so every code path and failure mode can be controlled deterministically:

- **Host guards & routing (`ComHostTest`, `LocalHostTest`, `RemoteHostTest`)**: Verifies `make_local_host()` and `make_host()` routing for `LOCALHOST` and `127.0.0.1`, non-copyable/non-movable type traits, null/empty host and server name validation (`E_INVALIDARG`), unsupported `DA_10` returning `nullptr`, and `REGDB_E_CLASSNOTREG` for unknown ProgIDs.
- **Server wrapper (`DaServerTest`)**: Verifies `da_server::get_status()` copies all `OPCSERVERSTATUS` fields and throws on failure, checks null `IOPCServer` constructor guards, and validates `noexcept` move semantics.
- **Group & item lifecycle (`GroupAndItemTest`)**: Verifies `add_group()` parameters, `add_item()` name and `OPCHANDLE` client mapping, `item::read()` value/quality/timestamp propagation, both top-level (`FAILED(hr)`) and per-item (`S_FALSE` + failing per-item `HRESULT`) error handling on `AddItems` and `Read`, null/empty argument guards, idempotent `group::remove()`, and confirms a `group` remains valid even if its parent `da_server` is destroyed first (because `group` holds its own `ATL::CComPtr<IOPCServer>`).
- **Callback & COM refcounting (`DataCallbackTest`)**: Tests `enable_callback()`, `OnDataChange` delivery, `disable_callback()`, `enable_callback_unk()`, automatic `Unadvise` in `~group()`, and specifically guards against refcount/double-free regressions when `AtlAdvise` fails after `QueryInterface`.

### What Unit Tests Cannot Cover

Because unit tests hand a `MockOpcServer*` straight to `opc::da_server`, they never exercise Windows Registry lookup, `CLSID_StdComponentCategoriesMgr`, `CoGetClassObject`, cross-process COM marshaling, or a third-party server's interpretation of the OPC DA specification.

---

## 2. Hermetic COM + Registry Integration Tests

Hermetic integration tests live in `tests/test_com_integration.cpp` and are also compiled into `libopc_tests`, so they run automatically on every local and CI build with **no external server installation and no administrator privileges**.

### How They Work

Instead of injecting `MockOpcServer` directly into `opc::da_server`, `tests/test_com_integration.cpp` uses an RAII fixture (`ScopedComServerRegistration`) that wires up the real Windows COM registration and activation stack inside the test process:

1. **Per-user Registry registration**: Writes a test CLSID, ProgID, and `Implemented Categories` (`IID_CATID_OPCDAServer20` or `IID_CATID_OPCDAServer30`) under `HKCU\Software\Classes`. Windows merges `HKCU\Software\Classes` into `HKEY_CLASSES_ROOT` automatically without touching machine-wide `HKLM` or requiring elevation.
2. **Live COM class factory**: Registers `MockOpcClassFactory` (`IClassFactory`) with Windows COM via `CoRegisterClassObject(..., CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, ...)`.
3. **Deterministic teardown**: On scope exit (even on test failure), revokes the class factory with `CoRevokeClassObject` and deletes the temporary registry trees with `RegDeleteTreeW`.

### How They Differ from Unit Tests

| Aspect | Unit Tests (`test_opc_com.cpp`) | Hermetic COM + Registry Tests (`test_com_integration.cpp`) |
| --- | --- | --- |
| Entry point | Constructs `opc::da_server(mock)` directly | Calls `opc::make_local_host()` / `opc::make_host()` → `host->connect(prog_id, version)` |
| Windows Registry | Not touched | Real `HKCU\Software\Classes` CLSID, ProgID, and `Implemented Categories` keys |
| Category enumeration | Bypassed | Real `CLSID_StdComponentCategoriesMgr` / `ICatInformation::EnumClassesOfCategories` + `ProgIDFromCLSID` |
| Object activation | Direct C++ instantiation | Real `CoGetClassObject(..., CLSCTX_LOCAL_SERVER)` → `IClassFactory::CreateInstance` → `QueryInterface(IID_IOPCServer)` |
| Process boundary | Same process, direct vtable calls | Same process (`CoRegisterClassObject` in-process), no `opcproxy.dll` RPC marshaling |

### What They Cover

- `LocalHostConnectsAndRunsFullDa20Lifecycle`: Full DA 2.0 discovery, activation, `get_status()`, `add_group()`, `add_item()`, `read()`, `enable_callback()` / `OnDataChange`, and `disable_callback()`.
- `MakeHostLocalhostAndLoopbackConnectOverDa30`: Verifies `make_host(L"localhost")` and `make_host(L"127.0.0.1")` resolve and connect through the DA 3.0 category (`IID_CATID_OPCDAServer30`).
- `Da20ServerIsNotMatchedWhenConnectingWithDa30`: Verifies that a server registered only under `IID_CATID_OPCDAServer20` connects under `DA_20` and fails with `REGDB_E_CLASSNOTREG` under `DA_30`.

### Remaining Gap

Because the mock server is still authored in this repository and runs inside the same process as the test binary, these tests do **not** exercise cross-process COM/RPC marshaling (`opcproxy.dll`), nor can they catch a shared misunderstanding of the OPC DA specification between client and mock.

---

## 3. Standalone Third-Party OPC DA Server Tests

Live server integration tests live in `tests/test_live_server.cpp` and are built into an opt-in executable, `libopc_live_tests` (`-DLIBOPC_BUILD_LIVE_TESTS=ON`). Notably, `libopc_live_tests` links **only against `libopc`'s public headers** (`include/opc/`), validating that external consumers have everything they need without reaching into `src/`.

### Server Setup in CI (LightOPC)

The `Live OPC DA Server (LightOPC)` job in `.github/workflows/ci.yml` runs on `windows-latest` and exercises `libopc` against a real, independent, out-of-process OPC DA 2.0 server:

1. **OPC Core Components (`opc-core-componentsx86.msi`)**: Installed silently via `msiexec /qn` to register the official 32-bit OPC Foundation proxy/stub DLLs (`opcproxy.dll`, `opccomn_ps.dll`) required by Windows COM to marshal OPC DA interfaces between separate processes.
2. **LightOPC sample server (`lopcsamp.exe`)**: Checked out from `Neo-T/OPCDASrvBasedOnLightOPC` at a pinned commit SHA and compiled from source as a Win32 executable via `.github/scripts/lightopc/CMakeLists.txt`.
3. **Out-of-process execution**: Registered with `lopcsamp.exe /r` (writing `LocalServer32` and OPC DA 1.0/2.0 categories via `ICatRegister`), launched in the background as a separate process (`lopcsamp.exe /daemon`), tested by `libopc_live_tests.exe` against ProgID `OPC.LightOPC-exe`, and then cleanly stopped and unregistered (`lopcsamp.exe /u`).

### What a Standalone Server Can Check (That Mocks Cannot)

- **True out-of-process COM/RPC marshaling**: Every call (`IOPCServer`, `IOPCGroupStateMgt`, `IOPCItemMgt`, `IOPCSyncIO`, `IConnectionPoint`, `IOPCDataCallback`) crosses a real Windows process boundary through `opcproxy.dll`. During callback registration, Windows COM probes `data_callback::QueryInterface` for standard marshaling interfaces (`IMarshal`, `IStdMarshalInfo`, etc.) and sets up a real RPC proxy/stub pair back into the client process.
- **Independent OPC DA 2.0 conformance**: `ConnectsAndReadsServerStatus` verifies `get_status()` against LightOPC's actual implementation (`OPC_STATUS_RUNNING`, version `3.2.1`, vendor `Sample OPC Server #9`) and confirms server-side `group_count` increments when adding a group and returns to `0` when the group is destroyed.
- **Real cross-process `VARIANT` payload marshaling**: `ReadsScalarStringAndArrayTagsFromCache` reads live tags of diverse OPC types over COM:
  - `zuzu` (`VT_R8`, continuously simulated, `OPC_QUALITY_GOOD`)
  - `lulu` (`VT_I2` = `78`, `OPC_QUALITY_GOOD`)
  - `quiet` (`VT_I2` = `1412`, `OPC_QUALITY_LAST_KNOWN` — verifies non-GOOD quality propagation)
  - `string` (`VT_BSTR` — plus deep-copy/move checks on the real marshaled `BSTR`)
  - `array` (`VT_ARRAY | VT_I4` — checks 1D `SAFEARRAY` bounds `[0..1]`, element values, and deep copy)
  - `Tree/qw/qq` (hierarchical item ID)
- **Asynchronous cross-process callbacks & MTA threading**: `ReceivesOutOfProcessDataChangeCallbacks` subscribes to `zuzu` via `enable_callback()`, waits for at least 3 distinct advancing `VT_R8` updates pushed by `lopcsamp.exe` onto COM MTA worker threads, and verifies clean cross-process `disable_callback()` / `Unadvise` teardown with zero leaked references.
- **Real server error & category semantics**: `HandlesErrorsAndMismatchedDaVersion` confirms `REGDB_E_CLASSNOTREG` when requesting `DA_30` from a DA 2.0-only server or an unknown ProgID, and confirms `item::read()` throws `opc_exception` when reading LightOPC's write-only tag (`wr-only`, which returns `S_FALSE` with per-item `OPC_E_BADRIGHTS`).

---

## Running Tests Locally

### Unit + Hermetic COM/Registry Tests (`libopc_tests`)

```powershell
cmake -S . -B build -A Win32 -DLIBOPC_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build --build-config Release --output-on-failure
```

To run only one tier or suite:

```powershell
# Only unit tests
.\build\tests\Release\libopc_tests.exe --gtest_filter=-ComIntegrationTest.*

# Only hermetic COM + Registry integration tests
.\build\tests\Release\libopc_tests.exe --gtest_filter=ComIntegrationTest.*
```

### Live Standalone OPC DA Server Tests (`libopc_live_tests`)

With any registered local OPC DA 2.0 server (and 32-bit OPC Core Components installed):

```powershell
cmake -S . -B build-live -A Win32 -DLIBOPC_BUILD_TESTS=ON -DLIBOPC_BUILD_LIVE_TESTS=ON
cmake --build build-live --config Release --target libopc_live_tests --parallel

# Defaults to OPC.LightOPC-exe; override LIBOPC_TEST_PROGID for another server
$env:LIBOPC_TEST_PROGID = "OPC.LightOPC-exe"
.\build-live\tests\Release\libopc_live_tests.exe --gtest_color=yes
```
