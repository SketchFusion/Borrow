# Borrow 实验代码

论文 *Bit-Borrowing and Denoising Framework for Non-uniform Flow Estimation*（IEEE TON，稿件号 TNET-2026-00215.R1）配套的 C++ 实验工程：在低位宽计数器上通过「借位」扩展计数范围，并用相邻计数器估计噪声实现去噪查询，在 CM / CU / Count sketch 与 VI-CBF 上与多种基线对比。

工程是 **header-only** 的：算法全部定义在 `.h` 中，`.cpp` 只是实验驱动；没有 CMake / Makefile，靠 VS Code 任务或命令行逐个编译。

> **版本对应**：`D:/Borrow/borrow-ton.pdf` 是论文当前稿；`Borrow_minor_revision.pdf`（2026-12-03）是作者回复信，包含尚未合入正文的修订承诺（重写 Theorem 4、修正 Fig. 29/30 数值、补 VI-CBF-DN fallback 等）。两者不是同一版本，核对时不要混用。

---

## 1. 环境与编译

| 项 | 说明 |
|---|---|
| 编译器 | MSYS2 UCRT64 MinGW `g++`（`D:\msys64\ucrt64\bin\g++.exe`） |
| 标准 | 需 C++17（`exp.h` 用了结构化绑定 `for (auto const& [k,v] : ...)`） |
| IDE | VS Code，`.vscode/tasks.json` 的 `cppbuild` 任务把「当前活动文件」编译成同名 `.exe` |

```bash
# 在项目根目录执行
g++ -O2 -std=c++17 main.cpp             -o main.exe
g++ -O2 -std=c++17 theta_exp.cpp        -o theta_exp.exe
g++ -O2 -std=c++17 mem_exp.cpp          -o mem_exp.exe
g++ -O2 -std=c++17 cbf_fpr_exp.cpp      -o cbf_fpr_exp.exe
g++ -O2 -std=c++17 throughput_cu_c_exp.cpp -o throughput_cu_c_exp.exe
```

> VS Code 默认任务带 `-g` 且**没有** `-O2`。吞吐类实验必须手动加 `-O2`，否则数据不可比（`throughput_simd_cu_c_exp.cpp` 的输出也标注了 `Build: g++ -O2`）。

### 数据集

流 ID 是 **13 字节定长**的二进制记录（`fread(buf, 13, 1, fp)`），路径在源码中硬编码：

| 路径 | 用途 |
|---|---|
| `d:\Borrow\pyramid_denoise\caida18.dat` | 主数据集，`exp.h` 及多数实验 |
| `d:\CAIDA19.dat` | CAIDA19 变体（`*_caida19.cpp`） |
| `d:\Borrow\Denoising_plugin\data\CAIDA19.dat`、`caida16-4.dat` | `top_flows_analysis.cpp` 等分析脚本 |

换机器需替换这些路径；文件打不开时 `exp.h` 打印 `CRITICAL ERROR` 并直接返回，结果全为 0。

---

## 2. 快速开始

`main.cpp` 是交互式入口：运行时输入一个输出文件名（含 `.txt`），结果写到 `D:\<文件名>`。

- 默认参数：5,000,000 个包、`arr=4` 个哈希数组、内存 200/400/600/800/1000 KB、每档 5 轮重复
- 默认只跑 **ID 8（Borrow-CM 去噪）**；改算法把 `main.cpp:60` 的 `sketch8` 换成其他编号，或直接传整数字面量
- 输出列：`memory(KB) ARE sigma AAE sigma ele_are sig ele_aae sig recall precision F1-Score`

评价口径：`ARE`/`AAE` 为全流平均相对/绝对误差；`ele_*` 只统计频率 top 1% 且 ≥ 大流阈值的流；`recall/precision/F1` 按大流阈值判定。阈值由 `exp.h:31` 的 `threshold`（默认 `1e-4`，即 `1e-4 × N`）或 `heavy_threshold_val` 显式覆盖（脚本里常用 200）。

---

## 3. 核心代码

统一接口在 `sketch.h::class_sketches`：所有算法继承它并实现 `Insert / Query / borrow_insert / borrow_query / borrow_query_with_noise / sead_insert / sead_query_denoise / Insert1 / Query1 / Query_denoise` 等虚函数。`exp.h` 只依赖该接口，因此新增基线只需实现虚函数并加一个 ID 分支。

