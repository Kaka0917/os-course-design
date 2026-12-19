# OSim 第 1~8 层：最小内核 + 进程 + 调度 + 同步 + 死锁 + 内存 + 文件 + 线程 + Win32 GUI

## 这一版包含什么

**第 1 层（`[L1]`）**

1. 虚拟时钟 + `advanceTick()` 主循环；
2. 进程控制块 + 进程表 + 基础状态（创建 / 活动就绪 / 执行 / 终止）；
3. FCFS 调度；
4. 控制台命令：`create / ps / run / step / trace / gantt / stat / kill`；
5. Win32 图形界面：顶部状态栏、进程表、创建表单、单步/运行/播放/终止/重置、甘特图、最近事件。

**第 2 层（`[L2]`）**

1. 启用全部 7 个状态：活动/静止就绪、活动/静止阻塞；
2. 四个进程控制原语：`block / wakeup / suspend / activate`；
3. 7×7 状态迁移表，非法迁移直接拒绝；
4. 阻塞队列 `blockedQueue_`，静止状态直接扫描进程表；
5. 控制台命令：`block / wakeup / suspend / activate / queues`；
6. GUI 右键进程行：阻塞 / 唤醒 / 挂起 / 激活（按当前状态自动置灰）。

**第 3 层（`[L3]`）**

1. 四种调度算法：FCFS / RR / SJF / 优先级；
2. RR 支持时间片，时间片用完 `Running -> Ready` 并放回队尾；
3. `sched / quantum / compare` 命令；
4. `compare` 用同一组进程分别跑四种算法，输出平均周转、平均带权、平均等待、CPU 利用率、调度次数；
5. GUI 顶部“调度”菜单：算法切换、RR 时间片 1~5、“算法对比...”。

**第 4 层（`[L4]`）**

1. 命名计数信号量：`Semaphore` + 等待队列；
2. P/V：`sem wait` / `sem signal`；
3. P 操作把运行进程挂到信号量等待队列，复用第 2 层 `block`；
4. V 操作唤醒等待者，复用第 2 层 `wakeup`；
5. 二进制信号量 `mutex` 演示互斥；
6. `BoundedBuffer` 有界缓冲区 + `empty/full/mutex` 三信号量，实现生产者-消费者；
7. GUI 顶部“同步”菜单：P/V、生产/消费、信号量 / 缓冲区状态；
8. `MessageQueue` 进程信箱 + `send/receive`，GUI 顶部“通信”菜单。

**第 5 层（`[L5]`）**

1. `ResourceManager`：R1/R2/R3 资源矩阵；
2. `Allocation / Max / Need / Available`；
3. 银行家算法：请求先试分配，再安全检查，不安全回滚；
4. 安全性检查 + 安全序列；
5. 死锁/不安全检测、强制分配演示、终止进程释放资源；
6. GUI 顶部“死锁”菜单：申请/释放、安全性检查、死锁检测、资源状态。

**第 6 层（`[L6]`）**

1. `MemoryManager`：物理帧、页表、交换区；
2. 缺页 → 进程阻塞 2 tick → 唤醒 → 重新调度；
3. FIFO / LRU / Clock 页面置换，脏页写回交换区；
4. 逻辑地址 → 页号/偏移 → 帧号/物理地址；
5. 挂起/换出把页写到交换区，激活后按需换入；
6. GUI 顶部“内存”菜单 + 底部“内存”页签；
7. 内存页签顶部“算法状态带”：FIFO/LRU 淘汰顺序、Clock 指针和 R 位。

**第 7 层（`[L7]`）**

1. `FileManager`：32 个外存块 × 1KB，单级目录；
2. FCB + 链接分配：块内有 `next` 指针；
3. 文件创建、追加 1KB、读取、删除；
4. 空闲块位图、块链、文件内容预览；
5. GUI 顶部“文件”菜单 + 底部“文件”页签。

**第 8 层（`[L8]`）**

1. `ThreadManager`：TCB、线程状态、每进程一个主线程 T1；
2. 线程创建、终止、阻塞、唤醒；
3. 进程获得 CPU 时线程按 2 tick 时间片轮转；
4. 线程共享进程的地址空间、文件、信号量；
5. GUI 顶部“线程”菜单 + 底部“线程”页签。

