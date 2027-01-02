libopc
======

[![Windows CI](https://github.com/dreamer-dead/libopc/actions/workflows/ci.yml/badge.svg)](https://github.com/dreamer-dead/libopc/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Simple Windows/C++ library for interaction with OPC servers through OPC COM interfaces.

## Prerequisites

- **OS:** Windows (target architecture is **Win32 / x86** — required by the 32-bit MIDL-generated OPC stubs in `include/opc/idl/` and `src/idl/` and 32-bit `OPCHANDLE`).
- **Compiler & SDK:** Visual Studio (MSVC with C++17 support) with:
  - **Desktop development with C++** workload (including the Windows SDK)
  - **C++ ATL for latest build tools (x86 & x64)** component (required for `<atlbase.h>` / `<atlcom.h>`)
- **Build tool:** [CMake](https://cmake.org/) 3.20 or newer.
- **Internet access (optional):** Required on the first configure when building tests (`LIBOPC_BUILD_TESTS=ON`) so CMake `FetchContent` can download GoogleTest (`v1.15.2`).

## Building with CMake

Configure for 32-bit Windows (`-A Win32`):

```powershell
cmake -S . -B build -A Win32
```

Build the library (and tests by default):

```powershell
# Release -> build/Release/libopc.lib
cmake --build build --config Release --parallel

# Debug -> build/Debug/libopcd.lib
cmake --build build --config Debug --parallel
```

To build only the static library without downloading or building GoogleTest:

```powershell
cmake -S . -B build -A Win32 -DLIBOPC_BUILD_TESTS=OFF
cmake --build build --config Release --parallel
```

To enable debug console logging (works in both Debug and Release builds via the `LIBOPC_DEBUG_LOG` macro):

```powershell
cmake -S . -B build -A Win32 -DLIBOPC_ENABLE_DEBUG_LOG=ON
cmake --build build --config Release --parallel
```

## Running Tests

`libopc` has a three-tier test suite (unit tests, hermetic COM + Registry integration tests, and optional live third-party OPC DA server tests) — see [docs/testing.md](docs/testing.md) for a full breakdown of what each layer covers and how to run the standalone server tests.

By default, `libopc_tests` runs both unit tests and hermetic COM + Registry integration tests with no third-party OPC DA server required:

Run all tests with CTest:

```powershell
ctest --test-dir build --build-config Release --output-on-failure
```

For Debug builds:

```powershell
ctest --test-dir build --build-config Debug --output-on-failure
```

You can also invoke the test executable directly (for example, to filter tests):

```powershell
.\build\tests\Release\libopc_tests.exe --gtest_filter=DaServerTest.*
```

## Code Formatting

C++ formatting is enforced via [`.clang-format`](.clang-format) (based on `Microsoft` style with Allman braces, left-aligned `*/&`, tab indentation, and `SortIncludes: Never` for Win32 header safety). Generated MIDL files in `include/opc/idl/` and `src/idl/` are excluded via local `.clang-format` files.

Install `clang-format` (version 23.1.x matches CI):

```bash
# macOS (Homebrew)
brew install clang-format

# Any platform (PyPI)
python3 -m pip install "clang-format==23.1.*"
```

Format all source and test files in-place:

```bash
find include src tests \( -path include/opc/idl -o -path src/idl \) -prune -o \( -name '*.hpp' -o -name '*.cpp' \) -print0 | xargs -0 clang-format -i
```

Check formatting without modifying files (same check as CI):

```bash
find include src tests \( -path include/opc/idl -o -path src/idl \) -prune -o \( -name '*.hpp' -o -name '*.cpp' \) -print0 | xargs -0 clang-format --dry-run --Werror
```

## Static Analysis (clang-tidy)

Static analysis is configured via [`.clang-tidy`](.clang-tidy) (`bugprone-*`, `clang-analyzer-*`, `performance-*`, `readability-*` including `snake_case` naming for local variables and data members with trailing `_` on private/protected members, and selected `modernize-*` checks with warnings treated as errors). MIDL-generated files in `include/opc/idl/` and `src/idl/` are excluded via local `.clang-tidy` files.

Because `libopc` depends on Win32/COM/ATL headers, run `clang-tidy` from a 32-bit Visual Studio Developer Command Prompt (`x86`) with Ninja and `LIBOPC_ENABLE_CLANG_TIDY=ON`:

```cmd
cmake -S . -B build-tidy -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DLIBOPC_BUILD_TESTS=OFF -DLIBOPC_ENABLE_CLANG_TIDY=ON
cmake --build build-tidy --parallel
```

## Continuous Integration

Every push to `master` and every pull request runs the Windows CI workflow ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)), which checks C++ formatting with `clang-format` on `ubuntu-latest`, runs `clang-tidy` static analysis on `windows-latest`, builds and tests both Win32 `Debug` and `Release` configurations (uploading `libopc*.lib` artifacts), and runs an end-to-end integration job against a real out-of-process LightOPC DA 2.0 server (`Live OPC DA Server (LightOPC)`).

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details.

The MIDL-generated OPC COM interface definitions in `include/opc/idl/` and `src/idl/` originate from the OPC Foundation IDL specifications.
