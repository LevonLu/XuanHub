# Agent Note: 随包标准库预编译为单个字节码 zip

Status: implemented

## Problem

便携包的 Bundle 策略把 CPython 标准库源码散装放在 `Lib/`（Python 3.13.6 是 546 个 `.py`、10.1 MiB）。以 `-B` 启动的 Python 进程不写字节码缓存，于是每次启动都要把用到的标准库模块从头编译一遍，而随包的 Python 进程里带 `-B` 的占多数：

- 用量插件的每条采集通道（用量、配额、悬停明细）都新起一个 `python -I -B collector.py` 子进程；
- doctor 与依赖安装器以 `-B` 运行，doctor 又是在宿主 GUI 线程上同步执行的；
- worker（`python.exe -E -u bridge_worker.py`）不带 `-B`，但首次启动之后才有缓存可读，而且缓存写进包目录：v0.6.0 正式包副本运行一次之后，`Lib/` 下多出 15 个 `__pycache__` 目录、109 个 `.pyc`，共 2.6 MiB。

用随包解释器实测（15 次交替运行取中位数）：带 `-B` 只导入 `importlib.metadata`、`importlib.util`、`json`、`platform`、`re`、`struct`、`sysconfig`、`typing` 八个模块要 258.0 ms，跑一次 doctor 脚本要 326.6 ms。

## Decision

- `package_portable.ps1` 的 Bundle 策略复制完 `Lib/` 之后，用随包的 `python.exe -I -B` 运行 `scripts/build_python_stdlib_zip.py`，把标准库编成包根目录下的 `pythonXY.zip`（名字取自该解释器的 `sys.version_info`），再删除已编入的散装源码。解释器启动时把这个 zip 排在 `Lib/` 之前，不必改任何启动参数。
- 两种打包策略都清理 staging 根目录的旧标准库归档和半成品。插件子目录和原构建目录保持原样，`None` 的更新清单不含随包标准库。
- 生成器只允许 staging 内的 `python.exe` 操作同级 `Lib`。目录必须包含 `XuanHub.exe`、`barplugin.dll` 和 `Lib/os.py`。目录和待编译源码不得通过链接或 Windows 重解析点指向外部。输出必须是同级、与当前解释器版本匹配的 `pythonXY.zip`。已有目标或半成品时拒绝执行。
- 收录 `Lib` 顶层的 `.py`，以及顶层包目录（含 `__init__.py`）下的全部 `.py`。`site-packages` 和数据文件保留在磁盘上。
- 每个模块单独调用 `py_compile.compile(source, cache, dfile=<归档名去掉末尾的 c>, doraise=True, optimize=0, invalidation_mode=CHECKED_HASH)`，输出到临时目录后再以 `Lib` 相对路径写入 zip。产物只含 `.pyc`，不嵌套压缩。
- 生成后自检：逐条目 `marshal` 出代码对象，`co_filename` 与归档名不一致即整体失败。
- 语法错误的单个文件保留源码并输出告警。归档完成自检并改名后才开始删源码。生成器返回 0 表示成功，返回 1 仅表示发布归档前失败、散装源码完整且没有残留归档或半成品。PowerShell 复核该布局和 `Lib/os.py` 后才允许按源码继续打包。参数或目录不合规返回 2，清理失败返回 3，均中止打包。
- 删除源码后清掉因此变空的目录。含数据文件的目录（`ctypes/macholib`、`email`、`pydoc_data`、`tomllib`、`_pyrepl`）和 `Lib/site-packages` 保留。
- `plugins/pybridge/PythonRuntimeProbe.h` 的 `runtimeExecutableAt` 要求 `Lib/os.py` 或与 `python3XX.dll` 匹配的 `python3XX.zip` 是文件。错名归档无法提供启动所需的 `encodings`，必须继续探测后续候选。
- `Get-PackageCredentialRules` 为编译前的标准库源码和成品提供同一组凭据与本机路径规则。编译会移除注释，也可能折叠字符串。仅扫描其中一种形式会漏掉另一种形式可见的内容。`Get-PythonStdlibZipViolations` 检查每个相对路径的 `.pyc` 条目，包括 ASCII、UTF-8 和两种字节对齐的 UTF-16LE 内容。

## 为什么不用 PyZipFile.writepy

`zipfile.PyZipFile.writepy` 看起来正是为这件事准备的，但它编译时调用 `py_compile.compile(file, doraise=True, optimize=…)`，不传 `dfile`：

- 代码对象的 `co_filename` 记的是源文件在打包机上的磁盘路径——传给 `writepy` 的是相对路径就相对于打包工作目录，是绝对路径就是绝对路径。回溯会显示这个路径，也过不了安全闸门对用户目录的检查。散装 `.pyc` 被禁止进包是同一个原因。
- 默认的 legacy 模式会复用源码旁已有的 `.pyc` 或 `__pycache__/*.pyc`（只要不比源码旧），那些字节码记录的是别的目录。
- 某个文件编译失败时它不抛异常，而是把 `.py` 源码本身写进归档并打印错误，zip 里就混进了源码。

字节码头部用 CHECKED_HASH：`zipimport._unmarshal_code` 只在 zip 里能读到同名 `.py` 时才校验，没有源码时两种头部都被直接接受；选哈希头部是为了让字节码与源码内容的对应关系保持可校验，日后有人往 zip 里补回源码时，内容对不上的字节码会被拒绝。

## 历史笔记审计

