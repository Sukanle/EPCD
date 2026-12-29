# EPCD

<p align="center">
  中文 · <a href="README.md">English</a>
</p>

EPCD（Error Plugins and Cross DLL）是 SKL 生态的错误身份层。它让错误身份独立于插件加载状态，并把错误行为与错误展示交给可选 Provider。

当前仓库实现了 **阶段一（核心值类型）** 和 **阶段二（静态错误域与 ABIX 错误类别 Provider）**，并包含 **阶段三（动态 Provider 生命周期）** 的核心实现。

分层：

- **稳定 C ABI**：`skl.epcd.capi`（provider / text / category ref）和 `skl.epcd.interface-capi`（registry / handle）是共享库，只导出 `epcd_*`。
- **C++ 便利层**：`skl.epcd` 与 `skl.epcd.interface` 包提供值类型、模板、静态域宏和薄包装；注册表、provider 分派、文本和租约逻辑下沉到 C ABI 实现。
- **宏层**：`skl.epcd.macros` 提供唯一的宏头 `SKL/EPCD/Macros.h`；宏只能在 `import skl.epcd` 之后使用。

## 当前 API

`mcpp` 分支是 C++23 模块线；`main` 分支保留旧的 CMake/C++17 头文件线。

| 模块 / 头文件                         | 内容                                                                                            |
| ------------------------------------- | ----------------------------------------------------------------------------------------------- |
| `import skl.epcd;`                    | `DomainId`、`ErrorValue`、`Error`、`Status`、`Result`、`ErrorCondition`、静态域、Provider ABI   |
| `import skl.epcd.interface;`          | ABIX `ErrorCategoryTraits`、`ErrorCategoryProxy`、`CategoryRegistry`；同时 re-export `skl.epcd` |
| `#include <SKL/EPCD/Macros.h>`        | `EPCD_DEFINE_STATIC_DOMAIN`、`EPCD_TRY`、`EPCD_TRY_VOID` 等宏；使用前必须先 `import skl.epcd`   |
| `#include <SKL/EPCD/CABI/Category.h>` | 稳定 C ABI：`epcd_*` provider/text/category ref                                                 |
| `#include <SKL/EPCD/CABI/Registry.h>` | 稳定 C ABI：`epcd_registry_*` / `epcd_category_handle_*`                                        |

包与模块：

| 包                        | 模块                    | 说明                                                                |
| ------------------------- | ----------------------- | ------------------------------------------------------------------- |
| `skl.epcd.capi`           | 无模块                  | 稳定 C ABI 共享库：文本、provider 分派、category ref、静态 provider |
| `skl.epcd.interface-capi` | 无模块                  | 稳定 C ABI 共享库：registry 与 category handle                      |
| `skl.epcd`                | `skl.epcd`              | C++ 便利层：值类型、静态域与 Provider 薄包装，ABIX-free             |
| `skl.epcd.interface`      | `skl.epcd.interface`    | ABIX Interface 适配层；注册表薄包装                                 |
| `skl.epcd.macros`         | 无模块                  | 唯一的纯宏头 `SKL/EPCD/Macros.h`                                    |
| `skl.epcd.test.support`   | `skl.epcd.test.support` | mtest benchmark 兼容层与共享 workload                               |

源码布局：

| 路径                                        | 内容                                                                |
| ------------------------------------------- | ------------------------------------------------------------------- |
| `packages/epcd/modules/`                    | `skl.epcd` 模块与分区（domain / error / result / static_domain 等） |
| `packages/epcd/src/`                        | 非模板实现单元（`module skl.epcd;`）                                |
| `packages/interface/modules/`               | `skl.epcd.interface` 模块与分区（adapter / registry）               |
| `packages/interface/src/`                   | 非模板适配实现单元                                                  |
| `packages/capi/`                            | C ABI 头文件与 provider/text/ref/static 实现（`epcd_*`）            |
| `packages/interface-capi/`                  | C ABI registry/handle 实现（`epcd_registry_*`）                     |
| `packages/macros/include/SKL/EPCD/Macros.h` | 宏注册辅助与传播宏                                                  |
| `packages/*/tests/`                         | mtest 测试程序                                                      |

