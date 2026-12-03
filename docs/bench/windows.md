# EPCD Windows 错误路径 benchmark

本页记录在 Windows 上对 EPCD 错误处理方案做的冒烟、故障注入和失败路径压力测试。目标不是和 Linux 的绝对值逐项对齐，而是验证同一套 workload 在 Windows ABI、调度和微架构下的**正确性**与**可预测性**。

> 跨平台索引与综合性能分析见 [`README.md`](README.md)；Linux 完整结果见 [`linux.md`](linux.md)。

## 1. 结论摘要

- 排序与 Linux 一致：`BasicStatus` / `plain` < `Status` < `Result` < `Boost.Outcome` < 异常。
- `BasicStatus` 在 depth 1000 仍与纯返回码同档；`Status` 的 16B 成本在浅深度明显，depth 1000 摊薄到约 1.13×。
- `Result<int>` 在 depth 1000 约为 `plain` 的 1.25×，`Boost.Outcome` 约 1.41×。
- 动态异常立即失败约 1.0 µs，depth 1000 约 49.7 µs（CPU 时间），每层约 49 ns；depth 1000 时约为 `plain` 的 8.9×，但 depth 0 时约为 1300×。
- Windows 的 `errno` TLS 访问明显更贵：depth 0 约 11 ns，而 Linux 文档中约 5 ns。
- 深层递归在 Windows 上出现**双 regime**：depth 1000 的 `plain` / typed 约 0.9 µs 或约 5.5 µs；TSC/call 分别约 3.1k 与 18.6k，TSC 频率固定 3.418 GHz。不是频率变化，更像返回地址预测/代码布局/栈布局导致。本文按较慢的 5.5 µs regime 作为保守值，并单独列出双 regime。
- 成功/失败比例扫描中，`plain` / typed 呈 U 形：0% 约 4.6 ns，1–90% 约 10.8 ns，99–100% 约 5.8 ns。最坏点不是 100% 失败，而是混合比例下的分支预测失败。
- 便携故障注入在 depth 0 与未注入的 `plain` 同档（0.7–0.9 ns），没有 libfiu 在 Linux 上约 14 ns/op 的固定开销。
- STL profile 与 C profile 没有稳定差异（depth 1000 多为 0–7%）。

## 2. 环境与复现

| 项目             | 值                                                   |
| ---------------- | ---------------------------------------------------- |
| OS               | Windows 11 专业版，10.0.26300，64 位                 |
| CPU              | Intel Core i7-14700K，8 P-core + 12 E-core，SMT 关闭 |
| 逻辑 CPU         | 20；CPU 0–7 为 P-core，8–19 为 E-core                |
| 编译器           | MSYS2 UCRT64 GCC 16.2.0                              |
| 构建             | CMake 4.5.1 + Ninja 1.13.2，`-O3 -DNDEBUG`           |
| Boost            | 1.92.0                                               |
| Google Benchmark | 1.10.0                                               |
| GTest            | 1.18.0                                               |
| 绑定             | `--cpu 6`（P-core），High priority，高性能电源计划   |
| 故障注入         | `bench_fault` 便携注入器（libfiu 在 Windows 不可用） |

```powershell
cmake -S . -B build/BenchWin -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DEPCD_BUILD_BENCHMARKS=ON `
  -DEPCD_BUILD_TESTS=ON `
  -DEPCD_BUILD_INTERFACE=OFF
cmake --build build/BenchWin -j 8

# 冒烟 + 3 次独立进程重复 + tail 中位数 + 便携注入
python scripts/run_bench.py --build-dir build/BenchWin --cpu 6 --repetitions 3 --min-time 0.2s

# C profile
python scripts/run_bench.py --profile c --build-dir build/BenchWinC --cpu 6 --repetitions 3 --min-time 0.2s
```

`scripts/run_bench.py` 在 Linux 上用 `sched_setaffinity`，在 Windows 上用 `SetProcessAffinityMask`，子进程继承绑定；同时尽量提升优先级。Linux 的 `taskset`/`perf` 在 Windows 上没有等价的一行命令。

