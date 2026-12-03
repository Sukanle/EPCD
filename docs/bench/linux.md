# EPCD Linux 错误路径 benchmark

固定失败、调用栈深度梯度、STL/C profile、成功失败比例、`ErasedError`、Provider/registry/ABIX 边界与 libfiu 注入。

> 跨平台索引与综合性能分析见 [`README.md`](README.md)；Windows 结果见 [`windows.md`](windows.md)。

## 1. 结论摘要

- **`BasicStatus<Domain>`（4B）基本贴着纯返回码**，是热路径首选。
- **`Status`（16B）约 1.3–1.5× 纯返回码**，仍保持线性传播和稳定尾部。
- **`Result<T>` 是主要成本点**：24B 对象在深层传播下约 2.2–2.5× 纯返回码。
- **24B POD 对照与 `Result` 同档或更慢**；成本主要来自 24B 返回，不是 `variant` 或错误检查。
- **Boost.Outcome 在当前 `result<int, std::error_code>` 配置下更重**，约 4.0× 纯返回码。
- **动态异常的失败路径强依赖调用栈深度**：立即失败约 573 ns，1000 层约 96.5 µs。
- **C profile 的自定义 `Result` union 没有稳定收益**；成本主要来自 24B 复制/返回。
- **值模型的失败率扫描没有断崖**；异常从 1% 失败率开始明显偏离。
- **`ErasedError` 富 payload 的传播成本与 16B 值同档**；vtable 只在边界调用。
- **Provider / registry / ABIX 边界成本在个位到几十 ns**：provider 消息约 3–5 ns，registry 一次性 describe 约 15 ns（静态）/25 ns（动态 lease），`Error` 跨模块复制约 0.4 ns。
- **libfiu 注入本身有固定约 14 ns/op 的开销**；不能直接用注入后的绝对值代表生产路径。

## 2. 环境与复现

### 2.1 环境

| 项目             | 值                                      |
| ---------------- | --------------------------------------- |
| CPU              | Intel Core i7-14700K，20 个可见逻辑 CPU |
| 编译器           | GCC 16.2.1                              |
| 优化             | `-O3 -DNDEBUG`                          |
| Boost            | 1.92.0（Boost.Outcome）                 |
| Google Benchmark | 1.10.0                                  |
| libfiu           | 1.2                                     |
| CPU governor     | `performance`                           |
| 线程绑定         | `taskset -c 3`（复测使用空闲 P-core）   |

绝对延迟只对本次环境有效。这里主要看深度斜率、成功/失败差和 P99/P50 形态。

复测在低负载下完成：STL tail 为 CPU 2/3 各 10 次进程级重复的 median（两核结果一致），C tail 为 CPU 3 上 5 次；models/mixed/fiu/features 在 CPU 3 上各 3 个进程重复。`bench_tail` 的 depth 1000 数值存在约 10–15% 的进程级双峰，因此这里报告多次重复的 median，而不是单次结果。

### 2.2 统一 workload

- 叶子函数决定成功/失败；
- 统一错误码 `42`；
- 统一递归传播链；
- `noinline` + `-fno-optimize-sibling-calls`，防止深度被优化掉；
- 固定失败注入，降低分支预测噪声；
- 每个错误方案都实际检查/传播错误；`wide_plain` / `optional<int>` 只是尺寸和 API 形式的对照。

`bench_features` 不使用递归传播链，而是直接测 provider / registry / ABIX / `ErasedError` 的边界操作，见第 9 节。

### 2.3 采集方式

| 目标             | 采集方式                                                                                                                                          |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| `bench_models`   | Google Benchmark，3 次重复，取 median                                                                                                             |
| `bench_mixed`    | Google Benchmark，depth=10，0–100% 失败率扫描                                                                                                     |
| `bench_tail`     | batch 自适应：depth<100 用 batch=64 测吞吐，depth≥100 用 batch=1 逐次采样并扣除空计时对开销；STL 20 次、C 5 次进程级重复后对 percentile 取 median |
| `bench_fiu`      | libfiu 注入 `epcd/leaf`，Google Benchmark 3 次重复                                                                                                |
| `bench_features` | provider / registry / ABIX / ErasedError 边界，Google Benchmark 3 次重复                                                                          |
| C profile        | 独立 `build/BenchC` 构建                                                                                                                          |

