# EPCD

<p align="center">
  中文 · <a href="README.md">English</a>
</p>

EPCD（Error Plugins and Cross DLL）是 SKL 生态的错误身份层。它让错误身份独立于插件加载状态，并把错误行为与错误展示交给可选 Provider。

当前仓库实现了 **阶段一（核心值类型）** 和 **阶段二（静态错误域与 ABIX 错误类别 Provider）**，并包含 **阶段三（动态 Provider 生命周期）** 的核心实现。

- `EPCD::Core`：静态库，不依赖 ABIX 或 SICU；模板和 `constexpr` 值保留在头文件中，非模板实现位于 `src/`。
- `EPCD::Interface`：可选静态库，是 **ABIX Interface 适配层**，不是 ABIX 本身的实现。

## 当前 API

| 头文件                                  | 内容                                                                                                  |
| --------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| `SKL/EPCD/Core/Domain.h`                | `DomainId`、`ErrorValue`、owner 掩码、`DomainDescriptor`                                              |
| `SKL/EPCD/Core/Error.h`                 | `Error`、`make_error`、`uninitialized_error`；`Error` 永远表示失败                                    |
| `SKL/EPCD/Core/ErasedError.h`           | `ErasedError`、`ErasedDomain`、`ErasedDomainVTable`；进程内富错误中间层                               |
| `SKL/EPCD/Core/Status.h`                | `Status`；默认未初始化失败，成功必须显式 `Status::success()`                                          |
| `SKL/EPCD/Core/Result.h`                | `Result<T>`、`Result<void>`、`map`、`and_then`、`EPCD_TRY`、`EPCD_TRY_VOID`                           |
| `SKL/EPCD/Core/Condition.h`             | `GenericCondition`、`ErrorCondition`、`make_condition`                                                |
| `SKL/EPCD/Core/StaticDomain.h`          | `StaticErrorInfo`、`StaticDomainDescriptor`、`BasicError`、`BasicStatus`、`EPCD_DEFINE_STATIC_DOMAIN` |
| `SKL/EPCD/Core/CoreErrors.h`            | EPCD 自身的 `CoreError` 表                                                                            |
| `SKL/EPCD/Provider/ErrorCategory.h`     | ABI 安全的 Provider vtable、`ErrorCategoryRef`、`write_text`                                          |
| `SKL/EPCD/Provider/StaticCategory.h`    | `StaticCategory`，把静态域适配为 Provider ABI                                                         |
| `SKL/EPCD/Interface/ErrorCategory.h`    | ABIX `ErrorCategoryTraits`、方法表、`ErrorCategoryProxy`                                              |
| `SKL/EPCD/Interface/CategoryRegistry.h` | `CategoryRegistry`、`CategoryHandle`、模块绑定生命周期                                                |
| `SKL/EPCD/EPCD.h`                       | Core/Provider 汇总头                                                                                  |
| `SKL/EPCD/Interface/Interface.h`        | ABIX Interface 适配层汇总头                                                                           |

`EPCD::Core` 始终可用。`EPCD::Interface` 是 `STATIC` 目标，链接 `EPCD::Core` 并使用 ABIX 头文件；两者都通过 `find_package(EPCD CONFIG)` 导出。

### 源码布局

| 路径                      | 内容                              |
| ------------------------- | --------------------------------- |
| `include/SKL/EPCD/`       | 公开头文件、模板和 `constexpr` 值 |
| `src/SKL/EPCD/Provider/`  | 非模板 Provider 实现              |
| `src/SKL/EPCD/Interface/` | 非模板 ABIX Interface 适配实现    |

## 语义

