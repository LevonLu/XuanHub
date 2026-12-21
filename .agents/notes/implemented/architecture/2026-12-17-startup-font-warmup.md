# Agent Note: 启动关键路径：字体库后台预热与运行时探测按需求值

Status: implemented

## Problem

优化前零插件启动的分段是 `main 27 ms → QApplication 52 ms → 插件 76 ms → QML 加载完成 458 ms`：`setSource` 一段固定占 370–400 ms，预生成 QML 磁盘缓存对这一段也几乎没有影响（那项提案已[被否决](../../rejected/process/2026-12-17-qml-disk-cache.md)），说明瓶颈不在 QML 编译。

对主线程做指令指针采样并回溯栈上返回地址后，这段时间里 60–85% 的样本落在 `dwrite.dll` 与 `ntdll!ZwCalculateFileTime`/`ZwCreateFile` 一类的文件调用；打开 Qt 的 `qt.qpa.fonts` 调试日志，可以看到从 `AcadEref`、`Agency FB` 开始把系统里**每一个**字体族都 "Populate family" 了一遍。

对照 Qt 6.9.3 源码确认了成因：

- 首次文字排版时 `QFontDatabasePrivate::findFont` 会解析回退字体；
- `QWindowsDirectWriteFontDatabase::fallbacksForFamily` 在返回前调用了基类默认实现；
- 默认实现对字体库里的每个字体族调用 `ensurePopulated()`，每个族都要走一遍 DirectWrite 的 `CreateFontFace`、`IsMonospacedFont`、`IsColorFont`、`TryGetFontTable(OS/2)`，并逐个打开字体文件。

字体多的机器上这段开销更大，它与机器装了多少插件无关，每次启动都要付。

pybridge 的 `initialize` 另有 96–140 ms 的固定开销：候选运行时写成预先求值的数组，`py -3` 探测这个同步子进程在注册表已经给出可用运行时的情况下也照样执行。

## Decision

- `app/src/FontDatabaseWarmer` 在 `QApplication` 构造后立刻启动一个后台线程，按族调用 `QFontDatabase::styles(family)`。Qt 文档声明 `QFontDatabase` 的全部静态函数线程安全，每次调用内部持字体库互斥锁，并按需展开该字体族。
- 界面字体（`app.font().families()`）排在最前展开。
- GUI 线程在创建 QML 视图之前调用 `stop()`：后台线程做完当前字体族即退出，剩余字体族由 GUI 线程按原逻辑展开。析构时置停止标志并 `wait()`。
- `FontDatabaseWarmer` 在 `main` 中声明在 `QApplication` 之后，保证线程先于字体库销毁被 join。
- 后台线程入口调用 `CoInitializeEx`（多线程单元），避免系统内部创建对象时因线程未初始化 COM 而失败。
- 预热跑完写一行 `[Startup] font database warmed: N of M families in X ms (finished at Y ms)`；被 `stop()` 截停则不写。
- 环境变量 `XUANHUB_DISABLE_FONT_WARMUP` 存在时不启动预热，排障时可恢复为全部在 GUI 线程展开。
- pybridge 的运行时候选改为按需求值的 lambda 数组，命中即停；探测顺序不变。命中后每个 Python 子插件还要同步跑一次 doctor，Python 侧的耗时另见[随包标准库预编译为字节码 zip](2026-12-17-python-stdlib-bytecode-zip.md)和[依赖诊断读取架构名不走 WMI](../simplification/2026-12-17-doctor-machine-without-wmi.md)。

## 为什么 GUI 线程必须先 stop

字体库互斥锁不保证先来先得。后台线程逐族连续加锁时，正在等锁的 GUI 线程可能一直抢不到：零插件配置实测 GUI 线程一直等到预热结束才拿到锁，`shown` 从基线 469 ms 变成 502 ms，反而更慢。

`stop()` 只置标志、不等待，所以交接是确定的：GUI 线程最多等当前字体族展开完（通常几毫秒），然后自己接管剩余部分。代价是预热只能省下与插件加载重叠的那段时间。

## Alternatives considered

