# 游戏与软件性能分析实践指南

> 更新时间：2026-08-21  
> 适用范围：游戏客户端、桌面软件、移动应用、Web 应用与后端服务

## 1. 性能分析的目标

性能分析不是简单地打开分析器寻找“最耗时的函数”，而是一个反复验证的过程：

> 明确用户可感知的问题 → 定义指标和预算 → 稳定复现 → 捕获数据 → 找到关键路径 → 提出假设 → 单变量修改 → 对比验证 → 建立回归保护

对于游戏，平均 FPS 很容易掩盖偶发卡顿，因此应优先分析帧时间、长尾分布和超预算帧。

对于一般软件，应从用户行为出发，例如启动、打开页面、搜索、保存、导入文件或发起请求，而不是只观察整体 CPU 使用率。

## 2. 把问题转换成可测指标

| 场景 | 推荐指标 |
| --- | --- |
| 游戏流畅度 | CPU/GPU 帧时间、P95/P99 帧时间、超预算帧数量、卡顿持续时间 |
| 操作响应 | 输入到画面、点击到响应、主线程阻塞时间 |
| 启动和加载 | 冷启动、热启动、首帧、关卡加载时间 |
| 内存 | 稳态占用、峰值、分配速率、泄漏增长率、GC 暂停、显存驻留 |
| 网络 | RTT、抖动、丢包、重传、P95/P99 延迟、带宽 |
| 后端服务 | 吞吐量、P50/P95/P99 延迟、错误率、队列长度 |
| 移动设备 | CPU/GPU 时间、功耗、温度、降频和内存压力 |

### 常见帧预算

| 目标帧率 | 单帧预算 |
| ---: | ---: |
| 30 FPS | 33.33 ms |
| 60 FPS | 16.67 ms |
| 90 FPS | 11.11 ms |
| 120 FPS | 8.33 ms |
| 144 FPS | 6.94 ms |

CPU 和 GPU 通常是流水并行的，不能简单地把两者时间相加。实际分析时应分别检查 CPU 和 GPU 是否能持续满足目标帧预算，以及二者之间是否存在等待和同步气泡。

## 3. 标准分析流程

### 3.1 固定测试场景

性能测试必须尽可能可复现，例如：

- 从主菜单进入同一关卡；
- 使用固定相机路径和角色行为；
- 固定敌人、粒子、灯光和可见物数量；
- 固定分辨率、画质、窗口状态和帧率设置；
- 对一般软件使用相同数据集和操作步骤；
- 对后端服务使用固定请求模型和并发量。

每次记录以下环境信息：

- 构建版本和 Git 提交号；
- CPU、GPU、内存和存储设备；
- 操作系统和显卡驱动版本；
- 分辨率、画质和窗口模式；
- 测试场景、坐标、相机方向或输入脚本；
- 分析器名称、配置和采样方式。

冷缓存和热缓存需要分开测试。移动设备还应分别记录刚启动、升温后以及发生降频后的结果。

### 3.2 使用接近发布版本的构建

推荐使用开启编译优化、保留符号和性能标记的 Profile/Development/Release-like 构建。

Debug 构建会改变内联、容器检查、内存布局和执行速度，不适合代表发布性能。Unity 等引擎的编辑器也会占用 CPU、GPU 和内存，因此最终结论应在目标设备的独立 Player 或打包版本上验证。

分析器本身存在开销，最好同时保存：

1. 不连接分析器时的基准结果；
2. 连接分析器时用于定位问题的 Trace。

### 3.3 先粗分瓶颈

游戏出现慢帧时，先判断属于哪一类：

| 类型 | 常见表现 | 下一步 |
| --- | --- | --- |
| CPU 计算瓶颈 | 某个或多个核心繁忙，CPU 帧时间超预算 | 查看采样调用栈、热点和任务分布 |
| CPU 等待瓶颈 | 主线程卡住但 CPU 利用率不高 | 查看锁、条件变量、I/O、调度和 GPU fence |
| GPU 瓶颈 | GPU 帧时间超预算，降低分辨率后明显改善 | 查看 GPU Pass、shader、带宽、填充率和同步 |
| 内存瓶颈 | GC、页错误、显存换页或分配尖峰与卡顿相关 | 比较内存快照、分配调用栈和驻留变化 |
| I/O 瓶颈 | 加载或运行中出现同步读取、解压和 shader 编译 | 查看文件时间线、队列和主线程等待 |
| 网络瓶颈 | 高 RTT、抖动、丢包或请求长尾 | 查看请求 Trace、协议包、队列和重试 |
| 热降频 | 刚开始正常，运行一段时间后持续变慢 | 记录频率、温度、功耗和帧时间趋势 |