> 代码导读：[OSim第2层代码阅读笔记.docx](../docs/OSim第2层代码阅读笔记.docx)（5 页：7 状态、四个原语、[L2] 代码地图）；[OSim第3层代码阅读笔记.docx](../docs/OSim第3层代码阅读笔记.docx)（4 页：四种算法、时间片、[L3] 代码地图）；[OSim第4层代码阅读笔记.docx](../docs/OSim第4层代码阅读笔记.docx)（5 页：信号量、P/V、生产者-消费者、[L4] 代码地图）；[OSim第5层代码阅读笔记.docx](../docs/OSim第5层代码阅读笔记.docx)（4 页：银行家算法、安全性检查、[L5] 代码地图）；[OSim第6层演示文档.docx](../docs/OSim第6层演示文档-最终版.docx)（5 页：内存页签、地址变换、读/写页、FIFO/LRU/Clock）；[OSim第7层演示文档.docx](../docs/OSim第7层演示文档.docx)（4 页：文件页签、目录、链接分配、文件读写）；[OSim第8层演示文档.docx](../docs/OSim第8层演示文档.docx)（4 页：线程页签、TCB、线程状态、时间片轮转）；[完整演示文档](../docs/操作系统模拟系统-课程设计演示文档.docx)（15 页：八层功能答辩流程 + 核心算法代码）；[答辩讲稿](../docs/操作系统模拟系统-答辩讲稿.docx)（8 页：10 分钟主稿 + 3 分钟精简版 + 追问应答）；[C++虚函数与Scheduler.docx](../docs/C++虚函数与Scheduler.docx)（6 页：虚函数/vtable/虚析构）。
> 课程设计报告：[操作系统模拟系统-课程设计报告.docx](../report/操作系统模拟系统-课程设计报告.docx)（27 页：需求分析、总体设计、详细设计、实现与测试、总结、参考文献、附录）。

## 编译与运行

用 Visual Studio 2022 打开 `OSim.sln`，选 `x64` + `Debug`。解决方案里有两个项目：

- `OSim`：控制台版。右键“设为启动项目”，按 `F5`；或运行 `bin\Debug\OSim.exe`。
- `OSimGui`：图形版。右键“设为启动项目”，按 `F5`；或运行 `gui\bin\Debug\OSimGui.exe`。

**只想看图形界面**：直接打开 `OSimGui.sln`，按 `F5`，不会和控制台项目混。

命令行构建：

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe" `
  "OSim.sln" /p:Configuration=Debug /p:Platform=x64
```

## 图形界面

![OSim GUI 预览](../docs/figures/OSimGui预览.png)

启动后会预置示例进程 A(5)、B(3)，可以直接：

- 点“单步”推进 1 tick；
- 点“运行 10”连续推进；
- 点“播放”每 250ms 自动推进；
- 在进程表里点一行选中，再点“终止选中”；
- 右键进程行：阻塞 / 唤醒 / 挂起 / 激活；
- 顶部“调度”菜单：FCFS / RR / SJF / 优先级，RR 时间片可选 1~5，“算法对比...”看四种算法；
- 顶部“同步”菜单：P/V(mutex/empty/full)、生产一个物品、消费一个物品、“信号量 / 缓冲区状态...”；
- 顶部“通信”菜单：发送测试消息、接收选中进程的消息、信箱状态；
- 顶部“死锁”菜单：申请/释放 R1~R3、安全性检查、死锁检测、强制分配、资源状态；
- 顶部“内存”菜单：读页/写页 0~3、FIFO/LRU/Clock、挂起并换出选中进程、地址变换、内存状态；
- 顶部“文件”菜单：初始化文件系统、创建示例文件、追加 1KB、读取/删除选中文件、文件系统状态；
- 顶部“线程”菜单：为选中进程创建线程、终止/阻塞/唤醒选中线程、线程状态；
- 底部“甘特图 / 最近事件 / 内存 / 文件 / 线程”五个页签，“线程”页签显示线程状态和 CPU tick；
- 进程表底部显示当前策略、信号量值、缓冲区占用、资源 Available 和内存帧数；
- 在右上角表单里输入名称 / 总需 CPU / 优先级 / 内存，点“创建进程”。

命令行参数：

```text
OSimGui.exe --demo
OSimGui.exe --demo --screenshot preview.bmp
OSimGui.exe --memory
OSimGui.exe --files
OSimGui.exe --threads
OSimGui.exe --deadlock-demo
```

- `--demo`：预置 5 个进程（A~E），推进到 t=13，并让 D 活动阻塞、E 静止就绪；
- `--memory`：直接打开底部“内存”页签，便于截图/答辩；
- `--memory-demo`：预置 3 个 16KB 进程并访问页 0~3，直接展示缺页/置换；
- `--files`：直接打开底部“文件”页签；
- `--threads`：直接打开“线程”页签，并给 A、B 各加一个 T2；
- `--deadlock-demo`：直接构造 t=9 的不安全资源状态，答辩时从安全性检查开始；
- `--screenshot <文件>`：把当前仪表盘渲染成 BMP 后退出，可直接插报告。

界面不依赖 Qt / ImGui 等第三方库，只用了 Win32 + GDI。

## 第 2 层控制台试一下

```text
create A 10 1
create B 4 2
step          # t=1，A 执行
block 1       # A -> 活动阻塞
queues
wakeup 1      # A -> 活动就绪
suspend 1     # A -> 静止就绪
activate 1    # A -> 活动就绪
run 1         # t=2，B 执行
suspend 2     # B -> 静止就绪
activate 2    # B -> 活动就绪
run 20
stat
trace
```

预期关键迁移：

```text
t=1  P1 执行 -> 活动阻塞       block
t=1  P1 活动阻塞 -> 活动就绪   wakeup
t=1  P1 活动就绪 -> 静止就绪   suspend
t=1  P1 静止就绪 -> 活动就绪   activate
t=2  P2 执行 -> 静止就绪       suspend
t=2  P2 静止就绪 -> 活动就绪   activate
```

统计：A 完成 11、周转 11、带权 1.10；B 完成 14、周转 14、带权 3.50；平均周转 12.50，平均带权 2.30。

## 第 3 层控制台试一下

```text
create A 7 3
create B 4 1
create C 2 2
compare
sched rr
quantum 2
run 20
gantt
trace
```

`compare` 预期：

```text
算法              平均周转  平均带权  平均等待  CPU利用率   调度次数
FCFS              10.33     3.42      6.00      100.00%     3
RR (q=2)          9.67      2.45      5.33      100.00%     7
SJF               7.00      1.45      2.67      100.00%     3
PRIO              7.67      1.95      3.33      100.00%     3
```

RR 甘特图近似：

```text
A  |##    ##  ###|
B  |  ##    ##   |
C  |    ##       |
   +-------------+
   t = 1 .. 13