原始 CSV 只在本地生成，不提交到 `docs/bench/`；该目录由 `.gitignore` 忽略 `*.csv`。

### 2.4 复现

```sh
# STL profile
cmake -S . -B build/Bench \
  -DCMAKE_BUILD_TYPE=Release \
  -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build/Bench -j

taskset -c 3 ./build/Bench/bin/bench_models \
  --benchmark_min_time=0.2s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

taskset -c 3 ./build/Bench/bin/bench_mixed \
  --benchmark_min_time=0.2s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

taskset -c 3 ./build/Bench/bin/bench_features \
  --benchmark_min_time=0.1s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

for i in $(seq 1 20); do
  taskset -c 3 ./build/Bench/bin/bench_tail > /tmp/epcd-tail-$i.csv
done

# C profile
cmake -S . -B build/BenchC \
  -DCMAKE_BUILD_TYPE=Release \
  -DEPCD_BUILD_BENCHMARKS=ON \
  -DSKL_RUNTIME_PROFILE=c
cmake --build build/BenchC -j

taskset -c 3 ./build/BenchC/bin/bench_models \
  --benchmark_min_time=0.2s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

taskset -c 3 ./build/BenchC/bin/bench_features \
  --benchmark_min_time=0.1s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

for i in $(seq 1 5); do
  taskset -c 3 ./build/BenchC/bin/bench_tail > /tmp/epcd-tail-c-$i.csv
done

# libfiu 注入
taskset -c 3 ./build/Bench/bin/bench_fiu \
  --benchmark_min_time=0.5s \
  --benchmark_repetitions=3
```

## 3. 固定失败与深度梯度

### 3.1 失败路径 P50

单位 ns；`depth=0` 表示叶子直接失败并被调用方处理。

| 方案                      | 0 层 | 10 层 | 100 层 | 1000 层 |
| ------------------------- | ---: | ----: | -----: | ------: |
| `plain`                   |    2 |    10 |     90 |     893 |
| `errno`                   |    5 |    13 |     92 |     894 |
| `std::error_code`         |    2 |     9 |     89 |     892 |
| `epcd_typed_status`（4B） |    3 |    11 |     90 |     892 |
| `epcd_status`（16B）      |    2 |    15 |    124 |    1184 |
| `epcd_result`             |    3 |    20 |    185 |    2113 |
| `boost_outcome`           |    4 |    21 |    180 |    3532 |
| `exception`               |  573 |  1572 |  10177 |   96472 |

`bench_tail` 在 depth<100 使用 batch=64；这些行的 percentile 是 batch 样本分布，不是逐次调用分布。depth≥100 使用 batch=1 逐次采样。

### 3.2 失败路径 P99

| 方案                      | 0 层 | 10 层 | 100 层 | 1000 层 |
| ------------------------- | ---: | ----: | -----: | ------: |
| `plain`                   |    2 |    10 |     98 |     906 |
| `errno`                   |    5 |    13 |    100 |     904 |
| `std::error_code`         |    2 |    10 |     98 |     901 |
| `epcd_typed_status`（4B） |    3 |    11 |     99 |     902 |
| `epcd_status`（16B）      |    2 |    16 |    136 |    1199 |
| `epcd_result`             |    3 |    21 |    197 |    2173 |
| `boost_outcome`           |    5 |    21 |    193 |    3975 |
| `exception`               |  601 |  1606 |  11176 |   99166 |

### 3.3 每层传播成本

按 `depth=100 → 1000` 的 P50 粗略估算：

