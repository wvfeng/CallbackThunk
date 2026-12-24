# CallbackThunk

[English](README.en.md) · Windows · Linux · macOS · C++17 · MIT

[下载最新版本](https://github.com/wvfeng/CallbackThunk/releases/latest)

当接口只接受 `R (*)(Args...)` 函数指针，又没有 `void* user_data` 参数时，
可以用 CallbackThunk 传入绑定了对象的 C++ 成员函数，或者带捕获的 Lambda。

## 快速上手

下载[源码](https://github.com/wvfeng/CallbackThunk/releases/latest)，将 `include/` 加入
头文件搜索路径并启用 C++17。直接使用头文件时，三个平台都使用 Static 后端，无需链接库。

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

成员函数可自动推导签名。使用 Lambda 或重载成员函数时，请显式指定签名。
[排序示例](examples/sort.cpp) 展示了如何将带排序方向的成员函数传给 `std::qsort`。

**回调对象和绑定的实例都要存活到最后一次调用结束。** `get()` 返回的函数指针
依赖当前回调对象。异步接口需要先注销回调，等待正在执行的调用结束，再销毁对象。
库用 `std::function` 保存可调用对象。通过指针绑定的实例、按引用捕获的变量仍由调用方管理。
如果多个线程会同时调用回调，请自行同步对共享状态的访问。

## 选择后端

| CMake 选项 `CALLBACK_THUNK_BACKEND` | 实现 | 适用场景 |
| --- | --- | --- |
| `AUTO`（默认） | Windows x64 MSVC ABI 使用 Native，其他平台使用 Static | 保留 v0.1 的 Windows 行为 |
| `STATIC` | 纯 C++17，仅头文件 | 跨平台项目、限制动态代码的环境 |
| `NATIVE` | Windows x64 原生静态库 | 同一签名需要大量回调，且进程允许动态代码 |

### Static 的容量与生命周期

Static 在编译期为每个槽位生成一个普通函数，运行时用原子指针把槽位关联到回调。
每种函数签名默认允许 **64 个同时存活的回调**。相同签名和容量的回调在同一程序模块的
不同编译单元中共享槽位。不同签名、不同容量各自独立。容量越大，生成的函数越多。

```cpp
// 即使 CMake 选择了 Native，也可以只对某个回调显式使用 Static。
using Handler = callback_thunk::StaticCallback<int(int), 128>;
Handler handler([](int x) { return x + 1; });
int (*fn)(int) = handler.get();
```

没有空闲槽位时，构造函数抛出 `std::length_error`。回调对象析构后释放槽位，
后续回调可能复用同一函数地址。**请勿保存或调用已销毁回调的函数指针**，否则可能误调
新对象。槽位的申请和释放支持并发，调用方仍需保证对象存活并等待正在执行的调用结束。
Static 支持按值返回结构体，无需运行时生成机器码。

## 接入 CMake

需要 CMake 3.21 或更高版本及支持 C++17 的编译器，无第三方依赖。
将源码放在 `third_party/CallbackThunk` 后，可以直接加入现有工程。

```cmake
add_subdirectory(third_party/CallbackThunk)
target_link_libraries(my_app PRIVATE CallbackThunk::CallbackThunk)
```

在配置命令中加上 `-DCALLBACK_THUNK_BACKEND=STATIC` 可在所有平台统一使用 Static。
如果已执行安装或解压了二进制包，将 `CMAKE_PREFIX_PATH` 指向安装根目录。
导出的 CMake 目标会传递构建时选择的后端。

```cmake
find_package(CallbackThunk CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE CallbackThunk::CallbackThunk)
```

### Windows x64 Native 二进制包

使用 Native 时请选择与应用的 MSVC 运行库和构建配置一致的静态库。
直接使用头文件的项目如需迁移到 Native，请链接上面的 CMake 目标。

| 运行库链接方式 | Debug | Release |
| --- | --- | --- |
| 动态 | `/MDd` | `/MD` |
| 静态 | `/MTd` | `/MT` |

使用 Visual Studio 多配置生成器时，CMake 默认选择动态运行库。如需静态运行库，
在库和应用的 PowerShell 配置命令中都加上
`'-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded$<$<CONFIG:Debug>:Debug>'`。
两种运行库请分别使用独立的构建目录和安装目录。

## 构建与测试

在源码根目录执行以下命令，可以在 Windows、Linux 或 macOS 构建并测试 Static。

```sh
cmake -S . -B build -DCALLBACK_THUNK_BACKEND=STATIC -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix out/install
```

独立构建时默认开启 `BUILD_TESTING`、`CALLBACK_THUNK_BUILD_EXAMPLES` 和
`CALLBACK_THUNK_INSTALL`。通过 `add_subdirectory` 接入时默认只提供库目标。

要在 Windows 上用 Visual Studio 2022 构建 Native 并生成包含 Debug 和 Release 的
本地 ZIP 包，可在 PowerShell 中运行以下命令。

```powershell
cmake -S . -B build-native -G "Visual Studio 17 2022" -A x64 -DCALLBACK_THUNK_BACKEND=NATIVE
cmake --build build-native --config Debug
cmake --build build-native --config Release
cpack --config build-native/CPackConfig.cmake -C "Debug;Release" -B dist
```

## GitHub Actions

推送标签或手动运行 **Build and test**，会执行 Windows、Linux、macOS 的 Static 测试和
上表的四种 Windows x64 Native 构建。每个任务都会执行 CTest、安装库，并用安装后的
包编译和运行独立示例。

推送 `vX.Y.Z` 或 `X.Y.Z` 格式的版本标签后，两个后端的任务全部成功才会自动发布到
[GitHub Releases](https://github.com/wvfeng/CallbackThunk/releases)。发布前会验证标签对应的提交、
静态库的运行库类型和四份二进制 ZIP 的 SHA-256 校验值。
工作流只上传这四份二进制包及其校验文件。源码可从 GitHub 自动生成的 **Source code**
下载，提供 ZIP 和 tar.gz 两种格式。其他标签和分支的手动构建仅保留 **Artifacts**。

需要补发历史版本时，在默认分支手动运行 **Publish release**，填写成功的 **Build and test**
标签构建的运行编号（构建页面网址中 `/runs/` 后面的数字）。已有 Release 会保留原样。

## 支持范围与实现

- 两种后端都使用具有固定参数列表的普通函数指针。Native 仅支持 Windows x64 默认调用约定，
  返回值支持 `void`、引用及成员指针以外的标量。返回结构体时可以使用 Static。
- Native 为每个回调独立分配虚拟内存，用于存放运行时生成的跳转代码。建议创建一次，多次复用。
  生成时内存可写，完成后切换为只读可执行。如果进程限制动态代码，创建回调可能失败。
  接口若支持上下文指针，直接搭配静态函数即可省去这次分配。
- Native 在原始参数末尾追加上下文指针，由 C++ 分发函数完成实际调用。
  0 至 3 个参数时使用空闲参数寄存器并尾跳转，4 个及以上参数时创建对齐的栈帧并注册
  栈展开信息。为限制栈帧大小，最多支持 510 个输入参数。实现参考微软的
  [x64 调用约定](https://learn.microsoft.com/zh-cn/cpp/build/x64-calling-convention)
  和 [x64 异常处理](https://learn.microsoft.com/zh-cn/cpp/build/exception-handling-x64)。
- 空实例指针、空成员函数指针和空可调用对象会触发 `std::invalid_argument`。
  传给 C 接口的回调应在内部处理异常。回调对象不可复制或移动，临时对象不能导出函数指针。

## 从 DelegateStaticLib 迁移

旧代码仍可使用 `#include <Delegate.hpp>`、`Delegate<int, int> cb(&object, &Type::method)`、
`cb.ToFunc()` 和具名对象的隐式转换。链接新的 CMake 目标后重新编译即可。
全局别名 `Delegate<R, Args...>` 对应 `callback_thunk::Callback<R(Args...)>`。
内部接口 `IGenerateThunk` 已移除。

## 许可证

[MIT](LICENSE.txt) © 2025–2026 wvfeng