```

trace 中会出现 `dispatch -> preempt -> dispatch` 循环；`preempt` 就是时间片用完。

## 第 4 层控制台试一下

```text
create A 10 1
create B 10 1
sem create mutex 1
sem create empty 1
sem create full 0
step                 # A 执行
sem wait empty       # empty: 1 -> 0
sem wait empty       # empty: 0 -> -1，A 阻塞，进等待队列
ps
sem list
step                 # B 执行
sem signal empty     # 唤醒 A，empty: -1 -> 0
ps
run 30
```

预期：

- `ps` 里 A 是 `活动阻塞`，备注 `阻塞:信号量`；
- `sem list` 里 `empty = -1`，等待队列 `P1`；
- `sem signal empty` 后 A 回到 `活动就绪`，等待队列清空；
- `trace` 里能看到 `sem_wait -> block -> wakeup`。

互斥用二进制信号量：

```text
sem create mutex 1
sem wait mutex       # 当前运行进程拿到锁，mutex = 0
sem signal mutex     # 释放锁，mutex = 1
```

生产者-消费者在 GUI 里演示：

```text
同步 → 生产一个物品
同步 → 消费一个物品
同步 → 信号量 / 缓冲区状态...
```

生产者/消费者都作用于当前选中的运行中进程；默认 `empty=3`、`full=0`、`mutex=1`，缓冲区容量 3。

## 状态迁移表

| 从 \ 到 | 创建 | 活动就绪 | 静止就绪 | 执行 | 活动阻塞 | 静止阻塞 | 终止 |
|---|---|---|---|---|---|---|---|
| 创建 | - | 允许 | 允许 | - | - | - | - |
| 活动就绪 | - | - | 允许 | 允许 | - | - | 允许 |
| 静止就绪 | - | 允许 | - | - | - | - | 允许 |
| 执行 | - | 允许 | 允许 | - | 允许 | - | 允许 |
| 活动阻塞 | - | 允许 | - | - | - | 允许 | 允许 |
| 静止阻塞 | - | - | 允许 | - | 允许 | - | 允许 |
| 终止 | - | - | - | - | - | - | - |

实现位置：`ProcessManager::isLegalTransition` 的 7×7 表，`transitionTo` 统一做
“查表 → 出旧队列 → 改状态 → 进新队列”。

## 分层标记约定

- `[L1]`：第 1 层已有代码；
- `[L2]`：第 2 层新增/修改代码；
- `[L3]`：第 3 层新增/修改代码；
- `[L4]`：第 4 层新增/修改代码；
- 每个文件顶部有一段 banner，列出本文件涉及的层；
- 新函数/新代码块前写 `// [L6] 说明`；
- 没有层标记的旧代码默认属于更早的层；
- 后续第 7 层用 `[L7]`，以此类推。