- `Error` 是稳定的 `{ DomainId, ErrorValue }` 失败身份。它不持有 category 指针、字符串或 Provider 对象，插件卸载后仍可保存。`Error` **永远表示失败**：没有 `ok()`，也没有成功哨兵；默认构造和零初始化都是未初始化失败。
- 失败必须同时具有非零 `domain`、非 `domain::status` 的域，以及非零 `value`。`make_error(domain, 0)`、无 domain 或使用 `domain::status` 的输入都会归一化为未初始化失败，绝不会变成成功。
- 成功属于 `Status` / `Result<T>`：`Status{}` 是未初始化失败，`Status::success()` 是唯一的显式成功状态；`Result<T>` 携带 `T` 或 `Error`。成功状态使用保留的 `domain::status` 判别，因此零初始化、漏赋值和 C ABI 零填充都不会被误判为成功。
- `DomainId` 是 64 位掩码布局：4 位 owner、12 位 module、48 位 local。`0` 无效。EPCD 只拥有自身内置域，并预留 SKL 与 user 掩码；SKL 模块在 SKL 掩码内自行分配 module/local ID。EPCD 不维护 module ID 注册表，唯一性由 SKL 生态自行约定。保留的 owner 类型不是可移植身份。
- EPCD 不定义 SKL 模块错误表。每个 SKL 模块拥有自己的错误码、消息和条件映射；EPCD 只提供身份协议、静态域机制和 Provider 机制。
- `GenericCondition` 镜像 `std::errc` 条件集合，数值已经冻结。它始终属于 `domain::condition`，不依赖 Provider 是否加载。
- 未知或外部条件统一归类为 `GenericCondition::unknown`，绝不静默当成“无条件”。
- 跨域等价比较（`Error == ErrorCondition`）不属于值类型语义；它需要 category 映射。`ErrorCategoryRef::equivalent` 和 ABIX proxy 在有 Provider 时提供该能力。
- `DomainDescriptor::interface_hash` 是 64 位兼容标签，不是 ABIX 完整的 128 位 `InterfaceId`。ABIX 适配层在绑定时校验权威 ID 和方法签名；静态域表使用 0。

## DomainId 掩码

```text
63..60  owner kind：0 = EPCD，1 = SKL，2 = 用户/插件，3..7 未分配，8..15 保留
59..48  module id：12 位，由归属方分配
47..0   local domain id：48 位，由模块自己分配
```

常用常量：

```cpp
skl::epcd::domain::core;          // 1
skl::epcd::domain::condition;     // 2
skl::epcd::domain::std_compat;    // 3
skl::epcd::domain::diagnostic;    // 4
skl::epcd::domain::status;        // 5，保留的 Status 成功判别域，不是错误域

skl::epcd::skl_domain_mask;       // 0x1000'0000'0000'0000
skl::epcd::usr_domain_mask;       // 0x2000'0000'0000'0000
```

辅助函数：

```cpp
skl::epcd::make_skl_domain(module_id, local_id);
skl::epcd::make_usr_domain(module_id, local_id);
skl::epcd::domain_owner(id);
skl::epcd::domain_module(id);
skl::epcd::domain_local(id);
```

## 静态错误域

静态表不可变、无分配，并且可以从任意线程安全读取：

```cpp
#define EXAMPLE_ERRORS(X)                                             \
    X(address_in_use, 1, "Address already in use",                    \
      ::skl::epcd::GenericCondition::address_in_use)                  \
    X(timeout, 2, "Operation timed out",                              \
      ::skl::epcd::GenericCondition::timed_out)

EPCD_DEFINE_STATIC_DOMAIN(ExampleError,
    ::skl::epcd::make_skl_domain(0x001, 0x0001), "EXAMPLE", EXAMPLE_ERRORS);
```

module ID 和 local ID 由所属模块选择，上面的值仅作示例；EPCD 只预留 SKL 掩码。

宏会生成：

- `ExampleError` 枚举。
- `ExampleError_domain` 静态描述。
- 类型安全的 `make_error`、`default_condition`、`message`、`to_string`、`find_error` 重载。

错误表中的 `value` 不能为 0；宏会通过 `static_assert` 拒绝零值，因为 0 保留给 `Status` 的成功状态。消息是未翻译的英文 fallback；本地化文本属于 SICU。未知错误码映射到 `unknown`，不会映射到 `none`。

### Typed / erased 分层

静态域宏同时生成 typed 错误类型：