| 方案                  | ns / frame |
| --------------------- | ---------: |
| `plain`               |       0.89 |
| `errno`               |       0.89 |
| `std::error_code`     |       0.89 |
| `epcd_typed_status`   |       0.89 |
| `epcd_status`         |       1.18 |
| `epcd_result`         |       2.14 |
| `boost_outcome`       |       3.72 |
| `exception`           |      95.88 |
| `wide_plain`（24B）   |       2.26 |
| `optional<int>`（8B） |       1.52 |

`plain`、`errno`、`std::error_code`、`epcd_typed_status` 基本同档；`Result` 和异常分别进入更高成本区间。24B POD 对照的斜率与 `Result` 同档，说明 24B 返回本身就是主要成本。

### 3.4 成功/失败差（depth 0）

| 方案                | 成功 P50 | 失败 P50 | 失败/成功 |
| ------------------- | -------: | -------: | --------: |
| `plain`             |        2 |        2 |      1.1× |
| `errno`             |        5 |        5 |      1.1× |
| `std::error_code`   |        3 |        2 |      0.8× |
| `epcd_typed_status` |        2 |        3 |      1.3× |
| `epcd_status`       |        3 |        2 |      0.6× |
| `epcd_result`       |        3 |        3 |      1.0× |
| `boost_outcome`     |        3 |        4 |      1.5× |
| `exception`         |        2 |      574 |  **246×** |
| `wide_plain`（24B） |        3 |        3 |      1.0× |
| `optional<int>`     |        3 |        3 |      1.0× |

depth 0 的绝对值只有几 ns，0.6–1.5× 的差异主要来自分支预测和代码布局，不应单独解读。值模型的成功/失败路径仍在同一量级；异常的失败路径单独进入另一个成本区间。

## 4. 关键分析

### 4.1 EPCD typed status 基本贴着纯返回码

```text
depth 0:    plain 2 ns    epcd_typed_status 3 ns
depth 10:   plain 10 ns   epcd_typed_status 11 ns
depth 100:  plain 90 ns   epcd_typed_status 90 ns
depth 1000: plain 893 ns  epcd_typed_status 892 ns
```

`BasicStatus<Domain>` 只存 32-bit value，和纯返回码处于同一量级；depth 0 的约 0.7 ns 额外成本来自 typed 包装，进入深层后完全被传播成本吸收。

### 4.2 Status 的 16B 成本存在，但不是数量级问题

`epcd_status` 在 depth 1000 为 1184 ns，`plain` 为 893 ns，约 1.33×；depth 100 为 124 ns vs 90 ns，约 1.38×。

结论：

- 16B 值有复制/返回成本，depth 1000 约 1.3×，depth 100 约 1.4×；
- 深度增加时成本仍线性，没有尾部爆炸；
- 对不需要 4B typed 的公共 API，`Status` 仍可接受。

### 4.3 Result<T> 是当前 EPCD 的主要成本点

`epcd_result` 在 depth 1000 为 2113 ns：

- `plain` 的 2.37×；
- `std::error_code` 的 2.37×。

STL profile 下 `Result<int>` 是 24B（`std::variant<int, Error>`）。为了把“24B 返回”和“variant / 错误检查”分开，本轮加入了两个对照：

| 方案                    | 大小 | depth 1000 P50 | 相对 `plain` |
| ----------------------- | ---: | -------------: | -----------: |
| `plain`                 |   4B |         893 ns |        1.00× |
| `optional<int>`         |   8B |        1528 ns |        1.71× |
| `epcd_result`           |  24B |        2113 ns |        2.37× |
| `wide_plain`（24B POD） |  24B |        2224 ns |        2.49× |

`wide_plain` 是同样 24B、同返回形式、但没有 `variant` 和错误检查的 POD，它和 `Result` 同档甚至略慢。因此：

