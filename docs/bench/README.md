# EPCD 错误路径 benchmark

> 本页及 `linux.md` / `windows.md` 记录的是 `main` 分支 CMake/Google Benchmark 线的结果。`mcpp` 分支的 benchmark 已迁到各模块的 `tests/bench`，构建与运行说明见 [`mcpp.md`](mcpp.md)。

固定失败、调用栈深度梯度、STL/C profile、成功失败比例、`ErasedError`、libfiu / 便携注入。

本页只做索引和跨平台综合性能分析。平台相关的环境、原始表格和复现命令拆分到独立页面：

| 页面                       | 内容                                                                                   |
| -------------------------- | -------------------------------------------------------------------------------------- |
| [`linux.md`](linux.md)     | Linux：GCC 16.2.1、`taskset`、libfiu、STL/C profile、完整 P50/P99 表、特性与跨模块边界 |
| [`windows.md`](windows.md) | Windows：MSYS2 GCC 16.2.0、P-core 绑定、便携注入、深递归双 regime                      |
| [`mcpp.md`](mcpp.md)       | mcpp 分支的 mtest benchmark 结构与运行说明                                             |

## 1. 综合结论

- **排序在两个平台一致**：typed status / 纯返回码 < `Status` < `Result<T>` < Boost.Outcome < 动态异常。
- **`BasicStatus<Domain>`（4B）是热路径首选**：Linux 和 Windows 上都基本贴着纯返回码。
- **`Status`（16B）仍可接受**：depth 1000 约为纯返回码的 1.1–1.3×；浅深度会看到 16B 复制/返回成本。
- **`Result<T>` 是主要成本点**：Linux depth 1000 约 2.4×，Windows 约 1.25×；深层传播链应优先用 typed status / `Status` + out 参数。
- **Boost.Outcome 在当前 `result<int, std::error_code>` 配置下更重**：Linux 约 4×，Windows 约 1.4×。
- **异常的成本模型不同**：失败开销随调用栈深度增长；立即失败约 0.6–1.0 µs，1000 层约 50–96 µs。
- **C profile 没有稳定收益**：`Result<T>` 的成本主要来自 24B 复制/返回，而不是 `<variant>` 的 tag/index。
- **值模型的失败率扫描没有断崖**；异常从 1% 失败率开始明显偏离。
- **`ErasedError` 富 payload 的传播成本与 16B 值同档**；vtable 只在 `message()` / `to_error()` 等边界调用。
- **Provider / registry / ABIX 边界成本在个位到几十 ns**：provider 消息约 3–5 ns，registry 一次性 describe 约 15 ns（静态）/25 ns（动态 lease），`Error` 跨模块复制约 0.4 ns。
- **故障注入只用于触发错误路径形状**：libfiu 在 Linux 上有约 14 ns/op 固定开销；Windows 便携注入器在 depth 0 低于测量分辨率。

## 2. depth 1000 跨平台对照

Linux 为 `bench_tail` 的 P50；Windows 为 `bench_models` 的 CPU 时间中位数（排除调度抢占）。两边的构建、绑定和运行时状态不同，**绝对值不要直接逐项比较**，应看相对排序和斜率。

| 方案                | Linux P50 (ns) | Windows CPU (ns) | Linux / plain | Windows / plain |
| ------------------- | -------------: | ---------------: | ------------: | --------------: |
| `plain`             |            893 |             5580 |         1.00× |           1.00× |
| `errno`             |            894 |             5580 |         1.00× |           1.00× |
| `std::error_code`   |            892 |             5929 |         1.00× |           1.06× |
| `epcd_typed_status` |            892 |             4883 |         1.00× |           0.88× |
| `epcd_status`       |           1184 |             6278 |         1.33× |           1.13× |
| `epcd_result`       |           2113 |             6975 |         2.37× |           1.25× |
| `boost_outcome`     |           3532 |             7847 |         3.96× |           1.41× |
| `exception`         |          96472 |            49703 |        108.0× |           8.91× |

Windows 的 typed / `std::error_code` 比值落在双 regime 噪声内，应理解为“同档”，不要解读为稳定更快。Linux 的 `std::error_code` 略低于 `plain` 也是同一类采样/布局波动。

### 2.1 每层传播成本

按 `depth=100 → 1000` 估算：

| 方案                | Linux ns/frame | Windows ns/frame |
| ------------------- | -------------: | ---------------: |
| `plain`             |           0.89 |             5.65 |
| `errno`             |           0.89 |             5.62 |
| `std::error_code`   |           0.89 |             6.04 |
| `epcd_typed_status` |           0.89 |             4.90 |
| `epcd_status`       |           1.18 |             6.39 |
| `epcd_result`       |           2.14 |             7.11 |
| `boost_outcome`     |           3.72 |             8.11 |
| `exception`         |           95.9 |            48.83 |

Linux 上 typed / `Status` 与纯返回码几乎同斜率；Windows 上由于深层递归的调用/返回预测成本，`plain` 本身升到约 5.6 ns/frame，`Result` / Boost 的相对差距因此被压缩。

## 3. 平台无关的结论

