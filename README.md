libopc
======

[![Windows CI](https://github.com/dreamer-dead/libopc/actions/workflows/ci.yml/badge.svg)](https://github.com/dreamer-dead/libopc/actions/workflows/ci.yml)

Simple Windows/C++ library for interaction with OPC servers through OPC COM interfaces.

## Prerequisites

- **OS:** Windows (target architecture is **Win32 / x86** — required by the 32-bit MIDL-generated OPC stubs in `src/opc/` and 32-bit `OPCHANDLE`).
- **Compiler & SDK:** Visual Studio (MSVC with C++17 support) with:
  - **Desktop development with C++** workload (including the Windows SDK)
  - **C++ ATL for latest build tools (x86 & x64)** component (required for `<atlbase.h>` / `<atlcom.h>`)
- **Build tool:** [CMake](https://cmake.org/) 3.20 or newer.
- **Internet access (optional):** Required on the first configure when building tests (`LIBOPC_BUILD_TESTS=ON`) so CMake `FetchContent` can download GoogleTest (`v1.15.2`).

## Building with CMake

> **Note:** The repository already contains a legacy Visual Studio solution in `build/`, so use a separate out-of-source directory such as `out/build`.

Configure for 32-bit Windows (`-A Win32`):

```powershell
cmake -S . -B out/build -A Win32
```

Build the library (and tests by default):

```powershell
# Release -> out/build/Release/libopc.lib
cmake --build out/build --config Release --parallel

# Debug -> out/build/Debug/libopcd.lib
cmake --build out/build --config Debug --parallel
```

To build only the static library without downloading or building GoogleTest:

```powershell
cmake -S . -B out/build -A Win32 -DLIBOPC_BUILD_TESTS=OFF
cmake --build out/build --config Release --parallel
```

## Running Tests

The test suite uses GoogleTest with real Win32 COM initialization and in-process mock OPC COM objects, so no third-party OPC DA server needs to be installed.

Run all tests with CTest:

```powershell
ctest --test-dir out/build --build-config Release --output-on-failure
```

For Debug builds:

```powershell
ctest --test-dir out/build --build-config Debug --output-on-failure
```

You can also invoke the test executable directly (for example, to filter tests):

```powershell
.\out\build\tests\Release\libopc_tests.exe --gtest_filter=DaServerTest.*
```

## Continuous Integration

Every push to `master` and every pull request runs the Windows CI workflow ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)) on `windows-latest`, building and testing both Win32 `Debug` and `Release` configurations and uploading the resulting `libopc*.lib` static libraries as workflow artifacts.