- `Type_error` / `Type_error_code`：`BasicError<Type_tag>`，只存 32-bit `ErrorValue`；
- `Type_status`：`BasicStatus<Type_tag>`，同样只存 32-bit；
- `make_basic_error(Type)` / `make_basic_status(Type)`；
- `erase()` 在 API/ABI 边界转换为 16B `Error` / `Status`。
- `erase_erased()` 转换为 16B 的进程内 `ErasedError`；`ErasedError::to_error()` 再转换为持久身份 `Error`。

`ErasedError` 是可选中间层：它保存 domain 指针 + `ErasedPayload`，可以承载运行时 domain 和指针 payload，但只在当前进程、当前对象生命周期内有效。它的 domain 指针不会进入 `Error`；持久化、跨 DLL、共享内存只使用 16B `Error`。

`BasicError` 的 domain 是编译期 tag，不占运行时空间：

```cpp
constexpr auto typed = make_basic_error(ExampleError::timeout);
static_assert(sizeof(typed) == 4);
static_assert(typed.domain_id == ExampleError_tag::id);
static_assert(typed == GenericCondition::timed_out);  // Core 内静态域比较，无需 Provider
const Error erased = typed.erase();                   // 16B 边界形式
```

`ErrorValue` 固定为 32-bit 枚举码，不是 payload；文件、行号、回溯等富上下文属于 `Diagnostic` 层。

### Result 的 monadic 操作

`Result<T>` 支持 `map` 和 `and_then`，失败时自动传播 `Error`：

```cpp
Result<int> parsed = parse(input);
Result<int> doubled = std::move(parsed).map([](int v) { return v * 2; });
Result<int> checked = std::move(doubled).and_then(check_range);
```

`Result<void>` 同样支持 `map` / `and_then`。

## Provider ABI

`ErrorCategoryVTable` 是固定布局的普通函数指针表，不包含 C++ 虚函数、STL 类型或分配器。必需入口为：

- `descriptor`
- `name`
- `message`
- `default_condition`
- `equivalent`

文本使用调用方提供的 UTF-8 缓冲区：

- 返回值是所需字节数，不含结尾 NUL；
- `capacity` 包含结尾 NUL；
- 传入空缓冲区或 `capacity == 0` 时只查询长度；
- 缓冲区不足时安全截断。

`ErrorCategoryRef::bind` 会校验 vtable 大小、版本、函数指针和域描述。非法 Provider 采用失败关闭：

- 文本查询返回 0；
- 条件变为 `unknown`；
- 等价比较返回 `false`。

`StaticCategory` 把 X-macro 静态表适配为同一 ABI，且不需要分配。

## Interface 适配层

头文件位于 `SKL/EPCD/Interface`，命名空间为 `skl::epcd::iface`。旧路径 `SKL/EPCD/ABIX` 和旧目标 `EPCD::ABIX` 已统一改为 `Interface` 命名，避免让人误以为 EPCD 实现了 ABIX。

`EPCD::Interface` 把 Provider ABI 的五个入口映射为 ABIX Interface 方法表（`ErrorCategoryTraits`）。它不是一个 ABIX 实现，而是 EPCD Provider 到 ABIX Interface 的适配器。

消费者可以：

- 通过 `InterfaceCatalog` 绑定。
- 直接绑定已发现的 ABIX 方法表。
- 使用 `ErrorCategoryProxy` 调用 `descriptor`、`name`、`message`、`default_condition` 和 `equivalent`。

绑定完成后，每次调用都是普通间接调用。Provider 对象或拥有它的模块 lease 必须比 proxy 活得更久；保存的 `Error` 不会让 Provider 保持存活。

## 注册表与生命周期

`CategoryRegistry<Capacity>` 把一个稳定 `DomainId` 映射到一个活动 Provider。注册机制**不是热更新机制**：

