# Agent Note: 依赖诊断读取架构名不走 WMI

Status: implemented

## Problem

`dependency_doctor.py` 用 `platform.machine()` 取机器架构，判断 Python 运行时是不是 x64。CPython 3.13 在 Windows 上这个调用先做一次 WMI 查询（`SELECT Architecture FROM CPU`），查询抛 `OSError` 才读环境变量。随包解释器实测（15 次取中位数）：进程里只做 `import platform; platform.machine()` 是 99.5 ms，只读环境变量是 46.1 ms，差 53 ms。

这段等待落在宿主的 GUI 线程上。doctor 由 `PythonDependencyDoctor::run` 在加载每个声明了依赖的 Python 子插件时同步调用（`QProcess` 加 `waitForFinished`），每次都是新进程，`platform.uname()` 的进程内缓存帮不上忙。它是[启动关键路径](../architecture/2026-12-17-startup-font-warmup.md)上 Python 侧耗时的一部分，同一流程里的标准库导入耗时见[随包标准库预编译为字节码 zip](../architecture/2026-12-17-python-stdlib-bytecode-zip.md)。

## Decision

`diagnose()` 改用 `_machine()`：先读 `PROCESSOR_ARCHITEW6432`，再读 `PROCESSOR_ARCHITECTURE`，两者都为空才回退到 `platform.machine()`。

结果与 `platform.machine()` 相同。CPython 的 `platform._get_machine_win32` 在 WMI 失败时读的正是这两个变量；WMI 在那里的作用按 CPython 的注释是"WOW64 进程会掩盖原生架构"——它报告原生架构，而 `PROCESSOR_ARCHITEW6432` 就是 Windows 在非原生进程里暴露原生架构的变量：

| 机器 | Python 进程 | `platform.machine()` | `_machine()` |
|---|---|---|---|
| x64 | x64 | `AMD64` | `AMD64` |
| ARM64 | x64（模拟运行） | `ARM64` | `PROCESSOR_ARCHITEW6432` = `ARM64` |
| ARM64 | ARM64 | `ARM64` | `ARM64` |

doctor 只接受 `AMD64` 和 `x86_64`。ARM64 机器上跑 x64 Python 时，两种写法都报 `python_architecture_mismatch`。

活跃笔记里没有关于 doctor 如何取架构名的既有决定；其余提到 doctor 的笔记只是在验证记录里运行过 CLI 的 `doctor` 命令，与这个问题无关。

## Alternatives considered

- **不改，继续用 `platform.machine()`**。最强理由：与 CPython 的行为逐字一致，不依赖任何环境变量存在。否定原因：每次 doctor 多 53 ms，而且这段等待在 GUI 线程上。
- **改用 `sysconfig.get_platform()`**。最强理由：同样是标准库的公开接口，Windows 上不查 WMI。否定原因：它返回 `win-amd64` 而不是 `AMD64`，doctor 输出里的 `runtime.machine` 跟着变，宿主日志和读取这个字段的调用方都要改。
- **只读环境变量，不保留回退**。最强理由：连 `platform.uname()` 这条内部路径都不碰。否定原因：环境变量被启动环境清掉时得到空串，doctor 只能报 `unknown`；保留回退后这种情况仍能得到正确架构，代价只是极少数机器上的一次 WMI 查询。

## Consequences

- **收益**：每次 doctor 少约 53 ms（随包解释器实测，99.5 ms 对 46.1 ms，含进程启动）。
- **已知上限**：省掉的只有 WMI 这一次查询，doctor 的其余耗时来自进程启动和导入依赖。快捷路径的依据是 CPython 的内部实现而不是文档承诺，x86、ARM、AMD64、ARM64 之外的架构（`MIPS`、`Alpha`、`PowerPC`、`ia64`）只保证"仍然可用"——它们的环境变量值与 WMI 映射表的大小写不同。
- **重访信号**：CPython 不再在 Windows 上为 `platform.machine()` 查 WMI 时，这层快捷路径没有收益，可以删掉；doctor 需要比"是不是 x64"更细的架构信息时重新评估。

## Verification

- `plugins_py/tests/test_dependency_doctor.py`：`PROCESSOR_ARCHITEW6432` 存在时优先于 `PROCESSOR_ARCHITECTURE`，且不调用 `platform.machine()`；只有 `PROCESSOR_ARCHITECTURE` 时取它；两者为空时回落到 `platform.machine()`。
- 隐藏桌面上用新包运行：日志有 `dependency doctor passed "py_agent_usage" "3.13.6" "AMD64"`，与改动前输出一致。