- `Result` 的额外成本不是 `std::variant` 的 tag/index；
- 8B 的 value-or-error 形式（含每层检查）本身已比纯返回码高约 0.7 ns/frame；
- 从 8B 增加到 24B 再增加约 0.7 ns/frame，这是主要增量；
- C profile 的自定义 tagged union 也复现了同一量级。

`bench_models` 的 depth 1000 约 1986 ns（STL）；`bench_tail` 的 runner 多一次 value/error 读取，因此约 2113 ns，两者比例一致。

热路径优先级：

1. typed `BasicStatus` / `BasicError`；
2. `Status` + out 参数；
3. 不要把 `Result<T>` 放进深层传播链；如果必须用 value-or-error，尽量不要让对象超过 16B。

### 4.4 Boost.Outcome 在本次配置下更重

`boost_outcome` 在 depth 1000 为 3532 ns，约 `plain` 的 3.96×、`std::error_code` 的 3.96×。`bench_models` 下约 3273 ns；tail runner 的结果消费使其略高。

本次使用：

```cpp
boost::outcome_v2::result<int, std::error_code>
```

不能泛化为“Boost.Outcome 总是比 EPCD 慢”；它只说明该配置下 Result 层复制/返回成本更高。

### 4.5 异常的问题不是平均值，而是深度依赖

| 指标                |     异常 |
| ------------------- | -------: |
| 成功 depth 0 P50    |     2 ns |
| 失败 depth 0 P50    |   573 ns |
| 失败 depth 10 P50   |  1572 ns |
| 失败 depth 100 P50  | 10177 ns |
| 失败 depth 1000 P50 | 96472 ns |

- 立即失败约为纯返回码的 282×；
- 1000 层约为纯返回码的 108×；
- 每层约 96 ns 的 unwind 成本。

这不是“异常慢一点”，而是失败路径的成本模型不同：失败开销随传播深度增长。

### 4.6 尾部形态

depth 1000：

| 方案                |   P50 |   P99 | P99/P50 |
| ------------------- | ----: | ----: | ------: |
| `plain`             |   893 |   906 |    1.01 |
| `errno`             |   894 |   904 |    1.01 |
| `std::error_code`   |   892 |   901 |    1.01 |
| `epcd_typed_status` |   892 |   902 |    1.01 |
| `epcd_status`       |  1184 |  1199 |    1.01 |
| `epcd_result`       |  2113 |  2173 |    1.03 |
| `boost_outcome`     |  3532 |  3975 |    1.13 |
| `exception`         | 96472 | 99166 |    1.03 |
| `wide_plain`（24B） |  2224 |  2295 |    1.03 |
| `optional<int>`     |  1528 |  1541 |    1.01 |

值模型的 P99/P50 都在 1.0–1.15；没有看到尾部随深度爆炸。depth 1000 使用 batch=1 逐次采样，并扣除了空计时对开销，因此这些 percentile 是逐次调用分布，而不是 batch 平均值。`max` 列仍易受系统干扰，不能单独作为结论。

## 5. STL profile vs C profile

`SKL_RUNTIME_PROFILE=c` 下 `Result<T>` 使用自定义 tagged union；STL profile 使用 `std::variant`。两者都是 24B（`Result<int>`）。

`bench_models` median（depth=1000，failure）：

| 方案                | STL profile | C profile |       差异 |
| ------------------- | ----------: | --------: | ---------: |
| `plain`             |    897.0 ns |  896.0 ns |   基本一致 |
| `epcd_status`       |   1181.0 ns | 1055.0 ns | C 快约 11% |
| `epcd_typed_status` |    897.0 ns |  896.0 ns |   基本一致 |
| `epcd_result`       |   1986.0 ns | 2102.0 ns |  C 慢约 6% |
| `wide_plain`（24B） |   2105.0 ns | 2023.0 ns |  C 快约 4% |
| `optional<int>`     |   1521.0 ns | 1513.0 ns |   基本一致 |
| `erased_rich`       |    895.0 ns |  895.0 ns |   基本一致 |

`bench_tail` P50：