1. **typed status 是热路径的最小成本层**。4B 的 `BasicStatus<Domain>` 不引入 16B/24B 返回成本。
2. **`Status` 是公共 API 的可接受边界**。16B 值有成本，但传播仍线性，没有尾部爆炸。
3. **`Result<T>` 不应放进深层传播链**。24B 对象的复制/返回在深度上持续放大；适合放在 API 边界。
4. **Boost.Outcome 的本次配置更重**。不能泛化为“Boost.Outcome 总是更慢”，只能说该 `result<int, std::error_code>` 配置的 Result 层成本更高。
5. **异常的问题不是平均值，而是深度依赖**。立即失败和 1000 层失败不在同一个成本区间；失败频率越高、栈越深，代价越明显。
6. **值模型的成功/失败路径基本对称**。异常是唯一在 depth 0 就出现数量级差异的方案。
7. **C profile 不是性能银弹**。自定义 union 没有稳定收益，优化应优先减少 `Result<T>` 的使用。
8. **`ErasedError` 的富 payload 不影响传播热路径**。vtable 只在边界调用，`Error` 仍保持 pointer-free 的稳定身份。

## 4. 平台差异

- **绝对成本**：Windows 的深层递归 `plain` 比 Linux 慢约 6×；但异常每层 unwind 反而更低（约 49 ns vs 96 ns）。跨平台结论必须用各自平台的比值，而不是把 Linux 的 ns 直接搬过去。
- **`errno`**：Windows 的 TLS 访问在 depth 0 约 11 ns，Linux 约 5 ns。`errno` 在 Windows 上不是廉价方案。
- **浅深度的 16B/24B 成本**：Windows 的 `Status` / `std::error_code` / `Result` 在 depth 10 约 11–14 ns，而 4B 的 `plain` / typed 约 4–5 ns；Linux 上差距小得多。
- **深递归双 regime**：Windows 同一 binary 的 `plain` / typed 会落到约 0.9 µs 或约 5.5 µs（depth 1000），TSC 频率固定；`bench_regime` 的循环传播对照显示错误处理本身稳定在约 0.38–0.39 ns/step，慢 regime 多出的约 4.6 ns/frame 与每层一次返回预测失败的成本吻合。Linux 没有观察到这种 6× 量级分裂，但 24B 路径仍有约 10–15% 的进程级波动，Linux 文档用多次重复的 median。Windows 结论应以慢 regime 为保守值。
- **失败率曲线**：Linux 的 `plain` / typed 在 0–100% 基本平坦；Windows 呈 U 形（0% 约 4.6 ns，1–90% 约 10.8 ns，100% 约 5.5 ns），最坏点是混合比例的分支预测失败，而不是 100% 失败。
- **尾部**：Windows 的 P99 更容易受调度/中断影响；`bench_tail` 的 P50 稳定，但 P99 需要多次运行并保留原始分布。

## 5. 热路径建议

1. 热路径优先 `BasicStatus<Domain>` / `BasicError<Domain>`，避免 16B/24B 返回。
2. 公共 API 用 `Status` + out 参数；需要值语义时再在边界使用 `Result<T>`。
3. 不要把 `Result<T>` 或 Boost.Outcome 放进深层错误传播链。
4. 高频失败路径不要依赖动态异常；如果必须使用，需要接受“失败成本随深度增长”的模型。
5. `ErasedError` 只作为进程内富错误层，不作为持久身份；跨边界仍转成 `Error`。
6. 性能结论必须在目标平台复测；Windows 上至少跑多个独立进程，分别记录快/慢 regime，并使用 CPU 时间而不是单次 wall time。
7. 故障注入用于验证错误路径形状和覆盖，不要用注入后的绝对值代表生产路径。

## 6. 限制与下一步

- 没有接入 PMU 计数器：Linux 的 `perf stat`、Windows 的 `xperf`/WPR 或 Intel PCM/VTune 尚未纳入；branch-misses / cycles / instructions 仍缺失。
- 没有 sysfail / OOM 资源耗尽专项；Windows 没有 sysfail 等价机制。
- `bench_mixed` 固定 depth=10，还没有做每个深度的失败率曲线。
- Provider / registry / ABIX 已由 `bench_features` 覆盖，但仍属边界成本；SICU 翻译和 registry 并发竞争尚未覆盖。
- CPU 频率已设 performance，但未隔离 SMT/中断/其他负载；Windows 的 P99 仍包含调度噪声。
- Windows 深递归双 regime 已通过 `bench_regime` 的循环传播对照定位到 call/return 预测侧，但具体触发条件（ASLR、预测器状态或调度）仍需 PMU/更细的代码布局实验确认。

## 7. 复现入口

- Linux：见 [`linux.md`](linux.md) 的“环境与复现”和“libfiu 故障注入”。
- Windows：见 [`windows.md`](windows.md) 的“环境与复现”。
- 跨平台 runner：`python scripts/run_bench.py --build-dir build/Bench --cpu 2 --repetitions 3`。
- benchmark target 和构建选项：见 [`mcpp.md`](mcpp.md)。

原始 CSV 只在本地生成，不提交到 `docs/bench/`；该目录由 `.gitignore` 忽略 `*.csv`。
