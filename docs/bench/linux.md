# EPCD Linux 错误路径 benchmark

固定失败、调用栈深度梯度、STL/C profile、成功失败比例、`ErasedError` 与 libfiu 注入。

> 跨平台索引与综合性能分析见 [`README.md`](README.md)；Windows 结果见 [`windows.md`](windows.md)。

## 1. 结论摘要

- **`BasicStatus<Domain>`（4B）基本贴着纯返回码**，是热路径首选。
- **`Status`（16B）约 1.1× 纯返回码**，仍保持线性传播和稳定尾部。
- **`Result<T>` 是主要成本点**：24B 对象在深层传播下约 2.3× 纯返回码。
- **Boost.Outcome 在当前 `result<int, std::error_code>` 配置下更重**，约 4× 纯返回码。
- **动态异常的失败路径强依赖调用栈深度**：立即失败约 574 ns，1000 层约 93.5 µs。
- **C profile 的自定义 `Result` union 没有稳定收益**；成本主要来自 24B 复制/返回。
- **值模型的失败率扫描没有断崖**；异常从 1% 失败率开始明显偏离。
- **`ErasedError` 富 payload 的传播成本与 16B 值同档**；vtable 只在边界调用。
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
| 线程绑定         | `taskset -c 2`                          |

绝对延迟只对本次环境有效。这里主要看深度斜率、成功/失败差和 P99/P50 形态。

### 2.2 统一 workload

- 叶子函数决定成功/失败；
- 统一错误码 `42`；
- 统一递归传播链；
- `noinline` + `-fno-optimize-sibling-calls`，防止深度被优化掉；
- 固定失败注入，降低分支预测噪声；
- 每个方案都实际检查/传播错误。

### 2.3 采集方式

| 目标           | 采集方式                                                      |
| -------------- | ------------------------------------------------------------- |
| `bench_models` | Google Benchmark，3 次重复，取 median                         |
| `bench_mixed`  | Google Benchmark，depth=10，0–100% 失败率扫描                 |
| `bench_tail`   | batch=8，每配置 1000 样本，重复 3 次后对 percentile 取 median |
| `bench_fiu`    | libfiu 注入 `epcd/leaf`，Google Benchmark 3 次重复            |
| C profile      | 独立 `build/BenchC` 构建                                      |

原始 CSV 只在本地生成，不提交到 `docs/bench/`；该目录由 `.gitignore` 忽略 `*.csv`。

### 2.4 复现

```sh
# STL profile
cmake -S . -B build/Bench \
  -DCMAKE_BUILD_TYPE=Release \
  -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build/Bench -j

taskset -c 2 ./build/Bench/bin/bench_models \
  --benchmark_min_time=0.2s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

taskset -c 2 ./build/Bench/bin/bench_mixed \
  --benchmark_min_time=0.2s \
  --benchmark_repetitions=3 \
  --benchmark_report_aggregates_only=true

for i in 1 2 3; do
  taskset -c 2 ./build/Bench/bin/bench_tail > /tmp/epcd-tail-$i.csv
done

# C profile
cmake -S . -B build/BenchC \
  -DCMAKE_BUILD_TYPE=Release \
  -DEPCD_BUILD_BENCHMARKS=ON \
  -DSKL_RUNTIME_PROFILE=c
cmake --build build/BenchC -j

# libfiu 注入
taskset -c 2 ./build/Bench/bin/bench_fiu \
  --benchmark_min_time=0.5s \
  --benchmark_repetitions=3
```

## 3. 固定失败与深度梯度

### 3.1 失败路径 P50

单位 ns；`depth=0` 表示叶子直接失败并被调用方处理。

| 方案                      | 0 层 | 10 层 | 100 层 | 1000 层 |
| ------------------------- | ---: | ----: | -----: | ------: |
| `plain`                   |    2 |    12 |     96 |     897 |
| `errno`                   |    6 |    14 |    100 |     901 |
| `std::error_code`         |    3 |    11 |     95 |     771 |
| `epcd_typed_status`（4B） |    3 |    13 |     96 |     897 |
| `epcd_status`（16B）      |    3 |    13 |    121 |     958 |
| `epcd_result`             |    4 |    21 |    201 |    2087 |
| `boost_outcome`           |    6 |    21 |    181 |    3550 |
| `exception`               |  574 |  1548 |   9917 |   93525 |

