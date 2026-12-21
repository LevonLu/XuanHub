# Agent Note: 便携包裁剪运行时用不到的文件

Status: implemented

## Problem

v0.6.0 正式便携包解压后 152.5 MiB、2158 个文件，其中 34 个文件、约 42 MiB 在默认配置下从来不被加载：

| 内容 | 体积 | 进包的途径 |
|---|---|---|
| `opengl32sw.dll` | 19.7 MiB | windeployqt 默认部署的软件 OpenGL 光栅器 |
| `dxcompiler.dll`、`dxil.dll` | 15.1 MiB | windeployqt 默认部署的 DXC 着色器编译器 |
| `DLLs/` 下 18 个文件 | 4.5 MiB | Bundle 策略整个复制 CPython 的 `DLLs/` |
| 6 个开发期可执行文件 | 1.0 MiB | 跟着构建输出一起进入 staging |
| `qml/QtQuick/NativeStyle/` 3 个文件 | 0.8 MiB | windeployqt 按 QML import 扫描部署 |
| `Qt6Quick3DUtils.dll` 与三个样式实现库 | 0.9 MiB | 同上，且没有任何引用者 |

这批文件不只占下载和解压体积：开发构建每次重新链接 `XuanHub.exe`，都会把前两项（约 35 MiB）重新部署一遍。

## Decision

- `app/CMakeLists.txt` 的 POST_BUILD 与 `scripts/deploy_qt.ps1` 给 windeployqt 传同样的三个参数：`--no-opengl-sw`、`--no-system-dxc-compiler`、`--no-translations`。
- windeployqt 只增不删。`deploy_qt.ps1` 在部署后删除旧版本留下的 `opengl32sw.dll`、`dxcompiler.dll`、`dxil.dll`；`package_portable.ps1` 的裁剪段按文件名再兜底一次，手动部署过的 `dist` 也能打出干净的包。
- staging 排除 `xuanhub_*_tests.exe`、`xuanhub_plugin_contract_probe.exe`、`XuanHubPluginHost.exe`。
- 裁剪段新增 `Qt6QuickControls2{Imagine,Material,Universal}StyleImpl.dll`、`Qt6Quick3DUtils.dll` 和 `qml/QtQuick/NativeStyle/`。
- Bundle 策略复制 `DLLs/` 时排除 `__pycache__`、`*.pyc`、`_test*.pyd`、`_ctypes_test.pyd`、`*.ico`、`python_lib.cat`、`tcl*.dll`、`tk*.dll`、`_tkinter.pyd`。

`D3Dcompiler_47.dll`、`Qt6Widgets.dll`、`Qt6Test.dll`、`Qt6OpenGL.dll` 和 `xuanhub_qml_smoke.exe` 保留，理由见备选方案。

## 逐项依据

对照 Qt 6.9.3 源码与包内二进制的导入表：

- Qt Quick 在 Windows 上默认走 D3D11 后端。`opengl32sw.dll` 只在桌面 OpenGL 路径上由 `platforms/qwindows.dll` 按名字 `LoadLibrary`：应用创建 `QOpenGLContext` 时系统 OpenGL 不可用，或显式设置 `QT_OPENGL=software`，才会走到这一步。默认配置下宿主不创建 `QOpenGLContext`。
- `dxcompiler.dll`、`dxil.dll` 由 `Qt6Gui.dll` 动态取用，只有 D3D12 后端运行时编译着色器才需要。D3D11 后端运行时编译 HLSL 用的是 `D3DCompile`，即 `D3Dcompiler_47.dll`。
- `Qt6Quick.dll` 导入 `Qt6OpenGL.dll`；`XuanHub.exe` 导入 `Qt6Widgets.dll`（托盘 `QMenu`）和 `Qt6Test.dll`（`--uitest` 钩子注入鼠标键盘）。
- 三个样式实现库和 `Qt6Quick3DUtils.dll` 在正式包里没有任何导入者，它们各自的 QML 入口模块（Material、Universal、Imagine、QtQuick3D）本来就不在包里。宿主在 `main()` 里固定 `QQuickStyle::setStyle("FluentWinUI3")`；[设置界面那篇笔记](../feature/2026-11-03-fluent-settings.md)要求保留的四套目录（FluentWinUI3、Fusion、Basic、impl）不受影响。
- 随包的 Tcl/Tk 本来就无法初始化：打包只复制 `DLLs/` 和 `Lib/`，不带 Python 安装目录顶层的 `tcl/` 脚本库（完整安装里是 1027 个文件、5.3 MiB），`tkinter.Tcl()` 报 `Can't find a usable init.tcl`。仓库里没有任何插件导入 tkinter。`_test*.pyd`、`_ctypes_test.pyd` 只供 `Lib/test` 使用，而 `Lib/test` 不进包；`*.ico` 与 `python_lib.cat` 是安装程序资源。
- `xuanhub_plugin_contract_probe.exe` 只被插件 CLI 的 `validate` 使用，查找位置是仓库的 `build/default/dist/<CONFIG>/`，与便携包无关。`xuanhub_qml_smoke.exe` 不同：CLI 的 `run` 除了仓库构建目录，还会在解释器旁边找它，随包 Python 所在的目录正是包根目录。