| 文件 | 作用 |
|---|---|
| `borrow.h` | 借位核心位运算：`get_signbits`、`get_val`、`add_one`、`add_next`、`again_borrow`、`big_adding`、`get_true_value` |
| `params.h` | 计数器参数 `COUNTER_SIZE=8`、`l_sign=2`、`LOW_HASH_NUM=4`；SEAD 用 `COUNT_BITS=2`/`SIGN_BITS=6` 与 `sead_drand48()` |
| `sketch.h` | 抽象基类 `class_sketches` |
| `cmsketch.h` | CM sketch 全量实现：`borrow_insert`(122/142)、`borrow_query`(417)、**`borrow_query_with_noise`(431)**、`sead_insert`(604)、`sead_query`(642)、`seadd_insert`(688)、`sead_query_denoise`(792)，以及 SIMD / notech / idle / both 消融变体 |
| `cusketch.h` / `csketch.h` / `asketch.h` | CU / Count / A sketch 的原生、Borrow、SEAD 版本 |
| `pcmsketch.h` / `PCSketch.h` / `PCUSketch.h` | Pyramid（PCM / PC / PCU） |
| `Tailored.h` / `SSVS.h` / `BIT_CM_ver2.h` / `bitmatcher.h` | TailoredSketch、SSVS、CodingSketch、BitMatcher |
| `CBF.h` | Counting Bloom Filter 与 `borrow_query_with_noise()` 去噪查询 |
| `bobhash.h` / `MurmurHash.h` / `data_loader.h` | 哈希与数据加载辅助 |
| `exp.h` / `exp1.h` | 主实验框架 `CAIDA_experiment()` / 旧版框架 |

**Borrow 本体不是单独的类**，而是「低位计数器 + 各 sketch 的插入/查询/去噪封装」：计数器用 `l_sign` 位作借位标记、其余位存计数，溢出时经 `add_next` / `again_borrow` 向相邻计数器借位；去噪主逻辑在 `cmsketch.h:431`，用相邻计数器估计噪声并按 `theta` 门限扣除。

### 与论文算法的对应

论文 IV-B 的去噪估计量为 `M = min_i Ŝ_i(f)`、`Z = min_{i,1≤j≤r} C_i[h_i(f)+j]`、`I = 1{M > θZ}`、`Ŝ_DN = M − I·Z`。`cmsketch.h:431-451` 逐项实现该式，并把 `r` 固定为 1（只检查 `idx+1`）；解码当前计数器读 `idx/idx+1`，解码邻居再读 `idx+1/idx+2`，因此每行最多访问 `r+2 = 3` 个计数器，与论文的 `d(1+r)` 访问开销分析一致。

`cmsketch.h` 的 `flow_max_depth` 只记录到 2，`again_borrow` 只检查两个后继，对应回复信确认的 `Lmax = 2`；超过精确借位范围后回退到 High-bits Recording。

---

## 4. 算法编号与对比算法

### `exp.h::CAIDA_experiment` 的 ID 映射

| ID | 算法 | 类 | 插入 | 查询 |
|---|---|---|---|---|
| 8 | Borrow-CM（**去噪**） | `CMSketch` | `borrow_insert` | `borrow_query_with_noise(theta)` |
| 9 | Borrow-CM（不去噪） | `CMSketch` | `borrow_insert` | `borrow_query` |
| 10 | Pyramid / PCM（去噪） | `PCMSketch` | `Insert1` | `Query_denoise(theta)` |
| 11 | SEAD-CM（去噪） | `CMSketch` | `sead_insert` | `sead_query_denoise(theta)` |
| 12 / 13 | CodingSketch | `CodingSketch` | `Insert` | `Query` |
| 14 | Tailored（去噪） | `Tailored` | `Insert` | `Query_denoise(theta)` |
| 15 | SSVS（去噪） | `SSVS` | `borrow_insert` | `Query_denoise(theta)` |
| 16 | Tailored（不去噪） | `Tailored` | `Insert` | `Query` |
| 17 | SSVS（不去噪） | `SSVS` | `Insert` | `Query` |
| 其他 | 原始 CM | `CMSketch` | `Insert` | `Query` |

内存换算见 `exp.h:54-74`：Borrow 类按 `COUNTER_SIZE` 位/计数器分配，其余按 32 位计数器。`Tailored`/`SSVS` 已覆写 `borrow_insert` 转发到自身 `Insert`，故 ID 15 走 Borrow 插入分支不会空转。

### 对比算法源码位置

