# CallbackThunk

[简体中文](README.md) · Windows x64 · C++17 · MIT

[Download the latest release](https://github.com/wvfeng/CallbackThunk/releases/latest)

CallbackThunk binds a C++ member function or capturing lambda to a plain
function pointer. Use it with a callback API that accepts `R (*)(Args...)`
and has no place for a `void* user_data` argument.

## Quick start

```cpp
#include <callback_thunk/callback.hpp>

struct Offset {
    int value;
    int apply(int x) const { return x + value; }
};

int run(int (*fn)(int)) { return fn(5); }

int main()
{
    const Offset offset{7};
    callback_thunk::Callback add(&offset, &Offset::apply);
    callback_thunk::Callback<int(int)> scale([factor = 3](int x) { return factor * x; });

    return run(add.get()) == 12 && run(scale.get()) == 15 ? 0 : 1;
}
```

The [sorting example](examples/sort.cpp) passes a stateful comparator to
`std::qsort`. Use an explicit signature for lambdas and overloaded methods.

**Keep the callback and the bound object alive until the last call finishes.**
The pointer returned by `get()` borrows the callback's entry point. For an
asynchronous API, unregister it and wait for pending calls before destroying
either object. The callable is stored in a `std::function`. An object passed
by pointer, or captured by reference, remains the caller's responsibility.
The caller must synchronize concurrent access to shared state.

## CMake integration

Use CMake 3.21 or later and an x64 MSVC toolchain. There are no third-party
dependencies. For a source checkout under `third_party/CallbackThunk` use

```cmake
add_subdirectory(third_party/CallbackThunk)
target_link_libraries(my_app PRIVATE CallbackThunk::CallbackThunk)
```

For an installation or the extracted binary ZIP, set `CMAKE_PREFIX_PATH` to
the directory containing `include` and `lib`. Then use

```cmake
find_package(CallbackThunk CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE CallbackThunk::CallbackThunk)
```

Choose a binary package matching your application's MSVC runtime and build
configuration. Each package contains a static CallbackThunk library. The
runtime flag controls how the C/C++ runtime is linked.

| Runtime | Debug | Release |
| --- | --- | --- |
| Dynamic | `/MDd` | `/MD` |
| Static | `/MTd` | `/MT` |

For a multi-configuration build, CMake defaults to the dynamic runtime. For
the static runtime, add `'-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>'`
to the PowerShell configure command for both the library and the application.
Use separate build and install directories for the two runtime families.

## Build and test

Run these commands in PowerShell from the source root with the Visual Studio
C++ desktop workload installed.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix out/install
```

The top-level build enables `BUILD_TESTING`, `CALLBACK_THUNK_BUILD_EXAMPLES`
and `CALLBACK_THUNK_INSTALL`. As a subdirectory, the project builds only the
library by default.

To create source and binary ZIPs with SHA-256 checksums, build Release as
above and run the following with CMake 3.25 or later.

```powershell
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
cpack --config build/CPackSourceConfig.cmake -B dist
cpack --config build/CPackConfig.cmake -C "Debug;Release" -B dist
```

## GitHub Actions

Pushing a tag such as `v0.1.0` runs the four Windows x64 builds in the table
above. You can also start the workflow manually. Each job runs CTest, installs
the library and builds a standalone example against the installation.

Tags matching `vX.Y.Z` or `X.Y.Z` publish to
[GitHub Releases](https://github.com/wvfeng/CallbackThunk/releases) after all
four jobs succeed. The release job checks the tag's commit, the runtime in each
static library and the SHA-256 checksums for all four binary ZIPs. It uploads
only those ZIPs and their checksums. GitHub provides the **Source code** archives
in ZIP and tar.gz formats. Other tags and manual branch builds produce **Artifacts** only.

To publish an earlier successful tag build, run **Publish release** from the
default branch. Enter the **Windows x64** run ID from its URL after `/runs/`.
Existing releases are left unchanged.

## Scope and implementation

- The default Windows x64 calling convention is required. Variadic functions,
  `__vectorcall`, x86 and ARM64 are unsupported. Return `void`, a reference,
  or a scalar other than a member pointer. Use an output parameter for structs.
- Each callback owns a small piece of generated code and its own virtual memory
  allocation. Create it once and reuse the pointer. The page is writable during
  setup, then read-only and executable. Process policies that block dynamic code
  can prevent creation. If an API accepts a context pointer, a static function
  with that context avoids the allocation.
- The thunk appends a context argument to a typed C++ dispatcher. For zero to
  three arguments it uses a spare argument register and a tail jump. For four
  or more it builds an aligned stack frame and registers unwind information.
  The frame is limited to 510 input arguments. See Microsoft's
  [x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention)
  and [unwind format](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64).
- Null objects, null member pointers and empty callables throw
  `std::invalid_argument`. Handle exceptions inside callbacks passed to C APIs.
  The wrapper cannot be copied or moved, and temporary wrappers cannot export pointers.

## Migrating from DelegateStaticLib

Keep `#include <Delegate.hpp>`, `Delegate<int, int> cb(&object, &Type::method)`,
`cb.ToFunc()` and implicit conversion on named objects. Link the new CMake target
and recompile. The global `Delegate<R, Args...>` alias maps to
`callback_thunk::Callback<R(Args...)>`. The internal `IGenerateThunk` interface
has been removed.

## License

[MIT](LICENSE.txt) © 2025–2026 wvfeng