## 语义

- `Error` 是稳定的 `{ DomainId, ErrorValue }` 失败身份。它不持有 category 指针、字符串或 Provider 对象，插件卸载后仍可保存。`Error` **永远表示失败**：没有 `ok()`，也没有成功哨兵；默认构造和零初始化都是未初始化失败。
- 失败必须同时具有非零 `domain`、非 `domain::status` 的域，以及非零 `value`。`make_error(domain, 0)`、无 domain 或使用 `domain::status` 的输入都会归一化为未初始化失败，绝不会变成成功。
- 成功属于 `Status` / `Result<T>`：`Status{}` 是未初始化失败，`Status::success()` 是唯一的显式成功状态；`Result<T>` 携带 `T` 或 `Error`。成功状态使用保留的 `domain::status` 判别，因此零初始化、漏赋值和 C ABI 零填充都不会被误判为成功。
- `DomainId` 是 64 位掩码布局：4 位 owner、12 位 module、48 位 local。`0` 无效。owner `0` 属于 EPCD，owner `1` 属于 SKL，owner `2..15` 是用户自定义命名空间；EPCD 不分配具体用户 owner。各命名空间自行分配 module/local ID，唯一性由所属 owner 生态约定。EPCD 以完整数值确定身份并记录它，不校验错误码的来源。
- EPCD 不定义 SKL 模块错误表。每个 SKL 模块拥有自己的错误码、消息和条件映射；EPCD 只提供身份协议、静态域机制和 Provider 机制。
- `GenericCondition` 镜像 `std::errc` 条件集合，数值已经冻结。它始终属于 `domain::condition`，不依赖 Provider 是否加载。
- 未知或外部条件统一归类为 `GenericCondition::unknown`，绝不静默当成“无条件”。
- 跨域等价比较（`Error == ErrorCondition`）不属于值类型语义；它需要 category 映射。`ErrorCategoryRef::equivalent` 和 ABIX proxy 在有 Provider 时提供该能力。
- `DomainDescriptor::interface_hash` 是 64 位兼容标签，不是 ABIX 完整的 128 位 `InterfaceId`。ABIX 适配层在绑定时校验权威 ID 和方法签名；静态域表使用 0。

## DomainId 掩码

```text
63..60  owner：0 = EPCD，1 = SKL，2..15 = 用户自定义
59..48  module id：12 位，由所属 owner 命名空间分配
47..0   local domain id：48 位，由模块自己分配
```

常用常量：

```cpp
skl::epcd::owner_epcd;            // 0
skl::epcd::owner_skl;             // 1
skl::epcd::owner_user_begin;      // 2
skl::epcd::owner_user_end;        // 15

skl::epcd::domain::core;          // 1
skl::epcd::domain::condition;     // 2
skl::epcd::domain::diagnostic;    // 4
skl::epcd::domain::status;        // 5，保留的 Status 成功判别域，不是错误域

skl::epcd::skl_domain_mask;       // 0x1000'0000'0000'0000
```

辅助函数：

```cpp
skl::epcd::make_skl_domain(module_id, local_id);              // owner 1
skl::epcd::make_user_domain(owner, module_id, local_id);      // owner 2..15
skl::epcd::is_epcd_domain(id);
skl::epcd::is_skl_domain(id);
skl::epcd::is_user_domain(id);
skl::epcd::is_allocatable_domain(id);                         // SKL 与用户 owner
skl::epcd::domain_owner(id);
skl::epcd::domain_module(id);
skl::epcd::domain_local(id);
```

`make_user_domain` 在 owner 不属于 `2..15` 时返回 `invalid_domain`，用于避免正常构造时误入 EPCD/SKL 命名空间；它不是来源或权限校验。具体 owner 分配属于生态约定；不同来源使用相同数值的 `DomainId` 会被视为同一个错误身份。

### 从 0.2.1 迁移