快速判断 GPU 瓶颈的一种方法是临时大幅降低渲染分辨率：

- 帧时间显著改善：大概率与 GPU 像素成本、带宽或填充相关；
- 帧时间基本不变：更可能是 CPU、同步、I/O 或帧率上限。

该方法只适合初步判断。VSync、动态分辨率、帧生成和帧率限制都会干扰结果。

### 3.4 捕获问题发生的时间窗口

不要只看整个运行周期的平均值。先找到一次慢帧、慢请求、启动延迟或内存峰值，再放大到对应时间范围。

建议给代码添加有语义的区间和计数器：

```text
Frame
 ├─ Input
 ├─ AI
 ├─ Physics
 ├─ Animation
 ├─ Visibility
 ├─ RenderSubmission
 └─ AssetStreaming
```

除了时间区间，还可以记录：

- 实体、可见物和 draw call 数量；
- 三角形、粒子和灯光数量；
- 任务队列长度和工作线程利用率；
- 每帧分配字节数和 GC 次数；
- 读取字节数、请求数和网络队列长度。

### 3.5 区分“忙”与“等”

这是 CPU 性能分析中最关键的判断之一：

- CPU 使用率高：用采样调用栈寻找实际执行的热点；
- 主线程卡住但 CPU 使用率低：查看锁、I/O、IPC、调度延迟和 GPU 等待；
- 某函数总耗时很高但不处于关键路径：不一定值得优先优化；
- 某个耗时不大的同步点可能阻断后续所有任务，反而优先级更高。

优化目标应是缩短决定一次帧、一次交互或一次请求完成时间的关键路径，而不是机械地优化耗时排行榜第一名。

### 3.6 提出可验证的假设

一个好的性能假设应当可以被实验推翻，例如：

> 阴影 Pass 占用约 5.8 ms，是当前主要 GPU 瓶颈；临时禁用阴影后 GPU 帧时间应下降约 5 ms。

每次只修改一个主要变量，然后在相同条件下重复测试。比较中位数、P95/P99、超预算帧数量、内存和画质，不能只挑最好的一次结果。

## 4. 工具选择

| 分析层级 | 常用工具 | 适合回答的问题 |
| --- | --- | --- |
| Unity 引擎级 | Unity Profiler、Profile Analyzer、Memory Profiler、Frame Debugger | 哪个引擎模块、脚本或资源慢 |
| Unreal 引擎级 | Unreal Insights、Stat Commands、Memory/Network Insights | Game、Render、RHI、TaskGraph、内存和网络瓶颈 |
| 程序内时间线 | Tracy | 帧、线程、任务、锁、内存分配和自定义计数器 |
| Windows 系统级 | WPR/WPA、Visual Studio Profiler、PerfView | 调度、上下文切换、CPU、磁盘、文件、内存和功耗 |
| Linux/Android 系统级 | Perfetto、`perf`、eBPF 工具 | 调度、频率、调用栈、I/O、内存和跨进程关联 |
| macOS/iOS | Instruments、Time Profiler、Allocations、Leaks、System Trace | CPU、等待、内存、I/O、网络和能耗 |
| CPU 微架构 | Intel VTune、AMD uProf、Linux `perf stat` | 缓存失效、分支预测、内存带宽、NUMA 和并行度 |
| GPU 帧调试 | RenderDoc | draw/dispatch、资源、纹理、管线状态和 shader 调试 |
| DirectX 12 | PIX | CPU/GPU 时间线、GPU Capture、显存、I/O 和队列同步 |
| NVIDIA GPU | Nsight Graphics | GPU Trace、shader、占用率、吞吐和硬件指标 |
| AMD GPU | Radeon GPU Profiler、Radeon Memory Visualizer | wave、barrier、异步计算、缓存和显存 |
| Android GPU | AGI、Android Performance Analyzer、Perfetto | 系统时间线、GPU 计数器和 Vulkan/OpenGL 帧分析 |
| Apple GPU | Metal HUD、Metal System Trace、Xcode GPU Capture | GPU 时间、encoder、CPU/GPU 并行和 Metal 资源 |
| Web | Chrome DevTools Performance/Memory/Network、Lighthouse | 主线程、布局渲染、JavaScript、内存和请求瀑布图 |
| 托管运行时 | Java JFR/JMC、Go pprof、.NET 诊断工具 | CPU、GC、分配、锁、goroutine/thread 和请求热点 |
| 生产环境 | OpenTelemetry + 可观测性后端 | 跨服务请求、指标、日志、长尾延迟和线上回归 |
| 压力与网络 | k6、JMeter、Locust、Wireshark、`tc netem` | 吞吐极限、延迟、丢包、协议和弱网行为 |