按 便携包、标准库、pyc、doctor、启动 检索活跃笔记。[便携包凭据扫描](../bug-fix/2026-10-30-portable-public-key-marker.md)部分重叠：共用 `Assert-PackageSafe` 与 `tests/PortablePackageSafetyTest.ps1`，那篇的规则不放宽，本篇在同一函数里加一道新检查。[一键更新](../feature/2026-11-10-github-app-update.md)部分重叠：清单收录包内全部文件，`pythonXY.zip` 自然在列，原地更新按清单差异增删。[启动关键路径](2026-12-17-startup-font-warmup.md)部分重叠：doctor 在 GUI 线程同步执行，本篇缩短的正是这一段里的 Python 侧耗时。其余命中（米家插件用标准库实现协议、用量插件的各种笔记）与此无关。

## Alternatives considered

- **继续散装源码**。最强理由：零打包改动，不带 `-B` 的 worker 从第二次启动起也读缓存。否定原因：带 `-B` 的进程每次都重新编译，实测采集子进程 290.2 ms 对 129.1 ms、doctor 脚本 326.6 ms 对 126.1 ms；而且缓存只能靠写进包目录来获得。
- **用 `PyZipFile.writepy` 生成**。最强理由：标准库自带，一次调用，自动处理包目录。否定原因：见上一节，它产出的字节码记录打包机路径，还会把编译失败的源码写进归档。
- **把 `site-packages` 也编进 zip**。最强理由：第三方依赖的导入同样能省掉编译。否定原因：`site-packages` 是依赖安装器要写入的目录（安装、升级、卸载），zip 里的文件改不了；`.dist-info` 元数据靠 `importlib.metadata` 按目录枚举，doctor 的版本检查依赖它。

## Consequences

收益（同一台机器、同一份随包 Python 3.13.6，15 次交替运行取中位数）：

| 场景 | 散装源码 | 字节码 zip |
|---|---|---|
| 解释器空启动（`-I -B -c pass`） | 28.8 ms | 27.6 ms |
| 导入八个常用标准库模块 | 258.0 ms | 93.8 ms |
| doctor 脚本 | 326.6 ms | 126.1 ms |
| 用量插件的采集子进程 `python -I -B collector.py` | 290.2 ms | 129.1 ms |

- 解压后的标准库从 546 个文件 10.1 MiB 变成 1 个文件 4.36 MiB。
- worker 运行后不再往包目录的 `Lib/` 写字节码缓存；新包运行一次后包内只有插件自己脚本产生的 6 个 `.pyc`。

代价与边界：

- 下载 zip 大约多 1.7 MiB：源码压缩率高，而 zip 里的字节码已经压缩过一遍。
- 标准库的回溯不再带源码行（只有 `File "json/decoder.py", line 345, in decode` 这样的位置），`inspect.getsource()` 对标准库模块抛 `OSError`，`pdb` 也列不出标准库源码。
- 手工往包里的 `Lib/` 放同名源码不再生效：解释器把 zip 排在 `Lib/` 之前。要给标准库打补丁必须改打包流程重新生成 zip。
- `.pyc` 的魔数与解释器版本绑定，zip 必须由随包的那个 `python.exe` 生成；打包脚本正是这么调用的。
- 安全退回散装源码时会失去体积和导入耗时收益。若源码清理中途失败，部分文件可能已经删除，必须用新的 staging 重新打包。
- 从旧版本原地更新后，旧 worker 写在 `Lib/**/__pycache__/` 里的缓存不在任何清单里，更新器不会清，留作约 2.6 MiB 的孤儿文件。它们没有对应源码，不参与导入。

## Verification

- `xuanhub_python_stdlib_zip_tests`（`tests/test_build_python_stdlib_zip.py`）：归档名与 `co_filename` 都只有 `Lib` 相对路径（相对路径调用、绝对路径调用各测一次）；子进程 `-I -B` 能从 zip 导入，回溯里是归档名且不含调用方工作目录；语法错误的源码留在包里；编译中途读写失败时不留 zip、不留半成品、源码不动；不像标准库目录的路径被拒绝。
- 生成器测试还覆盖已有归档、目录联接、清理半成品失败和删除部分源码后遇到占用，保证这些情况无法被误判为安全回退。
- 实打产物：zip 546 个条目，头部全部是 checked-hash（flags=3），`co_filename` 全部等于归档名去掉 c；`Lib/` 下只剩 7 个数据文件和 `site-packages`；随包解释器的 `sys.path` 里 zip 排在 `DLLs`、`Lib` 之前。
- `xuanhub_portable_package_safety_tests` 覆盖源码与字节码的虚构令牌、私钥头、错位 UTF-16LE、非法条目路径和生成器退出状态。用临时构建目录运行 `-PythonStrategy None -NoZip`，确认更新清单和输出均不含根目录旧归档。
- `xuanhub_plugin_manager_tests` 的 `pythonRuntimeRequiresMatchingStdlibFile` 覆盖版本匹配、错名、同名目录、散装标准库和最低解释器版本。
- 在 Windows 的独立包副本中，以共享读、禁止删除的方式打开排序靠后的标准库脚本。生成器已删除部分源码时返回 3，打包脚本拒绝继续。虚构令牌在源码和实际生成的字节码中都能被拦截。
- 隐藏桌面上用 Hello 插件验证 CPython 3.13。只有 `python313.zip` 时命中随包解释器，只有 `python312.zip` 或没有标准库归档时均回退至 `PYTHONHOME` 指定的可用解释器。三种布局下 Worker 均完成认证。
- 耗时数字来自 `build/perf/harness/pytime.py`：把同一份包复制成两种布局，交替启动子进程计时。