| 算法 / 框架 | 位置 | 备注 |
|---|---|---|
| 原始 CM / CU / C / A | `cmsketch.h`、`cusketch.h`、`csketch.h`、`asketch.h` | `Insert()` / `Query()` |
| Pyramid（PCM / PCU / PC） | `pcmsketch.h`、`PCSketch.h`、`PCUSketch.h` | 官方版另见 `D:/Borrow/pyramid_denoise/` 下 `PCMSketch.h`、`PCUSketch.h`、`PCSketch.h`、`PASketch.h`、`main.cpp` |
| SEAD-S / SEAD-D | `cmsketch.h`、`cusketch.h`、`csketch.h` | `sead_insert/sead_query` 与 `seadd_insert/seadd_query` |
| SEAD-CBF | `D:/Borrow/borrow/BORROW_CBF/cbf-sead.h` | `SEAD_CBF` |
| TailoredSketch | `Tailored.h` | 三层结构，含 `Query_denoise`、`present_plain/present_denoise` |
| SSVS | `SSVS.h` | 变长计数器，含去噪与 FPR 接口 |
| CodingSketch | `BIT_CM_ver2.h` | 分层位编码 sketch，代码内称 "Coding" |
| BitMatcher | `bitmatcher.h` | 指纹桶 + 位级计数调整 |
| CBF / Borrow-CBF / VI-CBF | `CBF.h`；`D:/Borrow/borrow/BORROW_CBF/cbf-borrow.h`、`vicbf-borrow.h` | Bloom Filter 分支实验 |
| Cold Filter | `D:/Borrow/Denoising_plugin/src/`、`D:/Borrow/borrow/BF-denoise/.../src/` | 论文动机实验，非主对比框架 |

### 论文对比集与本地缺口

论文正文 Fig. 14 明确列出的基础框架对比是 **CM、Pyramid、SEAD-S / SEAD-D、Stingy、SALSA、SSVS、ABC、Borrow**；**TailoredSketch** 用于去噪对比（Figs. 20/28），不在 Fig. 14 的基础框架对比中。本仓库已有 Pyramid / SEAD / SSVS / Tailored 的实现；**Stingy、SALSA、ABC 没有按算法名标注的独立源码**，也未出现在相关压缩包清单或旧可执行文件字符串中。不要把它们与 `CodingSketch` / `BitMatcher` 等同，这三份实现需另行补齐。

### 论文实验设置（Section VI-A）

| 项目 | 设置 |
|---|---|
| 数据集 | CAIDA16 / 18 / 19；每段 3,000,000 包；多个不重叠 segment 取均值 |
| 内存 | 200 / 400 / 600 / 800 / 1000 KB（Fig. 12 的理论图另用 0.2–2 MB） |
| 计数器位宽 | CM / CU / Count 32 bit；Pyramid / Stingy 默认；SEAD / SSVS / SALSA / Borrow 8 bit；ABC 12 bit；VI-CBF 16 bit，其框架版 8 bit |
| 哈希 | Bob Hash，不同初始 seed |
| 指标 | ARE、AAE、FPR、Precision、Recall、F1-Score、Mpps |
| 大象流 | 频率 top 1%；CAIDA16 / 18 / 19 的边界分别为 202 / 117 / 143 包 |
| 去噪 | θ∈{3,5,7,9}，默认 θ=5；回复信确认 d=4、r=1、Lmax=2 |

---

## 5. 实验驱动与结果文件

| 脚本 | 内容 | 主要输出 |
|---|---|---|
| `main.cpp` | 内存梯度 × 单一算法（默认 ID 8） | `D:\<输入名>.txt` |
| `theta_exp.cpp` | θ∈{3,5,7,9} × {Borrow, Pyramid, SEAD, Tailored, SSVS} | `theta_experiment_results.txt` |
| `mem_exp.cpp` | 内存梯度 × {Tailored, SSVS} × {去噪, 不去噪} | `mem_experiment_results_theta1.txt` |
| `cbf_fpr_exp.cpp` | CBF / SSVS / Tailored 的 FPR，CAIDA18 + CAIDA19 | `cbf_fpr_results_caida{18,19}.txt` |
| `throughput_*_exp.cpp` | Plain / Pyramid / SEAD-S / SEAD-D / Borrow 各变体吞吐，含 SIMD 与 CU/C 版本 | `throughput_*_results*.txt`、`throughput_final_report.txt` |
| `borrow_*_exp.cpp`、`*denoise_exp.cpp`、`top_flows_analysis.cpp` | 借位深度/标志统计、相邻计数器与大流去噪的机制分析 | `borrow_*_stats.txt`、`adjacent_*_results.txt`、`heavy_*_results.txt` |
| `verify_*.cpp`、`debug_*.cpp`、`diag_*.cpp` | SIMD 正确性、确定性、精度校验 | 控制台 / 少量 txt |

根目录已有的 `.exe` 与 `*_results.txt` / `*_log.txt` 是历史运行结果；重新编译会覆盖同名 `.exe`。

---

## 6. 主要参数