| 方案                | STL profile | C profile |
| ------------------- | ----------: | --------: |
| `epcd_status`       |     1184 ns |   1051 ns |
| `epcd_result`       |     2113 ns |   2134 ns |
| `wide_plain`（24B） |     2224 ns |   2026 ns |
| `optional<int>`     |     1528 ns |   1528 ns |
| `erased_rich`       |      893 ns |    893 ns |

结论：

- 没有观察到自定义 union 带来的稳定收益；
- `Result<int>` 的成本主要不是 `<variant>` 的 tag/index，而是 24B 对象的复制/返回；24B POD 对照在两个 profile 下都复现了同一量级；
- `Status` 的 C/STL 差异在不同 harness/轮次间方向不稳定：上一轮 models 下 C 慢约 19%，本轮 models/tail 下 C 快约 11%；不能归因于 profile；
- 同一方案跨构建可有约 10% 的绝对数差异，结论只应看斜率和量级；
- 热路径优化应优先减少 `Result<T>` 的使用，而不是替换 variant 实现。

## 6. 成功/失败比例扫描

`bench_mixed` 固定 depth=10，在每 100 次操作中按百分比注入失败。Google Benchmark 3 次重复 median，单位 ns/op：

| 方案                |   0% |   1% |   10% |   50% |    90% |    99% |   100% |
| ------------------- | ---: | ---: | ----: | ----: | -----: | -----: | -----: |
| `plain`             | 10.6 | 10.8 |  10.9 |  11.0 |   10.8 |   11.1 |   10.9 |
| `errno`             | 11.1 | 11.1 |  11.2 |  11.5 |   11.7 |   11.6 |   11.6 |
| `std::error_code`   |  9.9 | 10.1 |   9.8 |   9.4 |    9.1 |    9.0 |    9.1 |
| `epcd_status`       | 10.2 | 10.1 |   9.3 |   7.4 |    5.4 |    4.9 |    4.6 |
| `epcd_typed_status` | 10.5 | 10.8 |  10.7 |  10.9 |   10.7 |   10.5 |   10.8 |
| `epcd_result`       | 17.3 | 17.4 |  17.4 |  18.3 |   19.0 |   19.0 |   19.0 |
| `boost_outcome`     | 17.3 | 17.1 |  17.3 |  18.3 |   19.1 |   19.1 |   19.0 |
| `exception`         |  9.4 | 25.0 | 170.0 | 811.0 | 1453.0 | 1595.0 | 1608.0 |

观察：

- 值模型没有出现“错误率升高 → 吞吐断崖”；
- `epcd_typed_status` 基本平坦（约 10–11 ns，波动约 10%）；
- `epcd_status` 在该 workload 下失败路径反而更短，主要是提前返回和分支预测共同作用，不应外推为“失败永远更快”；
- `Result` / Boost.Outcome 随失败率略有上升，但仍在同一数量级；
- 异常从 1% 开始明显偏离，100% 时约为成功路径的 171×。

## 7. ErasedError 富 payload

`erased_rich` 使用自定义 `ErasedDomain`，payload 是指向 `{ErrorValue, const char*}` 的指针；传播只转发 16B 的 `ErasedError`，到边界调用 `to_error()`。

`bench_tail` P50：

| 方案          | 0 层 | 10 层 | 100 层 | 1000 层 |
| ------------- | ---: | ----: | -----: | ------: |
| `erased_rich` | 2.45 |  9.70 |     90 |     893 |
| `plain`       | 2.03 |  9.88 |     90 |     893 |

`bench_models` 的 `BM_erased_rich`（depth=1000）约 895 ns；`BM_erased_rich_message` 约 3.56 ns/次。

结论：

- 富 payload 传播与普通 16B 值同档，因为 vtable 只在 `message()` / `to_error()` 等边界调用；
- `to_error()` 的稳定身份转换成本在当前 workload 中可以忽略；
- `ErasedError` 是进程内富错误层，不应因为其 lane 好看就当作持久身份；`Error` 仍保持 pointer-free。