- `add` 拒绝重复域；没有 Provider 级替换接口。
- 错误域属于具体的 DLL 模块实例。替换错误 Provider 意味着卸载并重新加载整个 DLL。
- `add_static` 注册进程级静态域，例如 `CoreError`。
- `remove` 只停止未来查询，不使已有 handle 失效。
- `remove_module` 删除某个 ABIX `ModuleInstanceId` 拥有的全部域。
- `acquire` 返回 `CategoryHandle`；动态 Provider 的 handle 持有 `ModuleLease`，因此调用期间 DLL 不会被卸载。
- `describe(code, buffer, capacity)` 在一次调用中完成 acquire、查询和释放；Provider 不可用时回退到稳定的数字格式。

注册表锁从不在调用 Provider 代码或获取 lease 时持有；lease 在注册项复制完成、锁释放后获取。模块排空由 ABIX 负责：

```text
remove(domain) → begin_unload → wait_for_idle
```

超时会让模块保持 draining，而不是强制 unmap。

## ABI 布局

值类型通过编译期断言固定：

| 类型               | 大小 | 对齐 | 字段                                                                         |
| ------------------ | ---- | ---- | ---------------------------------------------------------------------------- |
| `Error`            | 16   | 8    | `domain` 偏移 0，`value` 偏移 8，尾部 4 字节填充                             |
| `Status`           | 16   | 8    | `domain` 偏移 0，`value` 偏移 8，尾部 4 字节填充                             |
| `ErrorCondition`   | 16   | 8    | `domain` 偏移 0，`value` 偏移 8，尾部 4 字节填充                             |
| `DomainDescriptor` | 24   | 8    | `domain` 偏移 0，`interface_hash` 偏移 8，`version` 偏移 16，`flags` 偏移 20 |

序列化时必须写入命名字段，而不是直接写对象表示，避免尾部填充进入身份。`Result<T>` 是头文件便利类型，不属于跨 DLL ABI；跨 DLL 边界应传 `Error` 或 `Status`。

## 构建

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

测试需要 Catch2 3。EPCD 作为顶层项目时默认生成安装规则（`EPCD_INSTALL=ON`）。

错误路径 benchmark 默认关闭；需要 Google Benchmark、GTest 和 Boost.Outcome：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build -j
```

详见 [`bench/README.md`](bench/README.md)；第一轮结果与分析见 [`docs/bench/README.md`](docs/bench/README.md)。

### 构建目标

- `EPCD::Core`：静态库，不依赖 ABIX，包含 Core/Provider 非模板实现。
- `EPCD::Interface`：静态库，链接 `EPCD::Core`，是 ABIX Interface 适配层。

### 运行时 profile

SKL 底层生态（ABIX、EPCD 及后续基础库）共享一个构建变量：

```sh
-DSKL_RUNTIME_PROFILE=stl   # 默认：允许 STL 同步/容器/variant
-DSKL_RUNTIME_PROFILE=c     # 无 STL 同步/容器：ABIX 使用 pthread/SRWLOCK

-DSKL_RUNTIME_NO_EXCEPTIONS=ON   # 默认：底层库以 -fno-exceptions 构建
-DSKL_RUNTIME_NO_RTTI=ON         # 默认：底层库以 -fno-rtti 构建
```

规则：

- `SKL_RUNTIME_PROFILE` 是**底层生态全局变量**，不是应用层变量。
- 任意底层组件设置它，都会覆盖同一构建树中的全部底层组件；不允许 ABIX 与 EPCD 使用不同的 profile。profile 在配置阶段解析，修改后需要重新配置并重建涉及的底层组件。
- 应用层使用自己的 profile 变量，在消费 SKL 时映射到 `SKL_RUNTIME_PROFILE`。
- `ABIX_RUNTIME_PROFILE=default|c` 仍作为兼容输入接受，但会被映射到 `SKL_RUNTIME_PROFILE`；`default` 等价于 `stl`。
- `EPCD::Core` 会继承 `SKL_EPCD_PROFILE_C` 或 `SKL_EPCD_USE_STL`；`c` profile 下 `Result<T>` 使用自定义 tagged union，不再包含 `<variant>`。
- `EPCD::Interface` 在 `c` profile 下还会导出 `SKL_ABIX_PROFILE_C` 并链接线程库。
- 安装版 ABIX 的 profile 已经固定；如果与 `SKL_RUNTIME_PROFILE` 不一致，配置会明确失败，要求重新构建 ABIX 或选择匹配的 profile。
- `c` profile 表示不使用 STL 同步/容器/variant，不等于纯 C；ABIX runtime 仍使用 `<atomic>` 等编译期/语言设施。
- `SKL_RUNTIME_NO_EXCEPTIONS` / `SKL_RUNTIME_NO_RTTI` 采用同样的全局传染规则；它们只作用于底层库目标，不会把 `-fno-exceptions` / `-fno-rtti` 强加给应用层或测试程序。

`EPCD::Interface` 默认启用。CMake 会先尝试查找已安装的 ABIX：

```cmake
find_package(ABIX 0.4.0 CONFIG QUIET COMPONENTS runtime)
```

如果未找到，则通过 `FetchContent` 从 GitHub 克隆 ABIX （默认 `https://github.com/Sukanle/ABIX.git`，tag `v0.4.0`）到 `dependencies/ABIX`，并以 runtime-only 模式加入工程。ABIX 的嵌套 MICS 子模块也会初始化，其 SSH URL 会先被改写为 HTTPS。该检出缓存在构建目录之外，后续配置直接复用，且不纳入 Git；需要重新拉取时删除 `dependencies/ABIX` （或整个目录）。该流程需要 Git 和访问 GitHub 的网络。