## 这几层刻意没做的事

- 没有真实 I/O；缺页用 2 tick 模拟，I/O 事件仍是后续占位；
- 第 6 层实现了挂起换出和按需换入；
- SJF 和优先级都是非抢占的，没有 aging；
- 对比模拟假设所有进程同时到达；
- 第 4 层只做了信号量、二进制互斥、生产者-消费者和信箱通信；管程/读者-写者按项目范围不做；
- 信号量不检查“谁持有锁”，V 操作可以来自外部命令；
- 第 5 层检测用的是安全性检查，不是完整 wait-for 图环检测；资源请求失败直接拒绝/回滚，没有资源等待队列；
- 第 6 层页面访问由 GUI 触发，读/写页菜单只提供 0~3；交换区固定 32 槽；
- 第 7 层只有单级目录和链接分配；连续分配、索引分配、FAT、磁盘调度留作理论对照；
- 文件内容在内存中的模拟外存块里，不真实落盘；
- 第 8 层是模拟线程，不调用 Windows 真线程；不做线程栈/TLS，线程时间片固定 2 tick。

## 开发约定（2026-11-13）

- 控制台 `OSim.exe` 保留现状，**不再新增功能、不再同步维护**；
- 后续层只做 `Kernel` API + `OSimGui` 菜单/面板，以 GUI 操作为验收标准；
- 已完成的第 1~8 层控制台命令保留，但不回删、不扩展；
- 详见 [docs/开发约定.md](../docs/开发约定.md)。

> 已知问题/暂缓修改：[docs/修改日志.md](../docs/修改日志.md)。

## 代码地图

```
src/                         # 内核 + 控制台版，所有源码平铺
  Types.h                    # [L1] ProcessState；[L2] BlockReason
  Config.h / Text.h / Trace.h / Trace.cpp
  ProcessControlBlock.h      # [L1] PCB 字段；[L2] blockReason
  ProcessManager.h / .cpp    # [L1] 进程表/就绪队列；[L2] 7 状态迁移/阻塞队列
  Scheduler.h / Scheduler.cpp # [L1] FCFS；[L3] RR/SJF/优先级
  Sync.h / Sync.cpp          # [L4] Semaphore / SyncManager / BoundedBuffer
  Message.h / Message.cpp    # [L4] 信箱 / send / receive
  Resource.h / Resource.cpp  # [L5] ResourceManager / 银行家算法
  Memory.h / Memory.cpp      # [L6] MemoryManager / 分页 / 置换 / 交换
  FileSystem.h / FileSystem.cpp # [L7] FileManager / 目录 / 链接分配
  Thread.h / Thread.cpp      # [L8] ThreadManager / TCB / 线程调度
  Kernel.h / Kernel.cpp      # [L1] tick/FCFS/统计；[L2] 四个原语；[L3] 时间片/对比；[L4] P/V；[L5] 资源；[L6] 内存；[L7] 文件；[L8] 线程
  Shell.h / Shell.cpp        # [L1] 基础命令；[L2] 进程控制；[L3] 调度；[L4] sem
  main.cpp

gui/                         # Win32 图形界面，复用 ../src 的内核
  OSimGui.vcxproj
  src/
    GuiTheme.h               # 颜色、字号、布局常量
    GuiApp.h / GuiApp.cpp    # [L1] 窗口；[L2] 右键控制；[L3] 调度菜单；[L4] 同步菜单；[L5] 死锁菜单；[L6] 内存菜单；[L7] 文件菜单；[L8] 线程菜单
    GuiDraw.cpp              # [L1] 仪表盘；[L2] 7 状态色；[L3] 策略/preempt；[L4] 信号量值；[L5] 资源；[L6] 内存；[L7] 文件；[L8] 线程
    main_gui.cpp             # wWinMain + 命令行参数
```

- `Kernel::advanceTick()`：时钟推进 + 调度 + 执行 + 记录；
- `ProcessManager`：进程表、就绪/阻塞队列、状态迁移表；
- `Scheduler`：只负责“从就绪队列挑一个”；
- `Trace`：只记录，不改变系统行为；
- `GuiApp`：只读 `Kernel` 的快照，不直接改内核状态。

> 命名规范（类型全称、函数动词+名词、成员带 `_`、局部变量不用单字母）见
> [docs/03-分层实现记录.md](../docs/03-分层实现记录.md) 的“命名规范”一节。
