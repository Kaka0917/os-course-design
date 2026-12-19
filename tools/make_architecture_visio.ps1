<#
    生成《操作系统模拟系统 · 总体框架图》Visio 文件（A3 横版）。
    输出：
      docs/figures/系统总体框架图.vsdx
      docs/figures/系统总体框架图.png
    说明：所有元素都是 Visio 原生形状，可在 Visio 里直接改文字、颜色、连线。
#>

param(
    [string]$OutDir = "F:\大学\大三上\操作系统\操作系统_课程设计\docs\figures"
)

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function C([int]$r, [int]$g, [int]$b) { "RGB($r,$g,$b)" }

function Box {
    param(
        $Page,
        [double]$X, [double]$Y, [double]$W, [double]$H,
        [string]$Text = "",
        [string]$Fill = "",
        [string]$Line = "",
        [double]$FontSize = 9,
        [bool]$Bold = $false,
        [int]$Align = 1,
        [double]$Rounding = 0.05,
        [string]$TextColor = "RGB(31,56,100)"
    )
    $s = $Page.DrawRectangle($X, $Y, ($X + $W), ($Y + $H))
    if ($Text -ne "") { $s.Text = $Text }
    $s.CellsU("Char.Font").FormulaU = '"微软雅黑"'
    $s.CellsU("Char.Size").FormulaU = "$FontSize pt"
    $s.CellsU("Char.Style").FormulaU = $(if ($Bold) { "1" } else { "0" })
    $s.CellsU("Char.Color").FormulaU = $TextColor
    $s.CellsU("Para.HorzAlign").FormulaU = "$Align"
    $s.CellsU("VerticalAlign").FormulaU = "1"
    $s.CellsU("LeftMargin").FormulaU = "0.05 in"
    $s.CellsU("RightMargin").FormulaU = "0.05 in"
    $s.CellsU("TopMargin").FormulaU = "0.03 in"
    $s.CellsU("BottomMargin").FormulaU = "0.03 in"
    $s.CellsU("Rounding").FormulaU = "$Rounding in"
    if ($Fill -ne "") { $s.CellsU("FillForegnd").FormulaU = $Fill }
    else { $s.CellsU("FillPattern").FormulaU = "0" }
    if ($Line -ne "") {
        $s.CellsU("LineColor").FormulaU = $Line
        $s.CellsU("LineWeight").FormulaU = "1 pt"
    } else {
        $s.CellsU("LinePattern").FormulaU = "0"
    }
    return $s
}

function Txt {
    param(
        $Page,
        [double]$X, [double]$Y, [double]$W, [double]$H,
        [string]$Text,
        [double]$FontSize = 8,
        [string]$Color = "RGB(64,64,64)",
        [bool]$Bold = $false,
        [int]$Align = 0
    )
    $s = $Page.DrawRectangle($X, $Y, ($X + $W), ($Y + $H))
    $s.Text = $Text
    $s.CellsU("Char.Font").FormulaU = '"微软雅黑"'
    $s.CellsU("Char.Size").FormulaU = "$FontSize pt"
    $s.CellsU("Char.Style").FormulaU = $(if ($Bold) { "1" } else { "0" })
    $s.CellsU("Char.Color").FormulaU = $Color
    $s.CellsU("Para.HorzAlign").FormulaU = "$Align"
    $s.CellsU("VerticalAlign").FormulaU = "1"
    $s.CellsU("FillPattern").FormulaU = "0"
    $s.CellsU("LinePattern").FormulaU = "0"
    $s.CellsU("LeftMargin").FormulaU = "0.02 in"
    $s.CellsU("RightMargin").FormulaU = "0.02 in"
    $s.CellsU("TopMargin").FormulaU = "0 in"
    $s.CellsU("BottomMargin").FormulaU = "0 in"
    return $s
}

function Arrow {
    param(
        $Page,
        [double]$X1, [double]$Y1, [double]$X2, [double]$Y2,
        [string]$Color = "RGB(64,64,64)",
        [double]$Weight = 1.5,
        [switch]$Both
    )
    $l = $Page.DrawLine($X1, $Y1, $X2, $Y2)
    $l.CellsU("LineColor").FormulaU = $Color
    $l.CellsU("LineWeight").FormulaU = "$Weight pt"
    $l.CellsU("EndArrow").FormulaU = "13"
    if ($Both) { $l.CellsU("BeginArrow").FormulaU = "13" }
    else { $l.CellsU("BeginArrow").FormulaU = "0" }
    return $l
}

# ---------- 配色 ----------
$navy   = C 31 56 100
$gray   = C 89 89 89
$dark   = C 64 64 64
$white  = C 255 255 255