## 3. 冒烟与错误路径覆盖

- `ctest --test-dir build/BenchWin --output-on-failure`：33/33 通过。
- `bench_smoke` 共 16 个 GTest 用例，新增覆盖：
  - 深度 0/1/10/100/1000 的错误身份传播；
  - `Status`、typed status、`Result`、`Boost.Outcome`、`ErasedError`、异常的身份一致性；
  - 多个 `ErrorValue` 的往返；
  - “处理错误时再次发生错误”，确认返回新错误且不递归；
  - 默认/未初始化状态必须是失败；
  - `Result::value()` 在错误态、`Result::error()` 在成功态、`Result<void>::value()` 在错误态的 **death test**。
- `bench_smoke` 通过 `-UNDEBUG` 保持 `assert` 有效，因此非法访问会 abort，而不是静默返回垃圾值。Release 下的其他 benchmark 仍使用 `NDEBUG`。

## 4. 固定失败与深度梯度

单位 ns，取 3 次独立进程运行的 `bench_models` **CPU 时间中位数**。CPU 时间排除了被调度器抢占的时间，在 Windows 上比 wall time 更稳定。

| 方案                | 0 层成功 | 0 层失败 | 10 层成功 | 10 层失败 | 100 层失败 | 1000 层失败 |
| ------------------- | -------: | -------: | --------: | --------: | ---------: | ----------: |
| `plain`             |      0.8 |      0.8 |       4.7 |       4.2 |        497 |        5580 |
| `errno`             |     11.0 |     11.9 |      19.3 |      20.3 |        523 |        5580 |
| `std::error_code`   |      1.5 |      1.3 |      12.2 |      10.4 |        497 |        5929 |
| `epcd_status`       |      1.0 |      1.1 |      14.0 |      11.0 |        523 |        6278 |
| `epcd_typed_status` |      0.8 |      0.8 |       4.7 |       4.5 |        471 |        4883 |
| `epcd_result`       |      0.9 |      1.0 |      11.6 |      17.5 |        575 |        6975 |
| `boost_outcome`     |      1.2 |      1.3 |      10.4 |      18.2 |        549 |        7847 |
| `exception`         |      0.7 |     1046 |       4.5 |      1491 |       5755 |       49703 |
| `erased_rich`       |        — |      0.7 |         — |       9.4 |        497 |        6278 |

每层传播成本按 `depth=100 → 1000` 的 CPU 时间估算：

| 方案                | ns / frame | 相对 `plain` |
| ------------------- | ---------: | -----------: |
| `plain`             |       5.65 |        1.00× |
| `errno`             |       5.62 |        1.00× |
| `std::error_code`   |       6.04 |        1.06× |
| `epcd_status`       |       6.39 |        1.13× |
| `epcd_typed_status` |       4.90 |        0.88× |
| `epcd_result`       |       7.11 |        1.25× |
| `boost_outcome`     |       8.11 |        1.41× |
| `exception`         |      48.83 |        8.91× |
| `erased_rich`       |       6.42 |        1.13× |

`typed_status` 的 0.88× 落在双 regime 的噪声范围内，应理解为与 `plain` 同档，而不是稳定更快。

### 4.1 Windows 特有的浅深度成本

- `errno` 在 depth 0 约 11 ns，远高于 `plain`/typed 的 0.8 ns；TLS 访问是主要成本。
- `Status`、`std::error_code`、`Result` 在 depth 10 约 11–14 ns，而 4B 的 `plain`/typed 约 4–5 ns。16B/24B 的返回/复制在浅深度直接可见。
- depth 1000 时这些固定成本被 5–6 ns/frame 的递归传播摊薄，`Status` 只比 `plain` 高约 13%。

### 4.2 异常

| 指标                | 异常（CPU 中位数） |
| ------------------- | -----------------: |
| 成功 depth 0        |             0.7 ns |
| 失败 depth 0        |             1046 ns |
| 失败 depth 10       |             1491 ns |
| 失败 depth 100      |             5755 ns |
| 失败 depth 1000     |            49703 ns |
| 每层 unwind         |           约 49 ns |