### 3.2 失败路径 P99

| 方案                      | 0 层 | 10 层 | 100 层 | 1000 层 |
| ------------------------- | ---: | ----: | -----: | ------: |
| `plain`                   |    2 |    14 |     97 |    1123 |
| `errno`                   |    9 |    16 |    101 |     910 |
| `std::error_code`         |    3 |    13 |     95 |     897 |
| `epcd_typed_status`（4B） |    3 |    15 |     98 |     903 |
| `epcd_status`（16B）      |    3 |    14 |    123 |    1070 |
| `epcd_result`             |    8 |    28 |    202 |    2285 |
| `boost_outcome`           |   10 |    30 |    185 |    4015 |
| `exception`               |  591 |  1702 |  10183 |   95309 |

### 3.3 每层传播成本

按 `depth=100 → 1000` 的 P50 粗略估算：

| 方案                | ns / frame |
| ------------------- | ---------: |
| `plain`             |       0.89 |
| `errno`             |       0.89 |
| `std::error_code`   |       0.75 |
| `epcd_typed_status` |       0.89 |
| `epcd_status`       |       0.93 |
| `epcd_result`       |       2.10 |
| `boost_outcome`     |       3.74 |
| `exception`         |       92.9 |

`plain`、`errno`、`std::error_code`、`epcd_typed_status` 基本同档；`Result` 和异常分别进入更高成本区间。

### 3.4 成功/失败差（depth 0）

| 方案                | 成功 P50 | 失败 P50 | 失败/成功 |
| ------------------- | -------: | -------: | --------: |
| `plain`             |        2 |        2 |      1.0× |
| `errno`             |        5 |        6 |      1.2× |
| `std::error_code`   |        3 |        3 |      1.0× |
| `epcd_typed_status` |        2 |        3 |      1.5× |
| `epcd_status`       |        3 |        3 |      1.0× |
| `epcd_result`       |        4 |        4 |      1.0× |
| `boost_outcome`     |        4 |        6 |      1.5× |
| `exception`         |        2 |      574 |  **287×** |

值模型的成功/失败路径基本对称；异常的失败路径单独进入另一个成本区间。

## 4. 关键分析

### 4.1 EPCD typed status 基本贴着纯返回码

```text
depth 0:    plain 2 ns    epcd_typed_status 3 ns
depth 10:   plain 12 ns   epcd_typed_status 13 ns
depth 100:  plain 96 ns   epcd_typed_status 96 ns
depth 1000: plain 897 ns  epcd_typed_status 897 ns
```

`BasicStatus<Domain>` 只存 32-bit value，和纯返回码处于同一量级，说明 typed 分层确实把热路径压到了最小。

### 4.2 Status 的 16B 成本存在，但不是数量级问题

`epcd_status` 在 depth 1000 为 958 ns，`plain` 为 897 ns，约 1.07×；depth 100 为 121 ns vs 96 ns，约 1.26×。

结论：

- 16B 值有复制/返回成本；
- 深度增加时成本仍线性，没有尾部爆炸；
- 对不需要 4B typed 的公共 API，`Status` 仍可接受。

### 4.3 Result<T> 是当前 EPCD 的主要成本点

`epcd_result` 在 depth 1000 为 2087 ns：

- `plain` 的 2.33×；
- `std::error_code` 的 2.71×。

STL profile 下 `Result<int>` 是 24B（`std::variant<int, Error>`）。这不是错误身份层的成本，而是 Result 容器/变体层的复制/返回成本。

热路径优先级：

1. typed `BasicStatus` / `BasicError`；
2. `Status` + out 参数；
3. 不要把 `Result<T>` 放进深层传播链。

### 4.4 Boost.Outcome 在本次配置下更重