$userFill = C 234 242 251; $userLine = C 46 92 138
$sysFill  = C 242 242 242; $sysLine  = C 127 127 127
$procFill = C 222 235 247; $procLine = C 46 117 182
$resFill  = C 226 240 217; $resLine  = C 84 130 53
$hwFill   = C 255 242 204; $hwLine   = C 191 144 0
$engFill  = C 237 231 246; $engLine  = C 91 75 138
$coreFill = C 247 249 252; $coreLine = C 142 169 219
$chainFill= C 252 228 214; $chainLine= C 197 90 17

$vsdx = Join-Path $OutDir "系统总体框架图.vsdx"
$png  = Join-Path $OutDir "系统总体框架图.png"
Remove-Item $vsdx, $png -ErrorAction SilentlyContinue

$visio = $null
$doc = $null
try {
    $visio = New-Object -ComObject Visio.Application
    $visio.Visible = $false
    try { $visio.EventsEnabled = $false } catch {}
    try { $visio.DeferScreenUpdates = $true } catch {}
    try { $visio.AlertResponse = 7 } catch {}

    $doc = $visio.Documents.Add("")
    $page = $doc.Pages.Item(1)
    $page.PageSheet.CellsU("PageWidth").FormulaU = "16.54 in"
    $page.PageSheet.CellsU("PageHeight").FormulaU = "11.69 in"
    $page.PageSheet.CellsU("PrintPageOrientation").FormulaU = "2"

    # ---------- 标题 ----------
    Txt $page 0.60 10.75 15.3 0.50 "操作系统模拟系统 · 总体框架" 24 $navy $true 0 | Out-Null
    Txt $page 0.62 10.42 15.3 0.28 "统一内核 · 虚拟时钟 · 策略可替换 · C++17 / Visual Studio" 10.5 $gray $false 0 | Out-Null

    # ---------- 用户层 ----------
    $user = Box $page 0.60 9.25 10.60 1.05 "" $userFill $userLine 10 $false 1 0.08
    Txt $page 0.72 10.02 1.20 0.22 "用户层" 9.5 $navy $true 0 | Out-Null

    $chipY = 9.38; $chipH = 0.55; $chipW = 2.40
    $chipX = @(0.85, 3.40, 5.95, 8.50)
    $chipT = @(
        "交互式 Shell`n命令 / 脚本",
        "场景脚本`n*.script",
        "内置 demo`n一键复现",
        "图表输出`n甘特图 · 统计"
    )
    for ($i = 0; $i -lt 4; $i++) {
        Box $page $chipX[$i] $chipY $chipW $chipH $chipT[$i] $white $userLine 8.5 $false 1 0.04 | Out-Null
    }

    # 用户层 -> 系统调用层
    Arrow $page 5.90 9.25 5.90 8.80 | Out-Null
    Txt $page 6.05 8.92 1.60 0.22 "系统调用" 8 $gray $false 0 | Out-Null

    # ---------- 系统调用层 ----------
    $sys = Box $page 0.60 8.05 10.60 0.75 "" $sysFill $sysLine 10 $false 1 0.04
    Txt $page 0.72 8.28 1.45 0.25 "系统调用层" 10 $dark $true 0 | Out-Null
    Txt $page 2.20 8.20 8.80 0.42 "参数校验 · 状态检查 · 用户态/内核态切换 · 统一入口" 9.5 $dark $false 0 | Out-Null

    # 系统调用层 -> 内核层
    Arrow $page 5.90 8.05 5.90 7.60 | Out-Null
    Txt $page 6.05 7.72 1.60 0.22 "统一入口" 8 $gray $false 0 | Out-Null

    # ---------- 内核层 ----------
    $kernel = Box $page 0.60 4.85 10.60 2.75 "" $white $navy 10 $false 1 0.06
    $kernel.CellsU("LineWeight").FormulaU = "2 pt"
    Txt $page 0.72 7.27 1.20 0.25 "内核层" 11 $navy $true 0 | Out-Null

    $modX = @(0.85, 3.40, 5.95, 8.50)
    $modW = 2.35
    $mods = @(
        @{ y = 6.62; t = "进程管理";   d = "PCB · 7 状态 · 6 原语";     c = "p" },
        @{ y = 6.62; t = "处理机调度"; d = "FCFS · RR · SJF · 优先级"; c = "p" },
        @{ y = 6.62; t = "进程同步";   d = "信号量 P/V · 经典问题";     c = "p" },
        @{ y = 6.62; t = "进程通信";   d = "信箱 · 阻塞收发";           c = "p" },
        @{ y = 5.65; t = "死锁管理";   d = "银行家 · 检测 · 解除";      c = "r" },
        @{ y = 5.65; t = "内存管理";   d = "连续分配 · 分页 · swap";    c = "r" },
        @{ y = 5.65; t = "文件系统";   d = "inode · 位示图 · 读写";     c = "r" },
        @{ y = 5.65; t = "线程管理";   d = "TCB · ULT/KLT 模型";        c = "r" }
    )
    for ($i = 0; $i -lt 8; $i++) {
        $m = $mods[$i]
        $fill = if ($m.c -eq "p") { $procFill } else { $resFill }
        $line = if ($m.c -eq "p") { $procLine } else { $resLine }
        Box $page $modX[$i % 4] $m.y $modW 0.48 $m.t $fill $line 9.5 $true 1 0.04 | Out-Null
        Txt $page ($modX[$i % 4] + 0.05) ($m.y - 0.21) ($modW - 0.10) 0.20 $m.d 7.8 $gray $false 0 | Out-Null
    }

    Txt $page 0.85 4.97 9.90 0.24 "所有模块共享同一套 PCB / 虚拟时钟 / 资源向量 / 等待队列" 8 $gray $false 0 | Out-Null

    # 内核层 <-> 模拟硬件层（I/O 请求向下，中断向上）
    Arrow $page 5.90 4.85 5.90 4.40 -Both | Out-Null
    Txt $page 6.05 4.52 2.80 0.22 "I/O 请求 / 中断" 8 $gray $false 0 | Out-Null

    # ---------- 模拟硬件层 ----------
    $hw = Box $page 0.60 3.65 10.60 0.75 "" $hwFill $hwLine 10 $false 1 0.04
    Txt $page 0.72 3.92 1.30 0.25 "模拟硬件层" 9.5 (C 127 96 0) $true 0 | Out-Null

    $hwChips = @("CPU", "时钟", "物理内存", "磁盘", "设备", "中断控制器")
    $hwX = 2.00; $hwW = 1.36
    foreach ($c in $hwChips) {
        Box $page $hwX 3.75 $hwW 0.42 $c $white $hwLine 8.5 $false 1 0.03 | Out-Null
        $hwX += 1.42
    }

    # 模拟硬件层 <-> 仿真引擎（引擎驱动 tick，硬件回传事件）
    Arrow $page 5.90 3.65 5.90 3.20 -Both | Out-Null
    Txt $page 6.05 3.32 2.20 0.22 "tick 驱动 / 事件" 8 $gray $false 0 | Out-Null

    # ---------- 仿真引擎 ----------
    $eng = Box $page 0.60 2.45 10.60 0.75 "" $engFill $engLine 10 $false 1 0.04
    Txt $page 0.72 2.72 1.30 0.25 "仿真引擎" 9.5 (C 60 45 110) $true 0 | Out-Null
    Txt $page 2.10 2.60 8.80 0.42 "虚拟时钟 · I/O/事件队列 · 随机源(seed) · Trace/时间线" 9.5 (C 60 45 110) $false 0 | Out-Null

    # ---------- 左下：核心对象 ----------
    $core = Box $page 0.60 0.55 5.20 1.60 "" $coreFill $coreLine 9 $false 1 0.05
    Txt $page 0.72 1.85 2.00 0.22 "核心对象" 9.5 $navy $true 0 | Out-Null

    $objT = @("PCB", "TCB", "页表", "FCB", "信号量", "资源向量")
    $objX = @(0.78, 2.40, 4.02)
    $objY = @(1.28, 0.79)
    for ($i = 0; $i -lt 6; $i++) {
        $r = [math]::Floor($i / 3); $c = $i % 3
        Box $page $objX[$c] $objY[$r] 1.52 0.40 $objT[$i] $white $coreLine 8 $false 1 0.03 | Out-Null
    }
    Txt $page 0.62 0.60 5.10 0.18 "所有模块共享同一套对象与等待队列" 7.2 $gray $false 0 | Out-Null

    # ---------- 右下：三条主链路 ----------
    $chain = Box $page 6.00 0.55 5.20 1.60 "" $chainFill $chainLine 9 $false 1 0.05
    Txt $page 6.12 1.85 2.00 0.22 "三条主链路" 9.5 (C 132 60 12) $true 0 | Out-Null
    Txt $page 6.15 1.40 4.90 0.24 "① 缺页 → 阻塞 → I/O → 唤醒 → 调度" 8.3 $dark $false 0 | Out-Null
    Txt $page 6.15 1.08 4.90 0.24 "② 挂起 → 换出 → 激活 → 换入" 8.3 $dark $false 0 | Out-Null
    Txt $page 6.15 0.76 4.90 0.24 "③ 死锁 → 检测 → 解除 → 重新调度" 8.3 $dark $false 0 | Out-Null

    # ---------- 右侧：设计原则 ----------
    $pA = Box $page 11.75 8.55 4.25 1.70 "" $coreFill $coreLine 9 $false 1 0.05
    Txt $page 11.87 9.94 2.00 0.22 "设计原则" 9.5 $navy $true 0 | Out-Null
    $linesA = @(
        "单一内核：一套 PCB / 时钟 / 资源",
        "机制与策略分离：算法可插拔",
        "确定性：固定 seed，结果可复现",
        "可观测：状态变化全写 Trace",
        "1 人版：控制台 + 文本甘特图"
    )
    $y = 9.66
    foreach ($t in $linesA) {
        Txt $page 11.87 $y 3.95 0.22 $t 7.8 $dark $false 0 | Out-Null
        $y -= 0.25
    }

    # ---------- 右侧：课程映射 ----------
    $pB = Box $page 11.75 5.75 4.25 2.60 "" $coreFill $coreLine 9 $false 1 0.05
    Txt $page 11.87 8.08 2.00 0.22 "课程映射" 9.5 $navy $true 0 | Out-Null
    $linesB = @(
        "第1章 引论 → 分层 / 系统调用 / 中断",
        "第2章 进程 → PCB / 状态机 / 线程",
        "第3章 调度与死锁 → 算法 / 银行家",
        "第4章 同步 → 信号量 / 经典问题",
        "第5~9章 → 内存 / 文件 / 磁盘"
    )
    $y = 7.78
    foreach ($t in $linesB) {
        Txt $page 11.87 $y 3.95 0.28 $t 7.8 $dark $false 0 | Out-Null
        $y -= 0.38
    }
    Txt $page 11.87 5.86 3.95 0.20 "后续章节按接口扩展，不改架构" 7.0 $gray $false 0 | Out-Null

    # ---------- 右侧：关键指标 ----------
    $pC = Box $page 11.75 3.65 4.25 1.90 "" $coreFill $coreLine 9 $false 1 0.05
    Txt $page 11.87 5.28 2.00 0.22 "关键指标" 9.5 $navy $true 0 | Out-Null
    $linesC = @(
        "周转时间 / 带权周转 / 等待时间",
        "响应时间 / CPU 利用率 / 吞吐量",
        "缺页率 / 碎片率 / 死锁次数"
    )
    $y = 4.96
    foreach ($t in $linesC) {
        Txt $page 11.87 $y 3.95 0.26 $t 7.8 $dark $false 0 | Out-Null
        $y -= 0.40
    }
    Txt $page 11.87 3.76 3.95 0.20 "全部由 trace 自动计算" 7.0 $gray $false 0 | Out-Null

    # ---------- 右侧：图例 ----------
    $pD = Box $page 11.75 2.45 4.25 1.00 "" $coreFill $coreLine 9 $false 1 0.05
    Txt $page 11.87 3.18 1.50 0.20 "图例" 9.0 $navy $true 0 | Out-Null
    Txt $page 11.87 2.96 3.95 0.18 "实线箭头：调用 / 数据流" 7.0 $dark $false 0 | Out-Null
    Txt $page 11.87 2.74 3.95 0.18 "蓝底：进程与处理机；绿底：资源管理" 7.0 $dark $false 0 | Out-Null
    Txt $page 11.87 2.52 3.95 0.18 "灰底：接口；黄底：硬件；紫底：引擎" 7.0 $dark $false 0 | Out-Null

    # ---------- 页脚 ----------
    Txt $page 0.60 0.18 8.00 0.20 "操作系统课程设计 · 总体框架 · v1.0" 7.0 $gray $false 0 | Out-Null
    Txt $page 11.75 0.18 4.25 0.20 "2026-11" 7.0 $gray $false 2 | Out-Null

    # ---------- 保存 ----------
    $doc.SaveAs($vsdx)
    $page.Export($png)
    $doc.Close()
    $doc = $null
    $visio.Quit()
    $visio = $null

    Write-Output "OK"
    Write-Output $vsdx
    Write-Output $png
} catch {
    Write-Output ("ERR: " + $_.Exception.Message)
    Write-Output ($_.ScriptStackTrace)
    exit 1
} finally {
    if ($doc -ne $null) { try { $doc.Close() } catch {} }
    if ($visio -ne $null) { try { $visio.Quit() } catch {} }
}