需要覆盖来源、版本或缓存位置时：

```sh
cmake -S . -B build \
  -DEPCD_ABIX_REPOSITORY=https://github.com/your/ABIX.git \
  -DEPCD_ABIX_TAG=main \
  -DEPCD_DEPENDENCIES_DIR=/path/to/dependencies
```

使用本地 ABIX 源码（离线）。该路径会被原地使用，不会复制到 `dependencies/`：

```sh
cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_ABIX=/path/to/ABIX
```

ABIX 工程会设置：

- `ABIX_BUILD_RUNTIME_ONLY=ON`
- `ABIX_INSTALL=OFF`
- 不构建 AMC、DLL variants、ABIX 测试、benchmarks 或 `ABIX::ABIX` 聚合目标。

只构建 Core：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DEPCD_BUILD_INTERFACE=OFF
```

安装示例：

```sh
cmake --install build --prefix /path/to/prefix
```

安装后的 `EPCD::Interface` 仍需要：

```cmake
find_package(EPCD CONFIG REQUIRED COMPONENTS Interface)
```

`EPCDConfig.cmake` 会自动解析 `ABIX::runtime`。安装包不会内嵌 ABIX 源码。

## 使用示例

```cpp
#include "SKL/EPCD/EPCD.h"

constexpr auto error = skl::epcd::make_error(
    skl::epcd::domain::usr_party_begin, 42);

static_assert(error.is_valid());

constexpr auto success = skl::epcd::Status::success();
static_assert(success.ok());

skl::epcd::Result<int> parse(bool fail) {
    if (fail) return error;
    return 42;
}

skl::epcd::Result<int> twice(bool fail) {
    EPCD_TRY(auto value, parse(fail));
    return value * 2;
}
```

动态 Provider 注册：

```cpp
#include "SKL/EPCD/Interface/Interface.h"

skl::epcd::iface::CategoryRegistry<64> registry;
registry.add_static(ExampleError_domain);

skl::epcd::iface::CategoryHandle handle;
if (registry.acquire(ExampleError_domain.descriptor.domain, handle)
    == skl::epcd::iface::CategoryStatus::ok) {
    char text[128] = {};
    handle.message(1, text, sizeof(text));
}
```

## 路线图

- 阶段三已完成：域注册、重复检测、`CategoryHandle` lease 与卸载安全的在途调用。
- 错误绑定所属 DLL，**不支持错误热更新**；替换整个 DLL 由 ABIX 负责排空。
- 阶段四：`std::error_code` / `std::error_condition` 适配。
- 阶段五：SICU 翻译集成。
- 阶段六：迁移 AMC 及其他 SKL 模块。

## 许可证

Apache License 2.0，详见 [`LICENSE`](LICENSE)。