`boost_outcome` 在 depth 1000 为 3550 ns，约 `plain` 的 3.96×、`std::error_code` 的 4.60×。

本次使用：

```cpp
boost::outcome_v2::result<int, std::error_code>
```

不能泛化为“Boost.Outcome 总是比 EPCD 慢”；它只说明该配置下 Result 层复制/返回成本更高。

### 4.5 异常的问题不是平均值，而是深度依赖

| 指标                |     异常 |
| ------------------- | -------: |
| 成功 depth 0 P50    |     2 ns |
| 失败 depth 0 P50    |   574 ns |
| 失败 depth 10 P50   |  1548 ns |
| 失败 depth 100 P50  |  9917 ns |
| 失败 depth 1000 P50 | 93525 ns |

- 立即失败约为纯返回码的 287×；
- 1000 层约为纯返回码的 104×；
- 每层约 93 ns 的 unwind 成本。

这不是“异常慢一点”，而是失败路径的成本模型不同：失败开销随传播深度增长。

### 4.6 尾部形态

depth 1000：

| 方案                |   P50 |   P99 | P99/P50 |
| ------------------- | ----: | ----: | ------: |
| `plain`             |   897 |  1123 |    1.25 |
| `errno`             |   901 |   910 |    1.01 |
| `std::error_code`   |   771 |   897 |    1.16 |
| `epcd_typed_status` |   897 |   903 |    1.01 |
| `epcd_status`       |   958 |  1070 |    1.12 |
| `epcd_result`       |  2087 |  2285 |    1.09 |
| `boost_outcome`     |  3550 |  4015 |    1.13 |
| `exception`         | 93525 | 95309 |    1.02 |

值模型的 P99/P50 都在 1.0–1.25；没有看到尾部随深度爆炸。异常的分布形状稳定，但绝对成本与深度强相关。

`plain` 的 1.25 主要来自调度/采样噪声；max 列更易受系统干扰，不能单独作为结论。

## 5. STL profile vs C profile

`SKL_RUNTIME_PROFILE=c` 下 `Result<T>` 使用自定义 tagged union；STL profile 使用 `std::variant`。两者都是 24B（`Result<int>`）。

`bench_models` median（depth=1000，failure）：

| 方案                | STL profile | C profile |        差异 |
| ------------------- | ----------: | --------: | ----------: |
| `epcd_status`       |    995.8 ns | 1189.4 ns |  C 慢约 19% |
| `epcd_typed_status` |    895.6 ns |  894.9 ns |    基本一致 |
| `epcd_result`       |   2092.1 ns | 2123.5 ns | C 慢约 1.5% |
| `erased_rich`       |    891.5 ns |  879.6 ns |    基本一致 |

`bench_tail` P50：

| 方案          | STL profile | C profile |
| ------------- | ----------: | --------: |
| `epcd_status` |     1187 ns |   1053 ns |
| `epcd_result` |     2207 ns |   2483 ns |
| `erased_rich` |      896 ns |    896 ns |

结论：

- 没有观察到自定义 union 带来的稳定收益；
- `Result<int>` 的成本主要不是 `<variant>` 的 tag/index，而是 24B 对象的复制/返回；
- `Status` 的 C/STL 差异在两个 harness 中方向相反，不能归因于 profile，属于代码布局/采样波动；
- 热路径优化应优先减少 `Result<T>` 的使用，而不是替换 variant 实现。

## 6. 成功/失败比例扫描

`bench_mixed` 固定 depth=10，在每 100 次操作中按百分比注入失败。Google Benchmark 3 次重复 median，单位 ns/op：