## 8. libfiu 故障注入

`bench_fiu` 是可选目标：

- CMake 通过 `pkg_check_modules(LIBFIU libfiu)` 自动检测；
- 找到 libfiu 时生成 `bench_fiu`，定义 `EPCD_BENCH_WITH_FIU`；
- 所有 leaf 调用统一故障点 `epcd/leaf`；
- `bench_fiu` 在 `main()` 中执行 `fiu_init` / `fiu_enable("epcd/leaf", ...)`；
- 覆盖 `plain`、`epcd_result`、`epcd_typed_status`、`std::error_code`、`exception`；
- 支持 `depth=0/10/100/1000`。

Google Benchmark 3 次重复 median，单位 ns/op：

| 方案                |  0 层 |  10 层 |  100 层 | 1000 层 |
| ------------------- | ----: | -----: | ------: | ------: |
| `plain`             |  15.1 |   18.9 |   103.0 |   895.0 |
| `epcd_typed_status` |  15.0 |   19.7 |   115.0 |   897.0 |
| `std::error_code`   |  15.2 |   18.8 |   104.0 |   900.0 |
| `epcd_result`       |  15.8 |   32.5 |   200.0 |  2025.0 |
| `exception`         | 639.0 | 1670.0 | 10587.0 | 99348.0 |

与无注入的 depth=0 相比，`plain` 从约 0.75 ns 变为约 15 ns，说明 `fiu_fail()` 本身有固定调用开销。depth=1000 时该固定开销被传播成本摊薄，`plain` / `std::error_code` / `typed_status` 仍在同一档。

复现：

```sh
cmake -S . -B build/Bench -DCMAKE_BUILD_TYPE=Release -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build/Bench -j
taskset -c 3 ./build/Bench/bin/bench_fiu --benchmark_min_time=0.5s --benchmark_repetitions=3
```

故障注入通过同一个 `epcd/leaf` point 触发，可以直接和 `bench_models` 的非注入失败路径比较；不要用注入后的绝对值直接代表生产路径。

## 9. 特性与跨模块边界

`bench_features` 覆盖 hot path 之外的额外特性：provider vtable、静态/动态 registry、ABIX proxy、`ErasedError` 访问器和跨模块 `Error` 复制。所有数字为 Google Benchmark 3 次重复 median，单位 ns/op；8 项错误表。

Provider / `ErasedError` 边界：

| 操作                                      | ns/op | 说明                     |
| ----------------------------------------- | ----: | ------------------------ |
| `write_text`（64B buffer）                |  2.65 | 文本拷贝基线             |
| direct static `message()`                 |  0.19 | 编译器可折叠，作为下界   |
| `ErrorCategoryRef::bind`                  |  2.84 | vtable / descriptor 校验 |
| `ErrorCategoryRef::name`                  |  2.84 |                          |
| `ErrorCategoryRef::message`（size query） |  3.22 | 不写 buffer              |
| `ErrorCategoryRef::message`（copy）       |  4.59 | 含 `write_text`          |
| `ErrorCategoryRef::default_condition`     |  3.82 |                          |
| `ErrorCategoryRef::equivalent`            |  2.46 |                          |
| `ErrorCategoryRef::describe`              |  3.86 |                          |
| `ErasedError::name`                       |  3.41 |                          |
| `ErasedError::message`                    |  3.93 |                          |
| `ErasedError::condition`                  |  1.90 |                          |
| `ErasedError::equivalent`                 |  1.33 |                          |
| `ErasedError::to_error`                   |  1.33 |                          |
| `format_error_code` fallback              |  48.3 | 无 provider 时的数字格式 |

Registry / ABIX / 跨模块：