异常失败路径随深度近似线性增长；`plain`/typed 也近似线性，但每层约 5.6 ns。因此 depth 1000 的差距约 9×，而 depth 0 的差距约 1300×。这和“异常的问题是失败路径成本模型不同”一致，但 Windows 上 49 ns/frame 比 Linux 文档中的约 93 ns/frame 更低。

## 5. 尾部

`bench_tail` 3 个独立进程的 P50/P99 中位数，depth 1000：

| 方案                |   P50 |   P99 | P99/P50 |
| ------------------- | ----: | ----: | ------: |
| `plain`             |  5437 |  6175 |    1.14 |
| `errno`             |  5487 | 18162 |    3.31 |
| `std::error_code`   |  6100 |  6575 |    1.08 |
| `epcd_status`       |  6187 |  7075 |    1.14 |
| `epcd_typed_status` |  5450 |  5862 |    1.08 |
| `epcd_result`       |  6937 |  7800 |    1.12 |
| `boost_outcome`     |  7975 |  8862 |    1.11 |
| `exception`         | 49762 | 67212 |    1.35 |
| `erased_rich`       |  6112 |  8175 |    1.34 |

值模型的 P50 稳定，P99 多数在 1.1–1.3×；`errno` 的 P99 出现明显离群（3.3×），属于 Windows 调度/中断噪声，不能单独当作方案结论。异常的 P99/P50 为 1.35×，绝对尾部仍由 unwinding 主导。

## 6. 成功/失败比例扫描

`bench_mixed`，固定 depth=10，单位 ns/op，3 次运行的 Google Benchmark median：

| 方案                 |   0% |   1% |  10% |  50% |   90% |   99% |  100% |
| -------------------- | ---: | ---: | ---: | ---: | ----: | ----: | ----: |
| `plain`              |  4.6 | 10.8 | 11.0 | 10.6 |  10.7 |   5.8 |   5.5 |
| `errno`              | 22.4 | 21.5 | 22.7 | 22.2 |  22.9 |  22.8 |  22.8 |
| `std::error_code`    | 12.6 | 12.5 | 12.2 | 11.4 |  11.5 |  10.4 |  11.9 |
| `epcd_status`        | 13.9 | 12.4 | 12.1 | 12.1 |  12.4 |  11.4 |  11.9 |
| `epcd_typed_status`  |  4.3 |  9.3 |  9.5 | 10.2 |  10.4 |   5.6 |   5.6 |
| `epcd_result`        | 12.8 | 14.5 | 14.2 | 16.4 |  19.7 |  19.3 |  19.2 |
| `boost_outcome`      | 12.5 | 12.6 | 12.8 | 15.5 |  18.4 |  19.1 |  19.2 |
| `exception`          |  4.1 | 20.1 |  155 |  780 |  1348 |  1489 |  1498 |

关键观察：

- `plain` / typed 的最坏点不是 100% 失败，而是 1–90% 的混合比例；分支预测器无法稳定预测，单次 misprediction 的成本在 depth=10 的短链上占比很高。
- 100% 失败反而回到约 5.5 ns，因为失败分支变得可预测。
- `Status` / `std::error_code` 在该 workload 下基本平坦，16B 返回成本掩盖了分支预测差异。
- `Result` / `Boost.Outcome` 随失败率从约 13 ns 升到约 19 ns，但仍与成功路径同数量级。
- 异常从 1% 开始明显偏离，100% 时约为成功路径的 365×。

## 7. 便携故障注入

`bench_fault` 使用 `EPCD_BENCH_FAULT_RATE=0..100` 控制 `epcd/leaf`。它和 libfiu 共用同一组 workload，只是注入实现不同。

单位 ns（CPU 中位数）：