| 参数 | 位置 | 默认值 / 说明 |
|---|---|---|
| `COUNTER_SIZE` / `l_sign` | `params.h:20-21` | 8 / 2；可改 12/3、16/3、24/4 |
| `LOOP_NUM` | `params.h:17`、`exp.h:32` | 5 轮重复，取均值与样本标准差 |
| `arr` | `main.cpp:46` 等 | 4 个哈希数组 |
| `mem` | 各脚本 | 200–1000 KB 梯度 |
| `theta` | `CAIDA_experiment` 形参 / 各脚本 | 默认 5.0，去噪门限 |
| `r` | `cmsketch.h:442` | 硬编码为 1，只检查一个后继计数器 |
| `Lmax` | `cmsketch.h` 的 `flow_max_depth` | 2，超过后回退 High-bits Recording |
| `threshold` | `exp.h:31` | `1e-4`；可用 `heavy_threshold_val` 覆盖 |
| `number` | 各脚本 | 3,000,000 或 5,000,000 包 |

`params-coding.h`、`params-tailored.h` 是 CodingSketch / Tailored 的独立参数副本，改主参数时留意是否需要同步。

---

## 7. 已知问题与注意事项

1. `main.cpp:31` 提示 `0~14`，但变量只声明了 `sketch0..sketch11` 与 `sketch14`；跑 12/13/15/16/17 需自行声明变量或直接传数字。
2. `theta_exp.cpp:16` 注释把 ID 8 写成「BORROW 无去噪」，与 `exp.h:131` 实际调用 `borrow_query_with_noise` 相反：**ID 8 是去噪，ID 9 才是不去噪**。
3. `pcmsketch.h:228-272` 的 `Insert/Query/borrow_*/sead_*` 是空壳；Pyramid 真实路径是 `Insert1`（→ `carry` / `down_carry`）、`Query1`、`Query_denoise`。
4. `exp.h:198-202` 的 `stats_borrow_flags` 统计被注释（`LOOP_NUM>1` 时 `s[0]` 被 swap 清空会崩溃），需单独跑 `borrow_stats_exp.cpp` / `final_borrow_stats_exp.cpp`。
5. 数据路径全部硬编码，且 `d:\` 与 `D:\\` 写法混用，跨机器需逐个替换。
6. `exp.h:30` 的全局 `char insert[36M][15]` 常驻约 540 MB，注意内存余量。
7. 上级目录 `D:/Borrow/borrow/borrow&对比算法/` 目前为空；`BloomFilter/` 下的 NBF/HBF/PBF 属于另一个 Bloom Filter 项目，不是 Borrow 论文主对比集。
8. **Count Sketch 的符号性与论文不符**：`csketch.h:135-168` 用 `g` 哈希做 +1/−1，是 signed Count Sketch；论文回复信称 Figs. 15/17/29 用的是 unsigned variant（只 +1）。需确认是论文描述有误，还是本地代码版本偏旧。
9. **重复次数口径不同**：本地 `LOOP_NUM=5` 且每轮 `fseek` 回文件头读同一段数据；回复信称论文用 5 个不重叠 segment × 3 个随机种子 = 15 次独立运行。Table 2–5 的 SD 不能直接与本地结果对应。
10. **VI-CBF-DN fallback 缺失**：`BORROW_CBF/vicbf-borrow.h:147` 的 `borrow_query_with_noise()` 直接返回 0；`CBF.h:128` 只做 `min−noise`，没有回复信 Algorithm 1 的“减噪后成员测试失败则用未减噪值重测”分支。
11. **吞吐数字是旧稿口径**：论文当前稿 Fig. 30 写 16.78% / 22.61%，回复信已更正为 16.67% / 23.43%；Fig. 29 当前稿把 CAIDA18/19 平均吞吐都写成 6.863 Mpps，回复信要求改成 per-bar 值。本地 `throughput_cu_c_results*.txt` 与回复信部分吻合（CAIDA18 CM 7.215、C 6.334；CAIDA19 CM 7.042），但 CU/C 的另一些数值仍不一致。

---

## 复现建议

确认 `caida18.dat` 就位 → 编译运行 `theta_exp.cpp`，对照 `theta_experiment_results.txt` → 依次跑 `mem_exp.cpp`、`cbf_fpr_exp.cpp`、`throughput_*_exp.cpp` → 需要单算法细看时改 `main.cpp:60` 的编号。吞吐类脚本统一用 `-O2` 编译。

核对论文时以回复信的最新修订为准，重点检查 Theorem 4、Fig. 29/30 和 VI-CBF-DN；这些修订尚未全部合入 `borrow-ton.pdf` 当前稿。
