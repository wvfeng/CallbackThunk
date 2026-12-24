# CallbackThunk

[简体中文](README.md) · Windows · Linux · macOS · C++17 · MIT

[Download the latest release](https://github.com/wvfeng/CallbackThunk/releases/latest)

CallbackThunk binds a C++ member function or capturing lambda to a plain
function pointer. Use it with a callback API that accepts `R (*)(Args...)`
and has no place for a `void* user_data` argument.

## Quick start

Download the [source archive](https://github.com/wvfeng/CallbackThunk/releases/latest),
add `include/` to your header search path and enable C++17. Including the
headers directly selects the Static backend on all platforms. No library is required.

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

## Choosing a backend

| `CALLBACK_THUNK_BACKEND` | Implementation | Use case |
| --- | --- | --- |
| `AUTO` (default) | Native on Windows x64 with the MSVC ABI, Static elsewhere | Preserve the Windows behavior of v0.1 |
| `STATIC` | Header-only C++17 | Portable builds and processes that restrict dynamic code |
| `NATIVE` | Windows x64 static library | Many callbacks with the same signature in processes that allow dynamic code |

### Static capacity and lifetime

Static generates one ordinary function per slot at compile time. An atomic
pointer associates each slot with a callback. The default is **64 live callbacks
per signature**. Translation units in the same module share the pool for a
given signature and capacity. Different signatures or capacities have separate
pools. Larger capacities generate more functions.

```cpp
// Select Static for this callback even when CMake selects Native.
using Handler = callback_thunk::StaticCallback<int(int), 128>;
Handler handler([](int x) { return x + 1; });
int (*fn)(int) = handler.get();
```

Construction throws `std::length_error` when no slot is available. Destruction
releases the slot. **Never call a pointer after its owner is destroyed.** A new
callback may reuse that address. Slot allocation and release are synchronized.
Callers must still keep the target alive and wait for active calls to finish.
Static supports aggregate returns by value and requires no runtime code generation.

## CMake integration

Use CMake 3.21 or later and a C++17 compiler. There are no third-party
dependencies. For a source checkout under `third_party/CallbackThunk` use

```cmake
add_subdirectory(third_party/CallbackThunk)
target_link_libraries(my_app PRIVATE CallbackThunk::CallbackThunk)
```

Pass `-DCALLBACK_THUNK_BACKEND=STATIC` at configure time for a portable build
on any platform. For an installation or extracted binary ZIP, set
`CMAKE_PREFIX_PATH` to its root. The exported target carries the selected backend.

```cmake
find_package(CallbackThunk CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE CallbackThunk::CallbackThunk)
```

### Windows x64 Native packages

Choose a static library matching your application's MSVC runtime and build
configuration. To switch a header-only project to Native, link the CMake target above.

| Runtime | Debug | Release |
| --- | --- | --- |
| Dynamic | `/MDd` | `/MD` |
| Static | `/MTd` | `/MT` |

For a multi-configuration build, CMake defaults to the dynamic runtime. For
the static runtime, add `'-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>'`
to the PowerShell configure command for both the library and the application.
Use separate build and install directories for the two runtime families.

## Build and test

Run these commands from the source root to test Static on Windows, Linux or macOS.

```sh
cmake -S . -B build -DCALLBACK_THUNK_BACKEND=STATIC -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix out/install
```

The top-level build enables `BUILD_TESTING`, `CALLBACK_THUNK_BUILD_EXAMPLES`
and `CALLBACK_THUNK_INSTALL`. As a subdirectory, the project provides only
the library target by default.

To build Native on Windows with Visual Studio 2022 and create a local ZIP
containing Debug and Release, run these commands in PowerShell.

```powershell
cmake -S . -B build-native -G "Visual Studio 17 2022" -A x64 -DCALLBACK_THUNK_BACKEND=NATIVE
cmake --build build-native --config Debug
cmake --build build-native --config Release
cpack --config build-native/CPackConfig.cmake -C "Debug;Release" -B dist
```

## GitHub Actions

Pushing a tag or starting **Build and test** manually tests Static on Windows,
Linux and macOS and builds the four Windows x64 Native configurations above.
Each job runs CTest, installs the library and runs a standalone example against
the installation.

Tags matching `vX.Y.Z` or `X.Y.Z` publish to
[GitHub Releases](https://github.com/wvfeng/CallbackThunk/releases) after all
jobs for both backends succeed. The release job checks the tag's commit, the runtime in each
static library and the SHA-256 checksums for all four binary ZIPs. It uploads
only those ZIPs and their checksums. GitHub provides the **Source code** archives
in ZIP and tar.gz formats. Other tags and manual branch builds produce **Artifacts** only.

To publish an earlier successful tag build, run **Publish release** from the
default branch. Enter the **Build and test** run ID from its URL after `/runs/`.
Existing releases are left unchanged.

## Scope and implementation

- Both backends use ordinary function pointers with fixed argument lists.
  Native requires the default Windows x64 calling convention and returns
  `void`, references or scalars other than member pointers. Use Static for struct returns.
- Each Native callback owns a small piece of generated code and its own virtual memory
  allocation. Create it once and reuse the pointer. The page is writable during
  setup, then read-only and executable. Process policies that block dynamic code
  can prevent creation. If an API accepts a context pointer, a static function
  with that context avoids the allocation.
- Native appends a context argument to a typed C++ dispatcher. For zero to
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