| 方案                | 0 层 0% | 0 层 100% | 10 层 0% | 10 层 100% | 100 层 0% | 100 层 100% | 1000 层 0% | 1000 层 100% |
| ------------------- | ------: | --------: | -------: | ---------: | --------: | ----------: | ---------: | -----------: |
| `plain`             |     0.8 |       0.7 |      3.9 |        3.9 |       497 |         497 |       5580 |         5493 |
| `epcd_typed_status` |     0.7 |       0.8 |      4.0 |        4.0 |       488 |         471 |       5755 |         5580 |
| `std::error_code`   |     1.5 |       1.3 |      9.9 |        8.4 |       471 |         488 |       6278 |         5929 |
| `epcd_result`       |     0.9 |       1.0 |     11.9 |       18.8 |       549 |         575 |       6975 |         7411 |
| `exception`         |     0.7 |       994 |      4.0 |       1482 |       471 |        5929 |       5232 |        52319 |

结论：

- 便携注入器在 depth 0 与未注入的 `plain` 同档（0.8–0.9 ns），固定开销低于本次测量分辨率；这与 Linux 上 libfiu 约 14 ns/op 的固定开销形成对比。
- 注入后的绝对值仍应只用于“错误路径形状”，不要直接代表生产路径。
- 本轮没有做 sysfail 风格的 syscall 注入或 OOM 注入；Windows 上没有 sysfail 的等价机制。

## 8. STL profile vs C profile

depth 1000、失败路径、CPU 中位数：

| 方案                | STL profile | C profile |     差异 |
| ------------------- | ----------: | --------: | -------: |
| `plain`             |      5580.0 |    5493.0 |    -1.6% |
| `epcd_status`       |      6278.0 |    6278.0 |     0.0% |
| `epcd_typed_status` |      4883.0 |    5232.0 |    +7.1% |
| `epcd_result`       |      6975.0 |    6975.0 |     0.0% |
| `erased_rich`       |      6278.0 |    6278.0 |     0.0% |
| `exception`         |     49703.0 |   49703.0 |     0.0% |

没有观察到自定义 union 带来的稳定收益；`Result<int>` 的成本仍主要来自 24B 对象的复制/返回，而不是 `<variant>` 的 tag/index。这与 Linux 文档的结论一致。

## 9. 深层递归的双 regime

这是本轮 Windows 测试最重要的“可预测性”发现。

同一个 `plain` workload，depth 1000，独立进程运行时会出现两种稳定 regime：

| regime | `bench_tail` P50 | TSC / call | 说明         |
| ------ | ---------------: | ---------: | ------------ |
| 快     |         约 0.9 µs |     约 3.1k | 返回预测命中 |
| 慢     |         约 5.5 µs |    约 18.6k | 每层一次返回预测失败 |

- TSC 频率固定为 3.418 GHz，因此不是 CPU 降频；差异来自每层约 3 个 vs 约 19 个 TSC tick。
- 只有 4B/小对象路径（`plain`、`errno`、typed，部分 `std::error_code`/`Status`）明显翻转；`Result`、`Boost.Outcome`、`erased_rich`、异常基本停留在自己的成本区间。
- 最可能的原因是深层递归的返回地址预测/代码布局/栈布局，而不是错误处理方案本身的逻辑。Windows 上没有 `perf stat` 的 branch-misses 计数器，本轮未能用 PMU 进一步归因。
- 对结论的影响：
  - 快 regime 下 `plain` 约 0.9 µs，`Result` 约 6.9 µs，`plain` 的优势约 7×；
  - 慢 regime 下 `plain` 约 5.5 µs，`Result` 约 6.9 µs，差距缩小到约 1.25×；
  - 异常在两种 regime 下都约 50 µs，因此相对差距从约 55× 变为约 9×。

因此本文的固定失败表采用**慢 regime**作为保守值；如果只报快 regime，会高估值模型相对异常的优势。复现时应跑多个独立进程，报告 min/max，而不是只跑一次。

### 9.1 循环传播对照：把错误处理与 call/return 分开

新增 `bench_regime` 目标，用相同的错误检查和复制次数，对比“深层递归”与“固定深度循环”：

