# AS-06 — C++20 development environment

[Issue #6](https://github.com/kazeed/amber-signal/issues/6)

The build produces the static library `amber_signal_dsp` and, with testing enabled, `amber_signal_dsp_tests`. Its sample-rate helper accepts finite, strictly positive values in hertz. Supported processing rates are a separate policy. The test links the compiled library and covers ordinary rates, zero, signed zero, a negative rate, infinities and NaN. Each mismatch returns a nonzero process status even in Release builds.

## Primary environment: Ubuntu 22.04 on WSL2

On a fresh Ubuntu 22.04 installation, install the Jammy system tools. GDB and pkg-config are optional for this build. The CMake minimum is 3.22 and the presets use schema version 3. Configuration uses no downloads and needs no plugin SDK. GCC 11 and Clang 14 both compiled the C++20 sources. [Ubuntu Jammy CMake package](https://packages.ubuntu.com/jammy/cmake) · [CMake 3.22 presets](https://cmake.org/cmake/help/v3.22/manual/cmake-presets.7.html)

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build clang clang-format clang-tidy gdb pkg-config
cd /home/joanm/dev/amber-signal
```

Jammy's default clang-format and clang-tidy packages select LLVM 14. Use the versioned `clang-format-14` and `clang-tidy-14` commands for the primary checks. LLVM major versions can change formatting decisions and available diagnostics. The additional Noble checks use LLVM 18 and are reported separately. [Jammy clang-format package](https://packages.ubuntu.com/jammy/clang-format) · [Jammy clang-tidy package](https://packages.ubuntu.com/jammy/clang-tidy)

## Build and test

Run from the checkout root. The presets generate sibling directories `../amber-signal-build/debug` and `../amber-signal-build/release` for the primary checkout. Both export compilation databases and enable testing. Compiler selection follows the CMake toolchain or environment at first configuration.

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

cmake --preset release
cmake --build --preset release
ctest --preset release
```

Both CTest presets print failing-test output and treat an empty test run as an error. For a fresh build in a controlled environment with a restricted project parent directory, or for a second compiler, choose a new writable build directory with `-B`. Native verification used the following fresh-directory commands:

```bash
build_root="$(mktemp -d /tmp/amber-signal-as06-native.XXXXXX)"

cmake --preset debug -B "$build_root/debug"
cmake --build "$build_root/debug" --verbose
ctest --test-dir "$build_root/debug" --output-on-failure --no-tests=error

cmake --preset release -B "$build_root/release"
cmake --build "$build_root/release" --verbose
ctest --test-dir "$build_root/release" --output-on-failure --no-tests=error
```

For a library-only build in a separate directory, run `cmake --preset debug -B ../amber-signal-build/library-only -DBUILD_TESTING=OFF` and then `cmake --build ../amber-signal-build/library-only`.

GCC and Clang builds enable `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`. The MSVC branch sets `/W4 /WX`. Warning flags are private to the library and test targets. The library's public CMake requirement is C++20, and both targets disable compiler language extensions.

## Formatting and static analysis

Run clang-format against the [version-controlled format configuration](../.clang-format). To apply formatting, replace `--dry-run --Werror` with `-i`. Run clang-tidy after configuring Debug so its compilation database exists. The [clang-tidy configuration](../.clang-tidy) promotes enabled project diagnostics to errors and filters header diagnostics to the project include directory. [ClangFormat 14 documentation](https://releases.llvm.org/14.0.0/tools/clang/docs/ClangFormat.html) · [Clang-Tidy 14 documentation](https://releases.llvm.org/14.0.0/tools/clang/tools/extra/docs/clang-tidy/index.html)

```bash
clang-format-14 --dry-run --Werror \
  src/include/amber_signal/dsp/sample_rate.hpp src/sample_rate.cpp tests/sample_rate_test.cpp

clang-tidy-14 -p ../amber-signal-build/debug \
  src/sample_rate.cpp tests/sample_rate_test.cpp
```

When using `-B` as above, substitute `"$build_root/debug"` for the clang-tidy database directory.

## Clean or regenerate

Use the build system to remove compiled output. To regenerate from scratch with CMake 3.22, start with a new binary directory as above. To reuse the default paths with empty caches, first verify they contain only generated build output, then remove those two directories and rerun the configure, build and test commands.

```bash
cmake --build --preset debug --target clean
cmake --build --preset release --target clean

# Optional full reset of just the two default build directories
rm -rf -- ../amber-signal-build/debug ../amber-signal-build/release
```

## Native verification: Ubuntu 22.04.1 WSL2

Ran directly in the primary checkout on x86-64 WSL2, kernel `6.18.58.1-microsoft-standard-WSL2`, using the owner-installed toolchain.

| Tool | Version executed | Ubuntu package version |
| --- | --- | --- |
| GCC `g++` | 11.4.0 | `g++-11 11.4.0-1ubuntu1~22.04.5` |
| Clang `clang++-14` | 14.0.0 | `clang-14 1:14.0.0-1ubuntu1.1` |
| CMake and CTest | 3.22.1 | `cmake 3.22.1-1ubuntu1.22.04.2` |
| Ninja | 1.10.1 | `ninja-build 1.10.1-1` |
| clang-format | 14.0.0 | `clang-format-14 1:14.0.0-1ubuntu1.1` |
| clang-tidy | 14.0.0 | `clang-tidy-14 1:14.0.0-1ubuntu1.1` |
| GDB | 12.1 | `gdb 12.1-0ubuntu1~22.04.2` |
| pkg-config | 0.29.2 | `pkg-config 0.29.2-1ubuntu3` |

| Check | Command executed | Outcome |
| --- | --- | --- |
| Fresh Debug configure | `cmake --preset debug -B "$build_root/debug"` | Passed in a new directory. |
| Debug build | `cmake --build "$build_root/debug" --verbose` | Passed with C++20 and warnings as errors. |
| Debug CTest | `ctest --test-dir "$build_root/debug" --output-on-failure --no-tests=error` | 1/1 passed. |
| Fresh Release configure | `cmake --preset release -B "$build_root/release"` | Passed in a new directory. |
| Release build | `cmake --build "$build_root/release" --verbose` | Passed with C++20 and warnings as errors. |
| Release CTest | `ctest --test-dir "$build_root/release" --output-on-failure --no-tests=error` | 1/1 passed. |
| Formatting | `clang-format-14 --dry-run --Werror src/include/amber_signal/dsp/sample_rate.hpp src/sample_rate.cpp tests/sample_rate_test.cpp` | Passed. |
| Static analysis | `clang-tidy-14 -p "$build_root/debug" src/sample_rate.cpp tests/sample_rate_test.cpp` | Passed with no project diagnostics. LLVM 14 emitted two filter-suppressed diagnostics for an unrecognized GCC warning pragma in the system libstdc++ headers. |
| Alternate compiler | `CXX=clang++-14 cmake --preset debug -B "$build_root/clang-debug"`, then `cmake --build "$build_root/clang-debug"` and `ctest --test-dir "$build_root/clang-debug" --output-on-failure --no-tests=error` | Configure and build passed. CTest passed 1/1. |

## Additional verification: Ubuntu 24.04.5 container on WSL2

The same checkout was mounted read-only and the external build directory was writable. The Ubuntu x86-64 image was pinned for this run to `ubuntu@sha256:b70dd3c4c01054b2d52f59986b17a9b070612a0a8eee1bc8a8dde885bd120e18`. It ran on the same WSL2 kernel with Noble package tools: GCC 13.3.0 (`g++-13 13.3.0-6ubuntu2~24.04.2`), CMake/CTest 3.28.3 (`cmake 3.28.3-1build7`), Ninja 1.11.1 (`ninja-build 1.11.1-2`), and clang-format/tidy 18.1.3 (respective packages `1:18.1.3-1ubuntu1`).

| Check | Command executed | Outcome |
| --- | --- | --- |
| Debug | `cmake --preset debug --fresh`, `cmake --build --preset debug --clean-first`, `ctest --preset debug` | Configure and build passed. CTest passed 1/1. |
| Release | `cmake --preset release --fresh`, `cmake --build --preset release --clean-first`, `ctest --preset release` | Configure and build passed. CTest passed 1/1. |
| Formatting | `clang-format-18 --dry-run --Werror src/include/amber_signal/dsp/sample_rate.hpp src/sample_rate.cpp tests/sample_rate_test.cpp` | Passed. |
| Static analysis | `clang-tidy-18 -p /source/amber-signal-build/debug src/sample_rate.cpp tests/sample_rate_test.cpp` | Passed with no diagnostics. |
| Library only | `cmake --preset debug --fresh -B /source/amber-signal-build/library-only -DBUILD_TESTING=OFF` then `cmake --build /source/amber-signal-build/library-only` | Static library built with testing disabled. |
| Failure propagation | `ctest --test-dir /source/amber-signal-build/negative-probe --output-on-failure --no-tests=error` | A disposable test copy with the zero-rate expectation deliberately reversed reported 1 failed test and exit status 8. The tracked test expectations were unchanged. |

An additional GCC AddressSanitizer and UndefinedBehaviorSanitizer build in the container passed 1/1 with leak detection disabled. Commands, with the container paths written relative to the checkout, were:

```bash
cmake --preset debug -B ../amber-signal-build/sanitized --fresh \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build ../amber-signal-build/sanitized
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir ../amber-signal-build/sanitized \
  --output-on-failure --no-tests=error
```

The Ubuntu 24.04 evidence comes from a container, and Windows/MSVC verification remains pending.