| 方案                |   0% |   1% |   10% |   50% |    90% |    99% |   100% |
| ------------------- | ---: | ---: | ----: | ----: | -----: | -----: | -----: |
| `plain`             | 11.1 | 11.2 |  11.1 |  11.2 |   11.2 |   11.3 |   11.5 |
| `errno`             | 11.3 | 11.3 |  11.3 |  11.6 |   11.9 |   12.1 |   12.2 |
| `std::error_code`   | 10.9 | 10.8 |  10.8 |  10.4 |   10.2 |    9.9 |   10.1 |
| `epcd_status`       | 11.0 | 10.8 |   9.7 |   7.7 |    5.5 |    4.9 |    4.6 |
| `epcd_typed_status` | 10.9 | 10.9 |  10.8 |  10.9 |   11.0 |   11.0 |   11.0 |
| `epcd_result`       | 17.4 | 17.4 |  17.4 |  18.3 |   19.0 |   19.2 |   19.0 |
| `boost_outcome`     | 17.3 | 17.2 |  17.6 |  18.5 |   19.0 |   19.0 |   19.0 |
| `exception`         |  9.6 | 25.4 | 170.5 | 803.9 | 1456.4 | 1598.1 | 1612.2 |

观察：

- 值模型没有出现“错误率升高 → 吞吐断崖”；
- `epcd_typed_status` 基本完全平坦；
- `epcd_status` 在该 workload 下失败路径反而更短，主要是提前返回和分支预测共同作用，不应外推为“失败永远更快”；
- `Result` / Boost.Outcome 随失败率略有上升，但仍在同一数量级；
- 异常从 1% 开始明显偏离，100% 时约为成功路径的 167×。

## 7. ErasedError 富 payload

`erased_rich` 使用自定义 `ErasedDomain`，payload 是指向 `{ErrorValue, const char*}` 的指针；传播只转发 16B 的 `ErasedError`，到边界调用 `to_error()`。

`bench_tail` P50：

| 方案          | 0 层 | 10 层 | 100 层 | 1000 层 |
| ------------- | ---: | ----: | -----: | ------: |
| `erased_rich` | 3 ns | 12 ns |  96 ns |  896 ns |
| `plain`       | 2 ns | 11 ns |  95 ns |  896 ns |

`bench_models` 的 `BM_erased_rich`（depth=1000）约 891.5 ns；`BM_erased_rich_message` 约 3.59 ns/次。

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

| 方案                |  0 层 |  10 层 |  100 层 |  1000 层 |
| ------------------- | ----: | -----: | ------: | -------: |
| `plain`             |  15.0 |   19.1 |   103.4 |    890.3 |
| `epcd_typed_status` |  15.0 |   20.3 |   110.3 |    898.7 |
| `std::error_code`   |  15.2 |   18.9 |   103.3 |    902.4 |
| `epcd_result`       |  15.6 |   32.4 |   199.7 |   2051.8 |
| `exception`         | 643.7 | 1683.0 | 10631.6 | 100074.2 |

与无注入的 depth=0 相比，`plain` 从约 0.75 ns 变为约 15 ns，说明 `fiu_fail()` 本身有固定调用开销。depth=1000 时该固定开销被传播成本摊薄，`plain` / `std::error_code` / `typed_status` 仍在同一档。

复现：

```sh
cmake -S . -B build/Bench -DCMAKE_BUILD_TYPE=Release -DEPCD_BUILD_BENCHMARKS=ON
cmake --build build/Bench -j
taskset -c 2 ./build/Bench/bin/bench_fiu --benchmark_min_time=0.5s --benchmark_repetitions=3
```

故障注入通过同一个 `epcd/leaf` point 触发，可以直接和 `bench_models` 的非注入失败路径比较；不要用注入后的绝对值直接代表生产路径。

## 9. 当前限制

- 使用 batch=8 的平均值采样，不是逐次 cycle 精确直方图；
- `bench_mixed` 固定 depth=10，没有做每个深度的比例扫描；
- Provider / registry / SICU 翻译没有进入热路径；
- `ErasedError` 只测了传播、`to_error()` 和 `message()`；
- `bench_fiu` 的绝对数包含 libfiu 每次 `fiu_fail()` 的固定开销；
- `std::error_code` / `errno` / `Status` 是 status + out 参数，和 `Result` / 异常的 value-or-error API 形式不同；
- CPU 频率已设为 performance，但仍未隔离 SMT/中断/其他负载。