删除了 `owner_usr`、`owner_reserved`、`usr_domain_mask`、`reserved_domain_mask`、`make_usr_domain`、`is_usr_party_domain`、`is_skl_party_domain` 和 `is_reserved_domain`。原来 owner 2 的构造改为 `make_user_domain(2, module_id, local_id)`，分类改用 `is_skl_domain` / `is_user_domain`。owner `8..15` 现在是普通用户命名空间，不再保留。二进制布局和 descriptor 版本不变；这是以 0.3.0 发布的源码不兼容 API 修订。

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

module ID 和 local ID 由所属模块选择，上面的值仅作示例；EPCD 提供身份布局与构造辅助，不校验归属。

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

`skl.epcd.interface` 把 Provider ABI 的五个入口映射为 ABIX Interface 方法表（`ErrorCategoryTraits`）。它不是一个 ABIX 实现，而是 EPCD Provider 到 ABIX Interface 的适配器。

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

需要 `mcpp` 2026.12.29.1 或更新版本（C++23 模块工具链）；Form A 归档内的路径依赖依赖该版本的修复，`cxx_runtime` 由构建根决定也依赖该版本。ABIX 0.7.1 与 MICS 0.1.3 默认从 mcpp 包索引解析，无需并排检出其他仓库：

```sh
mcpp build --workspace
mcpp test --workspace
```

本地 ABIX/MICS 开发必须显式选择：在根 `mcpp.toml` 的 `[workspace.dependencies]` 中把默认版本条目替换为指向本仓库旁边检出路径的覆盖条目，并保留 `override = true`：

```toml
[workspace.dependencies]
skl.abix.error = { path = "../ABIX/packages/error", override = true }
skl.abix.interface = { path = "../ABIX/packages/interface", override = true }
skl.abix.model = { path = "../ABIX/packages/model", override = true }
skl.mics = { path = "../MICS/packages/mics", override = true }
```

`override = true` 会让依赖图中的所有请求统一使用同一声明。当多个仓库依赖 ABIX 时（例如 AMC 同时依赖 EPCD 和 ABIX，而 EPCD 又依赖 ABIX），包清单只声明普通的索引版本，由消费方工作区选择同一份本地检出或同一个索引版本，避免拉取多个同样版本。

`mcpp` 分支不再维护 `CMakeLists.txt`、`cmake/`、`include/`、`src/` 或 `test/`；旧的 CMake/C++17 消费方式保留在 `main` 分支。

### 包与目标

- `skl.epcd.capi`：共享 C ABI 库，导出 `epcd_*`；包含 C 头文件、provider/text/category ref 和静态 provider 实现。
- `skl.epcd.interface-capi`：共享 C ABI 库，导出 `epcd_registry_*` / `epcd_category_handle_*`；内部使用 ABIX 模块管理 lease。
- `skl.epcd`：静态 C++ 模块库，链接 `skl.epcd.capi`；依赖闭包内没有 ABIX。
- `skl.epcd.interface`：静态 C++ 模块库，链接 `skl.epcd.interface-capi`；依赖 `skl.abix.interface`、`skl.abix.error`、`skl.abix.model` 和 `skl.mics`。
- `skl.epcd.macros`：纯宏头；通过 `include_dirs` 传递 `<SKL/EPCD/Macros.h>`。
- `skl.epcd.test.support`：mtest benchmark 兼容层与共享 workload。

### 宏与 import 顺序

宏头只包含 `#define`，所有宏展开都引用模块导出的名字。推荐写法：

```cpp
module;
#include <SKL/EPCD/Macros.h>

export module my.errors;
import skl.epcd;
import skl.epcd.interface;   // 仅使用注册辅助宏时需要

export namespace my::errors {
EPCD_DEFINE_STATIC_DOMAIN(ExampleError,
    ::skl::epcd::make_skl_domain(0x001, 0x0001), "EXAMPLE", EXAMPLE_ERRORS);
}
```

`EPCD_TRY` / `EPCD_TRY_VOID` 同样要求先 `import skl.epcd`。去掉该 import 后，宏使用处会编译失败；这是 C++ 模块能提供的“顺序约束”。

### 运行时 profile