```powershell
./build/BenchWin/bin/bench_regime.exe --mode recursive --depth 1000 --reps 200 --cpu 2
./build/BenchWin/bin/bench_regime.exe --mode loop-plain --depth 1000 --reps 200 --cpu 2
./build/BenchWin/bin/bench_regime.exe --mode loop-typed --depth 1000 --reps 200 --cpu 2
./build/BenchWin/bin/bench_regime.exe --mode loop-result --depth 1000 --reps 200 --cpu 2
./build/BenchWin/bin/bench_regime.exe --mode shift --depth 1000 --shift 4096 --cpu 2
```

CPU 2、depth 1000、10 次独立进程的结果：

| mode         | 中位数 ns / frame | 最小 / 最大 | 说明                         |
| ------------ | ----------------: | ----------: | ---------------------------- |
| `recursive`  |             0.895 | 0.894–5.482 | 9 次快 regime，1 次慢 regime |
| `loop-plain` |             0.384 | 0.384–0.385 | 稳定                         |
| `loop-typed` |             0.391 | 0.391–0.391 | 稳定                         |
| `loop-result`|             7.248 | 7.237–7.540 | 稳定，24B 复制成本主导       |

另外 60 次 `recursive` 运行的分布是 **25 次快 / 35 次慢**，中位数分别为 0.896 / 5.459 ns/frame。进一步对照：

- P-core 的实测频率在快慢两种运行中都在约 5.3–5.9 GHz，E-core 约 2.1 GHz；**不是频率差异**。
- 在 `shift` 模式下把调用者栈偏移从 0 改到 4096 字节，慢 regime 仍是约 5.45–5.47 ns/frame，**栈偏移没有改变模式**。
- 60 次运行的栈地址低 16 位与快/慢没有明显对应关系；`code_address` 在该构建中固定，**也不是代码 ASLR**。
- `loop-result` 没有出现双 regime；双 regime 主要出现在 4B 小对象递归路径。`loop-result` 每步还包含一次额外的 `Result` 构造/复制，因此它的绝对值高于递归 `Result`，只用于观察稳定性，不与递归路径做绝对比较。

解释：

- 错误处理逻辑本身是稳定的：4B 的 loop 每步约 0.38–0.39 ns，`Result` 每步约 7.25 ns。
- 深层递归在快 regime 下每层只比 loop 多约 0.5 ns；慢 regime 下多出约 4.6–5.1 ns，约等于 3.4 GHz 下 15–17 个 cycle，**与每层一次返回预测失败的成本吻合**。
- 因此 6× 差异更可能来自 call/return 预测状态，而不是 `Status`/`Result` 的错误检查或复制逻辑。具体触发条件仍未用 PMU 证明；Windows 上没有可直接使用的 branch-misses 计数器。

## 10. 当前限制与下一步

- Windows 没有 libfiu/sysfail；本轮只有便携的库级注入，没有 syscall/OOM 资源耗尽专项。
- 没有 `perf stat` 的 branch-misses / cycles / instructions；`xperf`/WPR 可用，但本轮未接入。需要 PMU 数据时应使用 Intel PCM 或 VTune。
- 已关闭 SMT 并绑定 P-core，但未隔离中断/后台负载；P99 仍会受 Windows 调度影响。
- `bench_mixed` 仍固定 depth=10，没有做每个深度的失败率曲线；这是下一步第 6 项。
- 已增加 `bench_regime` 的循环传播对照，确认双 regime 主要来自 call/return 预测而不是错误处理逻辑；但快/慢模式的**具体触发条件**仍未用 PMU/代码布局完全归因。
- Provider / registry / SICU 翻译、`message()` 独立基准仍未进入本轮热路径测试。

## 11. 产物位置

- `build/BenchWin/results/models-1.txt` … `models-3.txt`
- `build/BenchWin/results/mixed-1.txt` … `mixed-3.txt`
- `build/BenchWin/results/tail-1.csv` … `tail-3.csv`
- `build/BenchWin/results/tail-median.csv`
- `build/BenchWin/results/fault-0.txt`、`fault-100.txt`
- `build/BenchWin/results/smoke.txt`
- `build/BenchWinC/results/`：C profile 对应产物

原始 CSV 仍只在本地生成，不提交到 `docs/bench/`。