| 操作                                                 | ns/op |
| ---------------------------------------------------- | ----: |
| `CategoryRegistry::contains`                         |  2.00 |
| `CategoryRegistry::acquire`（static）                |  10.9 |
| `CategoryRegistry::acquire`（dynamic lease）         |  17.0 |
| `CategoryRegistry::describe`（static）               |  14.9 |
| `CategoryRegistry::describe`（dynamic lease）        |  25.3 |
| `CategoryRegistry::describe`（无 provider fallback） |  54.5 |
| `CategoryRegistry::acquire` miss                     |  3.22 |
| `CategoryRegistry::add + remove`（static）           |  17.1 |
| `CategoryRegistry::add + remove`（dynamic）          |  28.0 |
| ABIX `ModuleLease` acquire                           |  10.7 |
| ABIX `ErrorCategoryProxy::bind_provider`             |  12.0 |
| ABIX `ErrorCategoryProxy::message`                   |  4.70 |
| ABIX `ErrorCategoryProxy::describe`                  |  8.61 |
| ABIX `InterfaceCatalog::find`                        |  3.41 |
| ABIX `ErrorCategoryProxy::bind(catalog)`             |  15.8 |
| `Error` 跨模块复制                                   |  0.38 |

观察：

- provider 消息路径约 3–5 ns，和 `ErasedError` 访问器同档；相对 4B/16B 传播成本仍然是边界开销，不是 hot path 成本；
- registry 的主要增量是锁/查找和动态 lease：一次性 `describe` 从静态约 15 ns 升到动态约 25 ns，其中 lease acquire 约 10 ns；
- ABIX proxy 的调用路径与直接 `ErrorCategoryRef` 同档（message 约 4.8 ns），binding 才是约 12–16 ns 的初始化成本；
- `Error` 跨模块复制约 0.4 ns，验证 pointer-free identity 的跨模块成本可以忽略；
- 无 provider 的 `format_error_code` fallback 约 48 ns，明显高于 provider 路径，适合只作为诊断兜底；
- C profile 与 STL profile 的这些边界数字基本一致，没有观察到 profile 带来的稳定差异。

SICU 翻译尚未接入本仓库，因此没有端到端翻译 benchmark；`ErrorCategoryRef::message` / `ErasedError::message` 是翻译 provider 的接入点，上表给出的是接入前的边界成本。registry 并发/锁竞争也还没有覆盖。

这里的“跨模块”指 ABIX `ModuleControl` / `ModuleLease` / `ErrorCategoryProxy` 路径，不包含 `dlopen` / `dlsym` 或操作系统动态链接本身的开销；动态 lease 使用没有 pin/unpin hook 的 `ModuleControl`，接入真实 loader 的 OS 引用后成本会更高。

## 10. 当前限制

- depth<100 仍使用 batch=64 的平均值采样；这些行的 percentile 是 batch 样本分布，不是逐次 cycle 精确直方图；depth≥100 已改为 batch=1 逐次采样，并扣除空计时对开销；
- `bench_mixed` 固定 depth=10，没有做每个深度的比例扫描；
- Provider / registry / ABIX 已由 `bench_features` 覆盖，但它们是边界成本，不是 hot-path 传播成本；SICU 翻译尚未接入，没有端到端翻译数据；
- registry 的并发/锁竞争没有覆盖，`bench_features` 目前是单线程；
- `ErasedError` 的传播、富 payload `message`、`name` / `condition` / `equivalent` / `to_error` 已覆盖；自定义 payload 的构造/复制仍未单独覆盖；
- `bench_fiu` 的绝对数包含 libfiu 每次 `fiu_fail()` 的固定开销；
- 已加入 24B POD 和 `optional<int>` 对照来拆分尺寸/返回形式，但仍不是完全相同的 API：`plain` / `Status` 使用 out 参数，对照只能隔离 24B 返回和 `variant`，不能覆盖所有语义差异；
- CPU 频率已设为 performance，但仍未隔离 SMT/中断/其他负载；
- 绝对数会随二进制布局和运行轮次变化，同一方案跨构建可差约 10%；结论只应看深度斜率、量级和稳定方向。