- **后台用纯 DirectWrite 预热**（`DWriteCreateFactory` + `GetSystemFontCollection`，再逐族 `CreateFontFace`）。最强理由：不碰 Qt、不持互斥锁，可以把全部 CPU 核心用上。否定原因：实测同一进程里第二遍完整遍历耗时与第一遍相同（约 380 ms），`GetSystemFontCollection` 本身只占 2 ms，DirectWrite 不缓存逐字体的展开结果，GUI 线程仍要全额再付一次。
- **不 stop，让 GUI 线程等预热结束**。最强理由：插件少时也能完整重叠。否定原因：即上面观察到的互斥锁饥饿，零插件配置反而慢约 30 ms。
- **每族之间 `sleep` 把锁让给 GUI 线程**。最强理由：后台线程可以一直跑到结束，插件多的配置能多省几十毫秒。否定原因：交接是否及时取决于调度时机，`Sleep(1)` 的实际时长还随系统定时器分辨率变化，预热吞吐随之下降；收益只有几十毫秒，不值得引入不确定的时序。
- **换用 GDI 或 FreeType 字体库**。最强理由：枚举快得多。否定原因：字形光栅化、抗锯齿和彩色字体支持都不同，外观会变。
- **给界面字体设 `QFont::NoFontMerging` 跳过回退解析**。最强理由：一行配置就能避开整段展开。否定原因：界面字体里没有的字符（CJK 标点、符号、表情）会变成方框，外观会变。
- **修改并重编译 Qt6Gui，去掉默认实现里的全量展开**。最强理由：根治，所有配置受益。否定原因：需要自行维护打过补丁的 Qt，并且与"原生插件与宿主必须使用同一 Qt"的红线冲突。
- **用 QtGuiPrivate 包装 `QPlatformFontDatabase`，替换 `fallbacksForFamily`**。最强理由：不改 Qt 也能去掉全量展开。否定原因：依赖私有头文件和私有虚函数，Qt 小版本升级即可能失效，且要精确复刻默认实现的回退顺序才能保证外观不变。

## Consequences

收益（appbar 模式、隐藏桌面、每种配置 5 次取中位数，首次可见时间由外部测量；最终版不带 QML 磁盘缓存，基线为同一构建目录下的旧版本二进制）：

| 配置 | 优化前 | 优化后 |
|---|---|---|
| 全部插件 | 1258 ms | 655 ms（−48%） |
| 零插件 | 565 ms | 439 ms（−22%） |
| 仅风景插件 | 687 ms | 549 ms |
| 仅菜单插件 | 567 ms | 529 ms |

前两行是最终版实测；后两行是在带 QML 运行时缓存的中间版本上测的，最终版没有单独重测。

pybridge 的 `initialize` 从 96–140 ms 降到 0–1 ms；插件阶段从 414–520 ms 降到 302–341 ms。命中随包运行时之后，每个声明依赖的 Python 子插件还要在 GUI 线程上同步跑一次 doctor（约 285–307 ms，标准库 zip 与免 WMI 的架构名读取把它压到约 211–262 ms，见上面两条链接）。

代价与边界：

- 只能省下与插件加载重叠的那部分。插件少时插件阶段只有约 75 ms，预热刚推进约 20 ms 就被 `stop()`，字体展开仍留在 GUI 线程（约 250–300 ms）。这是 Qt 6.9 在多字体机器上的下限，不换字体库无法再降。
- 启动期多一个存活约 0.3–0.6 s 的线程，日志多一行。
- 新增两条必须遵守的时序约束：`start()` 晚于 `QApplication` 构造，`stop()` 早于 GUI 线程首次使用字体库。`tests/FontDatabaseWarmupTest.cpp` 与 `AGENTS.md` §3 共同守住。
- 字体展开改为与 GUI 线程并发，依赖 Qt 公开 API 的线程安全承诺。系统在启动的这零点几秒内增删字体属于理论上的竞争窗口，`invalidate()` 函数体本身也不加锁。

## Verification

- `xuanhub_font_warmup_tests`：两个子进程分别按"后台预热"和"GUI 线程展开"取字体库快照（每个族的样式与书写系统），逐字节比对；同一子进程再用界面字体渲染一份中英文、CJK 标点、符号与彩色表情的样本文本，像素逐字节比对（表情和部分标点不在界面字体里，会走字体回退，正好覆盖预热展开的那批字体族）。另验证 `stop()` 后后台线程自行退出、GUI 线程仍能完成展开并渲染。
- 隐藏桌面主窗口截图对比（截图前把窗口拉到屏宽 × 50 逻辑像素高，本机 3840×50）：旧版本二进制与最终版构建在 `v_none`、`v_menu`、`v_music` 三个配置上零像素差异；`v_landscape` 差 85 像素（0.044%，动画帧）、`v_native` 差 1208 像素（0.63%）、`user-appbar` 差 1165 像素（0.61%），差异全部落在 CPU、网速、倒计时等实时数值区域，内容占位范围一致。
- 上述启动时间来自 `build/perf/harness/Measure-XuanHub.ps1`，每种配置 5 次；同一构建目录下的旧版本二进制作为基线。