## Alternatives considered

- **只在打包脚本里删，不改 windeployqt 参数**。最强理由：改动面最小，只碰发布产物。否定原因：开发构建每次重新链接都会把前两项（约 35 MiB）重新部署进 `dist/`，`pixi run deploy` 也会带回来；从部署源头去掉，构建目录才同步变小。
- **连 `Qt6Widgets.dll`、`Qt6Test.dll`、`Qt6OpenGL.dll` 一起删**。最强理由：`Qt6Widgets.dll` 一个就有 6.2 MiB，是剩下最大的可裁项。否定原因：导入表显示三者都有引用者（见上）。要删必须先改宿主源码——托盘菜单不用 `QMenu`、`--uitest` 钩子去掉 `QTest`——属于另一个决定。
- **把 `xuanhub_qml_smoke.exe` 也排除**。最强理由：它同样是开发期工具。否定原因：插件 CLI 的 `run` 会在解释器旁边找它，插件作者在便携包上做冒烟要用。
- **补上 `tcl/` 脚本库，让 tkinter 在随包 Python 里可用**。最强理由：多带 5.3 MiB 就多一项现成能力。否定原因：worker 是无界面进程，仓库里没有任何插件导入 tkinter；需要 tkinter 的用户脚本仍然可以用自装 Python。
- **用 UPX 压缩 DLL 和 EXE**。最强理由：不删任何文件就能把 Qt DLL 压掉一半。否定原因：解压成本发生在每次加载时，启动变慢；加壳二进制还容易触发杀毒软件误报。与"启动更快"的目标相反。

## Consequences

收益：

- 正式包解压体积少约 42 MiB、34 个文件。与[标准库字节码 zip](../architecture/2026-12-17-python-stdlib-bytecode-zip.md)合计后，同一份源码打出的包是 104.6 MiB / 1579 个文件（v0.6.0 正式包：152.5 MiB / 2158 个文件），下载 zip 从 58.9 MiB 降到 43.3 MiB。
- 开发构建每次重新链接少部署约 35 MiB。

代价与边界：

- 排障需要桌面 OpenGL 时（`QSG_RHI_BACKEND=opengl`、`QT_OPENGL=software`）要自行补回 `opengl32sw.dll`；改用 D3D12 后端（`QSG_RHI_BACKEND=d3d12`）要自行补回 DXC。
- 依赖 Material、Universal、Imagine、Qt Quick 原生样式或 Qt Quick 3D 的第三方原生插件，装到这个包上会缺文件，需要自带依赖。
- `deploy_qt.ps1` 从"只增不删"变成会删除三个明确文件名的文件。
- 原地更新依靠[一键更新](../feature/2026-11-10-github-app-update.md)的事务按两份清单的差异移除旧官方文件：从 v0.6.0 升级时移除 580 个文件、新增 `python313.zip`。

## Verification

- `xuanhub_portable_package_safety_tests` 通过；实打时的 Security gate 与 Archive gate 通过。
- `dumpbin /dependents` 扫描正式包里全部 DLL 与 EXE 的导入表：保留项各有引用者，裁掉的四个库没有引用者。
- 隐藏桌面上对比 v0.6.0 正式包副本与新包的状态栏截图，共六个配置：菜单、音乐、空配置零像素差异，其余差异只在 CPU、网速、倒计时等实时数字上。
- 用真实更新器加测试夹具演练"正式包 → 新布局"的原地升级：清单差异的 580 个文件被移除，`python313.zip` 落位且哈希与打包产物一致，不在清单里的用户文件（配置、密钥、第三方插件）和旧 worker 写在 `Lib/**/__pycache__/` 的缓存原样保留，升级后的随包 `python.exe` 从 zip 导入标准库。
- 这次演练还暴露了一个与本次改动无关的既有现象：事务目录放在仓库目录树内时，17 次演练有 8 次在备份中途因 `QSaveFile` 提交 `journal.json` 报拒绝访问而回滚；把事务目录放到 `%TEMP%`（真实更新器的 `QDir::tempPath()` 位置）时 8 次全部成功。回滚本身是完整的（目录恢复原状），说明失败来自环境里对仓库目录的文件占用/扫描，而不是清单差异。