### 工具之间的重要区别

- RenderDoc 更接近图形帧调试器，用于回答“这一帧画了什么、资源和状态是否正确”。硬件级 GPU 瓶颈通常还需要 PIX、Nsight、RGP、AGI 或 Metal 工具。
- Tracy 擅长应用内部的低开销时间线、帧、锁和内存事件，但系统级调度和 I/O 仍可使用 WPA 或 Perfetto 补充。
- 采样分析器适合寻找 CPU 热点；手工区间标记适合理解业务阶段；硬件计数器用于判断缓存、分支和带宽问题。
- Sanitizer 主要用于发现内存和线程正确性问题。开启 Sanitizer 后的运行时间通常不能代表发布性能。

## 5. 可跟做的项目和视频

### 5.1 C++ 与 Tracy

- [An Introduction to Tracy Profiler in C++ — CppCon 2023](https://www.youtube.com/watch?v=ghXk3Bk5F2U)
- [Tracy 官方仓库及 examples](https://github.com/wolfpld/tracy)

这条路线适合自研 C++ 程序，涵盖 CMake 接入、`ZoneScoped`、`FrameMark`、CPU 时间线、采样调用栈、多线程、锁和内存事件。

### 5.2 Unity 完整练习

- [How to Profile and Optimize a Game](https://learn.unity.com/tutorial/learn-live-recording-how-to-profile-and-optimize-a-game?architecture=true&projectId=5e71011aedbc2a07f42bd138&uv=2019.3)：使用一个存在性能问题的迷宫游戏，实际定位脚本、光照和遮挡剔除问题。
- [Profile Code to Identify Issues](https://learn.unity.com/tutorial/profile-code-to-identify-issues-2?version=6.0)：包含故意未优化的场景，执行帧预算、捕获、标记、修改和重新测量。
- [Unity Profiler 官方视频教程](https://www.youtube.com/watch?v=xjsqv8nj0cw)：快速熟悉 Profiler 界面。
- [Diagnosing Performance Problems](https://learn.unity.com/tutorial/diagnosing-performance-problems-2019-3?uv=2022.2)：覆盖 CPU/GPU-bound、VSync、GC、物理和慢脚本。

### 5.3 Unreal Engine 与 Unreal Insights

- [Inside Unreal：Unreal Insights 实战视频](https://www.youtube.com/live/af_M38Z325I)
- [Unreal Insights 官方文档](https://dev.epicgames.com/documentation/unreal-engine/unreal-insights-in-unreal-engine?lang=en-US)
- [Unreal 性能分析入门](https://dev.epicgames.com/documentation/unreal-engine/introduction-to-performance-profiling-and-configuration-in-unreal-engine)

第一次练习建议使用 First Person 或 Third Person 模板，故意增加 Actor、动态阴影、Tick 或蓝图逻辑，然后依次使用：

```text
stat unit
stat gpu
profilegpu
Unreal Insights
```

### 5.4 RenderDoc 图形帧分析

- [RenderDoc Quick Start](https://github.com/baldurk/renderdoc/blob/v1.x/docs/getting_started/quick_start.rst)
- [Sascha Willems Vulkan Samples](https://github.com/SaschaWillems/Vulkan)

RenderDoc 的官方快速教程使用 Vulkan Samples 中的 `debugmarker` 示例，带领使用者完成启动、捕获、查看 draw call、资源、管线状态以及调试标记。

### 5.5 NVIDIA GPU 高级案例

- [Optimizing RTX Mega Geometry with Nsight Graphics GPU Trace](https://www.youtube.com/watch?v=F-c0GovaNyc)

该案例基于公开 SDK，从 GPU Trace 指标出发，分析 local memory、stall、atomic 和 shared memory，并展示源码修改后的 Trace Compare。适合掌握基本流程后继续学习。

### 5.6 Perfetto 系统级案例

- [调度阻塞与锁竞争案例](https://perfetto.dev/docs/case-studies/scheduling-blockages)
- [Android 内存分析案例](https://perfetto.dev/docs/case-studies/memory)
- [Perfetto 系统 Trace 入门](https://perfetto.dev/docs/getting-started/system-tracing)

这些案例适合学习“CPU 看起来不忙，但程序为什么仍然卡顿”、跨线程唤醒、锁竞争和系统内存变化。

## 6. Lyra Starter Game 是什么

Lyra Starter Game 是 Epic Games 为 Unreal Engine 5 提供的官方示例游戏。它不是商业游戏，而是一个展示 UE5 推荐工程架构和功能组合的可运行参考项目。

Lyra 大致是一款支持多人联机的第三人称射击游戏，包含：

- C++ 与蓝图混合开发；
- 多人网络复制；
- Gameplay Ability System（GAS）；
- 模块化 Game Feature 插件；
- 武器、伤害、角色状态和技能；
- Enhanced Input 输入系统；
- Common UI 跨平台界面；
- 角色动画、移动和瞄准；
- 多种地图和对战模式。

可以把 Lyra 理解成 Epic 对“中大型 UE5 项目应如何组织代码和功能”的一个完整参考答案。

Lyra 适合研究工程架构、多人射击、GAS、动画、输入、UI 和模块化，也适合在掌握 Unreal Insights 后分析较真实的复杂负载。

Lyra 不适合作为第一次性能分析练习，因为系统、插件和 Trace 事件很多。初学者先使用 First Person 或 Third Person 模板主动制造明显瓶颈，会更容易理解分析过程。

- [Lyra 项目导览](https://dev.epicgames.com/documentation/unreal-engine/tour-of-lyra-in-unreal-engine?lang=en-US)

## 7. 针对当前 C++/CMake 仓库的练习路线

当前仓库以小型 C++/CMake 示例为主，缺少足够稳定的性能负载。推荐新增一个 `performance_lab`，模拟无画面的游戏主循环：

```text
每帧
 ├─ UpdateAI：更新大量实体
 ├─ Collision：寻找附近实体
 ├─ Animation：计算变换
 ├─ Streaming：加载数据
 └─ RenderSubmission：生成渲染命令
```

可以故意加入四种常见问题：

1. 使用 O(N²) 方法进行碰撞或邻居查询；
2. 每帧产生大量 `std::vector` 或字符串临时分配；
3. 多线程争抢同一个 mutex；
4. 在主线程同步读取文件。

然后完成以下闭环：

| 阶段 | 操作 | 产物 |
| --- | --- | --- |
| 建立基线 | Release 构建，固定输入运行足够多帧 | 平均、P50、P95、P99 和慢帧数 |
| 初步定位 | 给每个系统添加 Tracy Zone 和 `FrameMark` | `baseline.tracy` |
| 分析慢帧 | 检查关键路径、线程等待和分配 | 可被验证的瓶颈假设 |
| 优化 | 空间网格、容器复用、减少共享锁、异步读取 | 优化后的实现 |
| 对照验证 | 使用完全相同的输入重新运行 | `optimized.tracy` 和对比表 |
| 系统级验证 | 使用 WPA 检查调度、锁和文件 I/O | `.etl` Trace |

这一练习能够覆盖自研游戏和一般 C++ 软件中最常见的性能问题。完成后再加入 SDL、OpenGL、Vulkan 或 DirectX 渲染，并使用 RenderDoc、PIX、Nsight 或 RGP 分析 GPU，会更加自然。

## 8. 性能实验记录模板

每次优化都可以填写下面的记录：

```text
问题：
用户可感知现象：
测试场景：
目标预算：
硬件与软件环境：
构建版本：

基线：
- P50：
- P95：
- P99：
- 峰值内存：
- 超预算次数：

Trace 时间范围：
关键路径：
假设：
预期变化：

修改内容：

修改后结果：
- P50：
- P95：
- P99：
- 峰值内存：
- 超预算次数：

是否支持原假设：
是否引入画质、内存、功耗或稳定性回归：
结论与下一步：
```

## 9. 常见误区

- 只看平均 FPS，不看帧时间分布和慢帧；
- 使用 Debug 或编辑器数据代表发布版本；
- 在不同设备、分辨率或内容下比较优化前后结果；
- 一次修改多个变量，最后无法确认真正原因；
- 只优化 CPU 热点，不检查它是否位于关键路径；
- 把高内存占用直接等同于内存泄漏；
- 忽略分析器开销、符号缺失和采样偏差；
- 在 VSync 或帧率上限下根据利用率判断瓶颈；
- 只验证性能改善，不检查画质、正确性、功耗和稳定性；
- 完成一次优化后不建立自动化回归测试。

## 10. 最小可行工具链

通常不需要安装所有工具。一个项目先具备以下五层即可：

1. 一个引擎或语言级分析器；
2. 一个系统级时间线工具；
3. 一个目标 GPU 对应的分析器；
4. 一个内存快照或分配分析器；
5. 一个能够重复运行并输出原始数据的基准测试程序。

对于当前 Windows C++ 项目，可从下面的组合开始：

> Tracy + WPR/WPA + 自动化帧循环基准 + 内存分配统计

加入图形渲染后，再补充：

> RenderDoc + PIX/Nsight/RGP 中与目标 API 和 GPU 对应的一种工具

最终应将关键场景做成自动化性能测试，在持续集成中保存历史趋势并设置预算门槛，防止后续功能重新消耗已经释放的性能空间。