mcpp 主线默认使用 stl profile，模块接口保持异常中立。`SKL_EPCD_PROFILE_C` （`Result<T>` 的 tagged union 分支）和 `-fno-exceptions` / `-fno-rtti` 属于独立的底层变体构建：同一构建树中的 ABIX 与 EPCD 必须使用同一 profile，且不与 mtest 默认矩阵混用。

### C++ 运行时契约

共享 C ABI 库故意不声明 `cxx_runtime`。自 mcpp 2026.12.29.1 起，该键只从构建根读取（mcpp#1168）：程序声明它加载的所有共享库的契约，库自身的声明只在该库作为构建根时生效。在 macOS 上与 EPCD 共享系统 libc++ 的消费方只需为整个构建声明一次：

```toml
[target.'cfg(os = "macos")']
cxx_runtime = "host-coupled"
```

在适用格式默认值的平台上，同一份 EPCD 共享库会按消费方根契约构建为 self-contained、toolchain-coupled 或 host-coupled，而不是按写死在库清单里的契约构建。

### C ABI 示例

```c
#include <SKL/EPCD/CABI/Registry.h>

epcd_registry *registry = epcd_registry_create(8);
epcd_category_handle *handle = NULL;
epcd_registry_add_static(registry, &my_domain);
epcd_registry_acquire(registry, my_domain.descriptor.domain, &handle);
char text[64];
epcd_category_handle_message(handle, 1, text, sizeof(text));
epcd_category_handle_release(handle);
epcd_registry_destroy(registry);
```

C ABI 的共享库只发布 `epcd_*`；mcpp 按目标名命名（工作区内为 `libcapi.so` / `libinterface-capi.so`，作为依赖消费时为带包名的限定文件名）；C++ 模块只是这些函数的薄包装。

资源分配也可以由宿主接管（与 ABIX 的 allocator 模型一致）：

```c
#include <SKL/EPCD/CABI/Allocator.h>

static void *my_alloc(void *ctx, size_t size, size_t align);
static void my_free(void *ctx, void *ptr);

const epcd_allocator allocator = {
    EPCD_ALLOCATOR_ABI_VERSION, sizeof(epcd_allocator), ctx, my_alloc, my_free,
};
epcd_allocator_set(&allocator);   /* must run before the first EPCD allocation */
```

`epcd_allocator_set` 只接受一次；默认分配器是平台对齐 malloc/free。第一次分配后安装会返回 `EPCD_ALLOCATOR_TOO_LATE`，重复安装返回 `EPCD_ALLOCATOR_ALREADY_SET`。

### Benchmark

错误路径 benchmark 与 ABIX 一样放在各模块的 `tests/bench` 下，由 mtest 处理：

| 路径                              | 内容                                    |
| --------------------------------- | --------------------------------------- |
| `packages/epcd/tests/bench/`      | propagation、mixed、tail、regime、fault |
| `packages/interface/tests/bench/` | provider / registry / proxy 边界成本    |
| `packages/test-support/`          | Google Benchmark 兼容层与共享 workload  |

```sh
mcpp test                                  # 全部成员：单元 + interface + benchmark
mcpp test -p skl.epcd workload_smoke      # 只跑 workload 正确性
mcpp test -p skl.epcd bench_models        # 只跑一个 benchmark 程序
python3 scripts/run_bench.py --cpu 2 --repetitions 3
```

迁移说明（mtest Bench、`std::expected` 基线、可移植故障注入）见 [`docs/bench/mcpp.md`](docs/bench/mcpp.md)。旧的 CMake/Google Benchmark 套件保留在 `main` 分支。

## 路线图

- 阶段三已完成：域注册、重复检测、`CategoryHandle` lease 与卸载安全的在途调用。
- 错误绑定所属 DLL，**不支持错误热更新**；替换整个 DLL 由 ABIX 负责排空。
- 阶段四：`std::error_code` / `std::error_condition` 适配。
- 阶段五：SICU 翻译集成。
- 阶段六：迁移 AMC 及其他 SKL 模块。

## 许可证

Apache License 2.0，详见 [`LICENSE`](LICENSE)。
