# XuanHub 插件框架升级路线图

> 文档导航：[`docs/README.md`](README.md)。本文记录方向、状态和验收，不替代公开插件契约。

> 当前发布基线为 0.6.1（2026-12-21 发布）
> 文档状态：PF-01～PF-10 已完成；PF-11 评估完成，产品化暂缓
> 状态核对：2026-11-15（文档与代码核对，不代表重新执行运行时验收）

本文记录插件框架已完成方向、历史实施与验收记录，以及仍未完成的产品化边界。
PF 编号保留，便于追溯已有代码和测试；原目标版本表示当时的规划归属，不替代实际发布记录。
公开 API、字段和示例分别以 [SDK V2](plugin-sdk-v2.md)、[Python 契约](../plugins_py/README.md)
和其他权威文档为准。各节的“实施前问题”是历史背景，不表示这些问题在当前版本仍然存在。

## 1. 使用方式

### 1.1 状态约定

| 状态 | 含义 |
|---|---|
| `待评审` | 方向已记录，但接口和范围尚未批准 |
| `已批准` | 设计已确认，可以拆任务实施 |
| `进行中` | 已有实现分支或提交 |
| `阻塞` | 存在明确外部依赖或未决设计 |
| `已完成` | 该方向的实现与记录内验收已完成；不代表全部设备、账号或发布场景通过 |
| `评估完成，产品化暂缓` | 技术原型和结论已完成，尚未进入正式运行与分发链路 |

### 1.2 更新规则

1. 开始一个方向前，先把该方向状态改为 `已批准`，确定目标版本和非目标。
2. 每个实施阶段单独提交；基础接口、宿主实现、插件迁移和文档不能混成不可回滚的大提交。
3. 修改公共接口时必须写兼容方案，不允许直接破坏 `IBarPlugin/1.0` 或现有 Python 契约。
4. 每完成一个阶段，更新本文件的检查项、已知风险和实际验证结果。
5. 只有“完成定义”全部满足，方向状态才能改为 `已完成`。
6. 新发现的问题优先归入现有方向；确实不属于任何方向时再新增 `PF-xx` 编号。

## 2. 当前基线

v0.6.1 已具备以下能力。

- Windows appbar/taskbar、三栏布局、主题 Schema v2、FluentWinUI3 设置和中英文切换。
- C++ SDK V2、外部 V1 兼容、Manifest/ABI/依赖预检，以及作用域 HostServices/EventBus。
- 单插件增量启停、布局更新和配置回执；设置草稿保护、配置迁移与 DPAPI 密钥事务。
- Python 独立 Worker、Protocol V2、主动推送、异步调用结果、超时重启、熔断和依赖诊断。
- 标准弹窗、声明式动作、appbar 响应式宽度与溢出，以及插件列表组内拖拽排序。
- `.xuanplugin` 校验、安装、签名、更新索引与回滚，统一开发者 CLI 和运行诊断。
- GitHub 宿主一键更新、发行清单与独立更新器回滚；v0.5.0 是首次可升级基线，旧包需手动迁移一次。

v0.6.0 新增 QQ 音乐、插件槽位可见性与三种朝暮风景，任务栏可避让开始按钮并滚动，InTime 支持全屏多显示器休息提醒。
v0.6.1 优化字体库预热、Python 运行时探测与依赖诊断，精简便携包并校验预编译标准库。
详见 [v0.6.1](releases/v0.6.1.md) 及 [发布记录](README.md#发布记录)。

### 当前边界与验证证据

- PF-11 仅有实验原型，正式版 C++ 插件仍在宿主进程内运行；Python 进程隔离也不是操作系统权限沙箱。
- 2026-11-11 的 v0.5.0 独立发布构建已通过完整 CTest、包检查与全新解压验证；本次状态同步未重跑这些检查。
- 真实跨远端版本升级、Explorer、多屏与 Windows 实际 DPI 切换、真实账号和设备服务需按场景另行验收。
- 朝暮既有完整宿主样本中，弹窗组合私有提交增量超过 35 MiB 目标；后续短时离屏太阳探针不能替代该项复测。
  详细口径见[场景验证](pixel-landscape-validation.md)和[太阳光照验证](pixel-landscape-solar-validation.md)。
- 本文带日期的验收数字只属于对应版本和测试范围；旧 `usage_hub` 记录保留历史名称，当前账户能力已并入
  [Token Usage](../plugins_py/agent_usage/README.md)。

## 3. 总体原则

### 3.1 兼容优先

- 保留 `IBarPlugin/1.0`，通过新增接口而不是原地修改虚函数表实现升级。
- Python V1 契约继续可用；新协议必须通过握手协商，旧插件无需修改即可运行。
- 配置升级必须保留未知字段，并提供向前迁移和失败回滚。
- 中文继续作为界面源码回退语言，现有语言包上下文不随意改名。

### 3.2 安全边界明确

- 进程隔离用于崩溃隔离，不得宣传为权限沙箱。
- C++ 进程内插件默认视为“受信任原生插件”。
- Python 或未来隔离后端按能力 API 与宿主交互，减少直接访问宿主内部对象。
- 所有插件路径、Manifest、密钥引用和包内容在执行前验证。

### 3.3 宿主提供机制，插件提供内容

- 弹窗定位、关闭、焦点和屏幕边界由宿主管理。
- 密钥、日志、通知、存储和设置跳转由统一服务管理。
- 插件只声明需要的动作、设置、权限和内容，不重复实现宿主级机制。

### 3.4 可观测、可停用、可恢复

- 每个插件都必须有明确运行状态和最近错误。
- 单插件故障不得迫使其他插件重启。
- 自动重启必须有熔断上限，并允许用户手动恢复。
- 加载、配置迁移、IPC 和卸载问题必须能从设置窗口和日志定位。

## 4. 路线图总览

| 编号 | 大型方向 | 优先级 | 目标版本 | 状态 | 主要依赖 |
|---|---|---:|---|---|---|
| PF-01 | 运行时健康、熔断与卸载安全 | P0 | 0.2.2 | 已完成 | 无 |
| PF-02 | 插件级增量生命周期与热重载 | P0 | 0.2.2 | 已完成 | PF-01 |
| PF-03 | SDK V2、Manifest 与兼容性协商 | P1 | 0.3.0 | 已完成 | PF-01 |
| PF-04 | HostServices、权限与安全边界 | P1 | 0.3.0 | 已完成 | PF-03 |
| PF-05 | EventBus 2.0 与跨运行时通信 | P1 | 0.3.0 | 已完成 | PF-03、PF-04 |
| PF-06 | 配置 Schema、迁移、校验与通用密钥 | P1 | 0.3.0 | 已完成 | PF-03、PF-04 |
| PF-07 | 标准弹窗、动作扩展与响应式布局 | P1 | 0.4.0 | 已完成 | PF-04 |
| PF-08 | Python Bridge Protocol V2 | P1 | 0.4.0 | 已完成 | PF-01、PF-05 |
| PF-09 | 插件包、安装、更新、签名与回滚 | P2 | 0.4.0 | 已完成 | PF-03、PF-06 |
| PF-10 | 开发者 CLI、测试工具与运行时观测 | P1 | 持续交付 | 已完成 | 各方向逐步接入 |
| PF-11 | 原生后端进程隔离 | P2 | 1.0 前评估 | 评估完成，产品化暂缓 | PF-03、PF-04、PF-05 |

---

## PF-01：运行时健康、熔断与卸载安全

**优先级：** P0
**目标版本：** 0.2.2
**状态：** 已完成

### 目标

建立统一插件健康状态和故障边界，修复 Python 刷新周期，避免无限崩溃重启，并让宿主在
卸载插件时主动清理跨 DLL 订阅关系，不再把稳定性寄托于插件作者完全遵守生命周期规范。

### 实施前问题

1. `PyWorkerViewModel::scheduleUpdate()` 未读取 `config.intervalMs`，一次 `update()` 完成后会
   立即安排下一次更新。
2. Python Worker 崩溃后按指数退避重启，但到 30 秒后会永久重复，没有熔断。
3. 插件模型只有“已加载”或“不存在”，没有启动中、异常、重启中、已熔断等状态。
4. EventBus 订阅对象若未随 DLL 一起销毁，后续发布可能调用已经卸载的机器码。
5. C++ 插件的同步 `init()` 和 `shutdown()` 没有耗时记录，卡顿只能从用户体感发现。

### 范围

- 修复 Python 刷新调度。
- 增加统一健康状态、错误详情、重启次数和最近成功时间。
- 增加 Python 崩溃熔断和手动恢复。
- 为 EventBus 增加按插件所有者清理的订阅作用域。
- 记录 C++ 插件初始化、关闭和 QML 加载耗时。

### 非目标

- 本阶段不把 C++ 插件移出宿主进程。
- 不重写 EventBus 的 Topic 和请求响应协议，完整升级放在 PF-05。
- 不实现完整性能分析器，只提供最小健康指标。

### 当前实现与契约

健康模型记录状态、最近错误、成功时间、重启次数、启动耗时和队列深度。
Python `intervalMs` 缺省 1000 ms，钳制到 100–60000 ms，从上次完成后计时；
push-only 插件首次快照成功后停止周期轮询。Worker/IPC 在 10 分钟内连续失败 5 次熔断，
设置页可清除熔断并只重启目标插件，UI 保留最后成功数据。

事件作用域在插件停止时清除订阅和未完成请求。先解除 QML 引用、处理 DeferredDelete，
再 shutdown 并释放插件根实例。原生 DLL 保留 Qt 默认 `PreventUnloadHint`，映像驻留到进程退出，
同路径 DLL 替换必须退出宿主；这不影响配置热更新或实例重建。
具体健康字段、故障和生命周期规则见 [Python 契约](../plugins_py/README.md)与
[SDK 生命周期](plugin-sdk-v2.md#运行时应用结果与生命周期)。

### 实施阶段

#### 阶段 A：刷新与熔断

- [x] 在 `PyWorkerViewModel` 解析并保存 `intervalMs`。
- [x] 修改更新定时策略并增加边界测试。
- [x] 增加故障时间窗口和熔断状态。
- [x] 增加 `restart()` 可调用入口。
- [x] 验证 UI 保留最后成功值。

#### 阶段 B：健康模型

- [x] 新增 `PluginHealth` 数据结构和模型角色。
- [x] `PluginManager`、pybridge 和 `PluginSlot` 上报状态。
- [x] 设置页显示状态、最近错误和重新启动按钮。
- [x] 红色占位符提供可读错误摘要，不只显示 ID。

#### 阶段 C：卸载安全

- [x] EventBus 订阅增加所有者 Token 或 Scope。
- [x] `PluginManager::shutdownAll()` 在 unload 前清除作用域。
- [x] 为泄漏 QObject 的测试插件增加回归测试。
- [x] 确认 locale/theme 事件在热重载后不会投递给旧对象。

### 主要修改点

- `plugins/pybridge/PyWorkerViewModel.{h,cpp}`
- `app/src/PluginManager.{h,cpp}`
- `app/src/PluginListModel.{h,cpp}`
- `app/qml/PluginSlot.qml`
- `lib/barplugin/include/barplugin/EventBus.h`
- `lib/barplugin/src/EventBus.cpp`
- `app/qml/SettingsWindow.qml`

### 测试与验收

- `intervalMs=100/1000/60000` 的调用间隔符合容差，慢更新不积压。
- Worker 连续崩溃达到阈值后停止重启，手动恢复成功。
- Worker 重启期间 QML 不访问悬空对象，保留旧值。
- 插件泄漏订阅对象后卸载，再发布事件不崩溃、不调用旧槽。
- 设置窗口能显示真实错误并只重启目标插件。
- Release 构建、CTest 和实际 appbar/taskbar 启动均通过。

### 风险与回滚

- 健康模型会触及 PluginManager、模型和 QML 三层，应先加入数据但不改变现有加载流程。
- 熔断阈值过低会误停偶发网络错误；只把 Worker/IPC 级失败计入熔断，普通业务错误不计入。
- EventBus V1 兼容层必须保留，出现回归可先关闭自动作用域、恢复现有订阅方式。

### 完成定义

- [x] 所有测试与人工验收通过。
- [x] Python 刷新契约与文档一致。
- [x] 设置页能观察和恢复单插件故障。
- [x] EventBus 卸载回归测试稳定通过。
- [x] `plugins_py/README.md` 和 `AGENTS.md` 已更新。

### 验收记录

- 2026-08-22：Release 构建通过，CTest 6/6 通过。
- 2026-08-22：便携 Release 分别以 `taskbar`、`appbar` 配置启动并稳定运行；日志确认
  `TaskbarEmbed` 成功附着 `Shell_TrayWnd`，以及 AppBar 成功完成 `SETPOS` 和顶部注册。

---

## PF-02：插件级增量生命周期与热重载

**优先级：** P0
**目标版本：** 0.2.2
**状态：** 已完成

### 目标

把当前“插件段变化就全部卸载重载”改成按插件 ID 计算差异，只重建真正受影响的实例；
位置、顺序和宽度变化不得摧毁插件状态。

### 实施前问题

插件指纹包含 `id/position/order/width/config`。任一字段变化都会清空整个模型、关闭所有
弹窗、终止全部 Python Worker、卸载所有 C++ DLL，再从头加载。待办、计时器、网络连接
和 BLE 会话都会丢失。

### 范围

- 区分布局变化、配置变化、启用/禁用和文件强制重载。
- PluginManager 支持按 ID 加载、停止、重启。
- PluginListModel 支持增删改，不再总是 reset 整个模型。
- V2 插件支持运行时 `applyConfig()`；V1 插件仅重启自己。
- pybridge 只重启目标 Python 子插件，不销毁全部 Worker。

### 非目标

- 不承诺在进程运行期间替换正在使用的 Qt/宿主 ABI DLL。
- QML 文件缓存清理与开发态版本化 URL可以后续单独处理。
- 不在本阶段做插件自动更新。

### 差异分类

| 变化 | 处理方式 |
|---|---|
| `position/order/width` | 只更新布局模型 |
| 插件 config | V2 调 `applyConfig`；V1 只重启该插件 |
| 新增并启用 | 加载目标插件 |
| 禁用或删除 | 关闭并卸载目标插件 |
| 同路径原生 DLL 更新 | 退出宿主后替换并重启；实例重建保留 DLL 映像 |
| 主 QML 更新 | 重启宿主以清除进程内组件缓存 |
| pybridge 总开关变化 | 只影响 Python 子插件集合 |
| 主题/语言 | 保持现有热切换，不重启插件 |

### 当前实现与契约

`PluginCatalog` 负责发现，`PluginDependencyGraph` 负责加载/停止顺序，`PluginRuntime`
适配 V1/V2，`PluginManager` 管理实例，`PluginConfigTracker` 保存已确认和待确认配置，
`PluginReconciler` 执行增量协调；`ConfigHotReloader` 负责文件、主题和窗口同步。

停止前先从模型解除目标 QML 引用并处理 DeferredDelete，再停止目标及其依赖闭包。
布局变更只更新模型。Python 配置入队表示 pending，实际回执成功后才更新确认快照；
失败不重启其他插件，再次保存相同文件可以重试。缺少独立子实例生命周期能力的第三方 host
在初始化前被拒绝，不回退为全量重载。托盘强制重载仍作为显式恢复入口。
完整回执与 host 扩展签名见 [SDK 生命周期](plugin-sdk-v2.md#运行时应用结果与生命周期)。

### 实施阶段

#### 阶段 A：差异计算

- [x] 抽出稳定的插件配置指纹工具。
- [x] 新增 `PluginChangeSet` 单元测试。
- [x] 区分布局字段和后端配置字段。

#### 阶段 B：PluginManager 单实例操作

- [x] 增加 `loadOne/stopOne/restartOne`。
- [x] 保留 `shutdownAll` 作为退出和灾难回退路径。
- [x] host 子插件增加按 ID 创建和销毁能力。
- [x] pybridge 不再只通过整体 `shutdown()` 管理全部 VM。

#### 阶段 C：模型增量更新

- [x] PluginListModel 支持按 ID 插入、移除和角色更新。
- [x] 位置变化正确地在三组 FilterModel 间移动。
- [x] QML delegate 只销毁受影响插件。

#### 阶段 D：可选热配置接口

- [x] SDK V2 定义 `validateConfig/applyConfig`。
- [x] 内置 clock/sysinfo 迁移并验证无状态丢失。
- [x] Python V2 增加 `set_config`，旧插件继续单实例重启。

### 主要修改点

- `app/src/ConfigHotReloader.{h,cpp}`
- `app/src/PluginManager.{h,cpp}`
- `app/src/PluginListModel.{h,cpp}`
- `app/src/PluginFilterModel.{h,cpp}`
- `plugins/pybridge/PyBridgePlugin.{h,cpp}`
- `plugins/pybridge/PyWorkerViewModel.{h,cpp}`

### 测试与验收

- 只改 clock 宽度时，clock 对象和其他插件对象地址均不变。
- 只改一个 Python 插件配置时，其他 Worker PID 不变。
- 禁用一个 C++ 插件不会关闭其他插件弹窗。
- 左/中/右移动后顺序正确，content width 记录不串插件。
- 目标插件加载失败时，其他插件继续运行，配置仍可再次修复。
- 强制重载仍可作为完整兜底流程使用。

### 风险与回滚

- 模型增量操作容易出现索引和 FilterModel 顺序问题；必须先完成差异和模型测试。
- DLL 单独卸载仍要求严格清空 QML 与 EventBus 引用，依赖 PF-01。
- 若增量应用中途失败，保留“目标插件失败、其他插件不回滚”的简单语义，避免复杂事务。

### 完成定义

- [x] 布局变化不销毁运行对象。
- [x] 配置变化最多重启目标插件。
- [x] host 子插件可独立启停。
- [x] 热重载回归覆盖 C++、Python、弹窗和三栏布局。
- [x] 原有全量退出顺序仍通过测试。

### 验收记录

- 2026-08-22：Release 构建通过，CTest 8/8 通过；Manager 集成测试覆盖原生插件、
  Python 子插件、加载失败隔离与 `shutdownAll()`。
- 2026-08-22：实际 taskbar 进程中修改 `sysinfo.width` 未触发任何插件 shutdown；修改
  `py_countdown.intervalMs` 只重建该 Worker；`sysinfo.intervalMs` 经 `applyConfig` 原地生效。

---

## PF-03：SDK V2、Manifest 与兼容性协商

**优先级：** P1
**目标版本：** 0.3.0
**状态：** 已完成

### 目标

为第三方插件建立可演进、可预检、可兼容的 SDK 和 Manifest，避免只能通过加载 DLL 后的
崩溃或日志判断 ABI 是否匹配。

### 实施前问题

- `PluginMetadata` 只有 ID、名称、版本和作者。
- IID 只能区分 `1.0`，不能表达最小宿主版本、能力或依赖。
- C++ 插件暴露 Qt C++ 类型，必须匹配 Qt、MSVC、架构和 CRT。
- Python `py_` 前缀只是文档约定，代码没有强制。
- sidecar 元数据与插件运行时返回的元数据没有一致性校验。

### 范围

- 定义统一 `PluginDescriptor` Manifest。
- 新增 `IBarPlugin2`，保持 V1 兼容。
- 加载代码前检查 ID、版本、宿主范围、架构和 SDK。
- 支持插件依赖和可选能力声明。
- 收紧 QML、设置页、i18n 和资源路径边界。

### 非目标

- 本阶段不解决 Qt C++ ABI 的根本稳定性问题。
- 不实现在线市场和自动下载依赖。
- 权限的运行时执行放在 PF-04。

### 当前 Manifest 与 SDK

原生插件通过 `IBarPlugin2` 与 IID `xuanhub.BarPlugin/2.0` 暴露 Descriptor、初始化、
配置验证/应用、ViewModel、QML URL 和停止能力。加载前校验 sidecar 的入口路径、
宿主范围、SDK、架构、Qt、编译器、CRT 与依赖，运行时 Descriptor 必须与 sidecar 一致。
V1 仅作为外部旧插件兼容入口；新 Python 插件继续使用全局唯一的 `py_` 前缀。

当前字段、返回类型、示例与独立 SDK 构建方式统一维护在
[SDK V2](plugin-sdk-v2.md)与 [Python Manifest](../plugins_py/README.md)，
本路线图不再保留与实现不同步的接口草案。

### 实施阶段

#### 阶段 A：Manifest 解析与校验

- [x] 新增 `PluginDescriptor` 和语义版本工具。
- [x] 校验必填字段、ID、版本、宿主范围和路径。
- [x] canonical path 必须处于插件目录内。
- [x] sidecar 解析失败时不实例化 DLL、不执行 Python。

#### 阶段 B：V2 接口和适配器

- [x] 新增独立 IID `xuanhub.BarPlugin/2.0`。
- [x] 实现 V1 到内部 Runtime 的适配器。
- [x] 迁移一个简单内置插件作为参考。
- [x] 验证 V1/V2 混合加载和卸载。

#### 阶段 C：依赖与能力

- [x] 构建插件依赖图和循环检测。
- [x] 缺少必需依赖时显示明确状态。
- [x] 可选依赖通过 Context 查询，不允许插件直接定位其他 DLL 对象。
- [x] capability 用于 UI 和服务注入，不作为装饰字段。

#### 阶段 D：SDK 发布

- [x] 提供 CMake 模板、固定编译器和 Qt 版本说明。
- [x] 输出 `XuanHubPluginConfig.cmake` 或独立 SDK 包。
- [x] 编写 V1 到 V2 迁移文档。

### 测试与验收

- 旧 V1 插件不修改即可加载。
- 宿主版本不满足时在加载 DLL 前拒绝并显示原因。
- `../outside.qml`、绝对越界路径和 junction 越界被拒绝。
- 重复 ID、循环依赖、缺少依赖和非法版本均有确定错误。
- V1/V2 插件可同时启用、热重载和退出。

### 风险与回滚

- 不得修改 V1 类的虚函数顺序或现有 IID。
- Manifest 双来源会产生漂移；V2 以 sidecar 为发现权威，运行时 descriptor 必须完全匹配。
- 语义版本解析先支持明确子集，避免一次引入过度复杂表达式。

### 完成定义

- [x] Descriptor schema、解析器和校验器稳定。
- [x] V1 兼容测试通过。
- [x] 至少 clock 和一个第三方示例迁移到 V2。
- [x] SDK 模板可在干净环境构建。
- [x] ABI 和兼容错误能在设置页直接看到。

### 验收记录

- 2026-08-22：Release 构建与 CTest 12/12 通过；V1/V2 混合加载、增量热配置、
  依赖排序及卸载均有集成测试覆盖。
- 2026-08-22：SDK 安装到全新目录后，`examples/plugins/v2_demo` 仅依赖已安装的
  `XuanHubPluginConfig.cmake` 独立配置和编译成功，产出 DLL、QML 与 Manifest。
- 2026-08-22：Manifest 测试覆盖宿主/ABI 不兼容、目录穿越、绝对路径、junction 越界、
  重复 ID、缺失依赖、循环依赖和非法版本；加载失败原因通过设置模型直接展示。

---

## PF-04：HostServices、权限与安全边界

**优先级：** P1
**目标版本：** 0.3.0
**状态：** 已完成

### 目标

把日志、通知、存储、密钥、设置跳转和系统操作收敛为版本化宿主服务，减少插件直接
依赖全局 QML Context 或自行访问宿主内部对象，并为未来隔离插件建立权限边界。

### 实施前问题

- `BarPluginContext` 只有 EventBus、configDir 和 pluginConfig。
- QML 插件隐式读取 `themeManager/barWindow/barScreenGeometry` 等全局对象。
- Python 无法使用托盘通知、宿主存储和设置跳转。
- 插件私有数据与共享配置没有正式目录契约。
- C++ 插件在宿主进程内，权限声明无法真正阻止直接 Win32/文件访问。

### 范围

- 定义版本化 `HostServices`。
- 提供每插件作用域的日志、通知、存储、密钥和导航服务。
- 为 QML 注入 `pluginContext`，逐步替代隐式全局。
- 定义权限声明、授权状态和拒绝语义。
- 明确“受信任原生插件”和“隔离插件”两种安全等级。

### 非目标

- 不承诺限制进程内 C++ 插件的操作系统权限。
- 不在本阶段实现 AppContainer。
- 不把业务 HTTP API 封装成宿主特定服务。

### 当前服务边界

HostServices 以插件 ID 绑定日志、通知、私有存储、密钥、设置跳转、Shell、语言和主题能力。
私有存储位于 `<configDir>/plugin-data/<plugin-id>/`，便携模式跟随 exe 目录。
服务执行路径与权限检查绑定身份；进程内原生代码仍是受信任代码，不能据此宣称沙箱。

Python 同步 RPC 当前开放日志、通知与本插件密钥读写，不等同于已开放全部原生 HostServices。
其线程要求、错误结果和跨运行时差异见 [Python HostServices](../plugins_py/README.md#hostservices-与权限)；
原生接口及 QML 上下文见 [SDK HostServices](plugin-sdk-v2.md#hostservices-与权限)。

### 实施阶段

#### 阶段 A：服务接口和作用域

- [x] 定义 `IHostServices` 及各最小子接口。
- [x] Context 只提供本插件绑定后的服务代理。
- [x] 日志自动带插件 ID，不允许伪造其他插件来源。
- [x] 存储和密钥服务自动限定插件命名空间。

#### 阶段 B：QML pluginContext

- [x] `PluginSlot` 注入 `pluginContext`。
- [x] 提供主题、语言、屏幕、bar 交互和服务属性；标准弹窗留给 PF-07。
- [x] 迁移内置插件，保留旧全局属性一整个兼容周期。
- [x] 增加缺失权限时的确定错误。

#### 阶段 C：Python RPC 服务

- [x] Worker 协议支持调用允许的 HostServices。
- [x] 插件身份由宿主绑定，请求不接受 Worker 自报其他 ID。
- [x] 限制消息大小、串行并发、超时和结果类型。
- [x] 日志和通知先作为试点能力。

#### 阶段 D：权限展示

- [x] 设置页显示插件声明和实际授予权限。
- [x] 提供发现阶段即可使用的权限预览模型；PF-09 安装流程直接复用。
- [x] 对进程内插件明确显示“受信任、权限仅供说明”。

### 测试与验收

- 两个插件不能读取彼此存储或密钥。
- `../`、绝对路径、junction 和非法文件名无法越界。
- 未声明通知权限的隔离插件请求被拒绝并记录日志。
- 旧插件在兼容期继续通过全局 Context 正常工作。
- Python 可以通过服务发送通知但不能伪造其他插件 ID。

### 风险与回滚

- 服务接口过大将形成新的不稳定 ABI；优先小接口、能力查询和版本号。
- QML 全局移除不能一次完成，应先增加 `pluginContext`，最后再弃用旧属性。
- 原生插件的权限是信任提示而非强制隔离，UI 和文档必须明确说明。

### 完成定义

- [x] HostServices 有稳定版本和能力查询。
- [x] 存储、密钥、日志、通知完成跨插件隔离测试。
- [x] 内置 QML 插件迁移到 pluginContext。
- [x] Python 至少接入日志和通知服务。
- [x] 权限说明与实际安全边界一致。

### 验收记录

- 2026-08-22：全量 Release 构建与 CTest 14/14 通过；私有存储、DPAPI 密钥、路径清理、
  junction 越界、权限拒绝、Python 服务代理和插件身份绑定均有回归测试。
- 2026-08-22：设置页同时展示 API、能力、声明权限、实际授权与隔离级别；原生插件明确
  标为进程内受信任，Python 插件仅授予宿主支持的隔离权限。
- 2026-08-22：内置 QML 已迁移到 `pluginContext` 并保留旧全局回退；安装后的 SDK 可独立
  编译使用 HostServices 的第三方 V2 示例，Python 8/8 测试通过。

---

## PF-05：EventBus 2.0 与跨运行时通信

**优先级：** P1
**目标版本：** 0.3.0
**状态：** 已完成

### 目标

在保留松耦合 Topic 模型的前提下，增加作用域订阅、请求响应、状态保留、Payload 版本和
Python 接入，使 EventBus 成为 C++、Python、宿主服务之间统一且可观测的通信层。

### 实施前问题

- V1 只有 `publish/subscribe/unsubscribe`。
- 同线程订阅者可能同步阻塞发布者。
- 没有请求响应、超时、取消和相关 ID。
- `locale.request/changed` 等状态通过自定义双 Topic 模拟。
- Python 子插件无法使用 EventBus。
- Topic 没有所有者、命名校验和 Payload 版本。

### 范围

- 保留 V1 广播接口。
- 新增订阅句柄、插件作用域和异步投递策略。
- 新增 retained state 和 request/response。
- 新增 Topic 命名和 Payload 版本约定。
- 通过 Python Bridge 暴露受限总线能力。
- 提供调试追踪与慢订阅者日志。

### 非目标

- 不把 EventBus 变成可调用任意宿主对象的通用 RPC。
- 不允许跨进程传递 QObject、指针或自定义 C++ 类型。
- 不在本阶段提供跨机器或局域网事件通信。

### 当前 Topic 与 API

V2 使用 `app.*`、`service.<name>.*` 与 `plugin.<id>.*` 命名空间；跨插件访问需声明对应权限。
宿主填充信封中的身份和时间，异步排队投递，支持保留状态和请求响应；作用域停止会取消订阅与请求。
V1 同步广播只用于兼容，不能混用 V1 payload 与 V2 envelope。

原生签名、信封字段和背压见 [EventBus V2](plugin-sdk-v2.md#eventbus-v2)；
Python 代理 API 与事件队列见 [Python EventBus](../plugins_py/README.md#eventbus-v2)。

### 实施阶段

#### 阶段 A：V1 安全层

- [x] 完成 PF-01 的作用域订阅。
- [x] 记录发布来源、订阅数量和槽耗时。
- [x] 慢槽只告警，不自动切线程。

#### 阶段 B：Retained State

- [x] 用 state 替代 locale/theme 的 request/changed 双 Topic 模式。
- [x] 新订阅者可选择立即收到当前状态。
- [x] 状态有所有者，所有者卸载后按策略保留或清除。

#### 阶段 C：请求响应

- [x] 加入相关 ID、超时、取消和错误码。
- [x] 同一请求只接受一个响应或明确的聚合策略。
- [x] 响应者卸载时自动结束未完成请求。

#### 阶段 D：Python 接入

- [x] Worker 握手声明 EventBus V2 能力。
- [x] Python API 支持 publish/subscribe/request/respond。
- [x] IPC 对事件做队列上限和背压。
- [x] 插件停止时自动清除所有订阅和未完成请求。

### 测试与验收

- V1 订阅行为完全兼容。
- 新订阅者可立即收到当前 locale/theme state。
- 请求成功、超时、响应者卸载和调用者取消均有确定结果。
- Python 与 C++ 插件可以通过命名空间受控通信。
- 事件风暴不会无限增长内存；超过队列限制时有日志和丢弃策略。
- 设置页或调试日志能查看最近 Topic 与耗时，不记录敏感 Payload 明文。

### 风险与回滚

- EventBus 不应演变成任意 RPC 容器；复杂宿主操作继续走 HostServices。
- Payload 必须保持 JSON/QVariant 安全集合，避免跨 DLL 自定义类型 ABI。
- 默认异步会改变时序；V1 保持现有语义，V2 新接口明确排队语义。

### 完成定义

- [x] V1/V2 并存测试通过。
- [x] C++/Python 跨运行时示例通过。
- [x] state 和 request/response 有完整超时及卸载测试。
- [x] Topic 命名和权限规则写入 SDK 文档。

### 验收记录

- 2026-08-22：Release 全量构建与 CTest 14/14 通过；覆盖 V1/V2 并存、locale/theme
  retained state、请求成功/超时/取消/响应者卸载，以及真实 Python Worker 与 C++ 间双向通信。
- 2026-08-22：事件风暴测试验证每订阅者 256 条上限，300 条事件稳定投递 256 条并丢弃
  44 条；诊断只记录 Topic、来源、订阅数和耗时，不记录 Payload。
- 2026-08-22：Python worker 契约测试 9/9 通过，握手、publish/subscribe/request、串行
  ack 与停止清理均已接入；SDK 与 `plugins_py/README.md` 已记录权限和通配规则。

---

## PF-06：配置 Schema、迁移、校验与通用密钥

**优先级：** P1
**目标版本：** 0.3.0
**状态：** 已完成

### 目标

让第三方插件能够自行声明配置版本、迁移规则、复杂字段和敏感数据，不再由宿主针对内置
插件编写迁移或密钥特殊代码。

### 实施前问题

- 设置 schema 适合简单字段，但复杂数组通常必须自绘。
- 内置旧中文枚举迁移由宿主硬编码。
- `py_usage_hub` 嵌套厂商密钥由 SettingsPluginModel 和 ConfigService 特判。
- 自绘设置页可写任意 JSON，缺少统一插件侧验证。
- 插件没有配置版本和迁移失败恢复机制。

### 范围

- 在插件 config 内增加独立配置版本。
- 支持迁移、验证、默认值补全和弃用字段。
- 扩展通用 schema 表达能力。
- 密钥字段支持嵌套对象和可重复数组。
- 保存失败保持原配置和原密钥，不产生半写入状态。

### 非目标

- 不把设置 Schema 发展成完整通用 UI 描述语言。
- 不允许插件迁移代码直接写配置文件或密钥库。
- 不自动翻译用户输入、服务端内容和其他个人数据。

### 当前配置契约

配置条目以 `configVersion` 标识版本。迁移先作用于内存副本并校验，不在加载时覆盖配置；
设置页采用建议并保存后才原子写回。未知字段保留，未来版本与迁移失败仅阻止目标插件。

嵌套密钥由 schema 的 `secret`、JSON Pointer 和数组稳定 `itemKey` 定位，重排不串位；
密钥库与配置保存采用可回滚事务。原 `usage_hub` 的迁移记录属于历史验收，
当前账户与兼容导入由 Token Usage 承接。
字段、时序和错误边界见 [SDK 设置 Schema](plugin-sdk-v2.md#设置-schema)、
[Python 配置迁移](../plugins_py/README.md#配置版本与迁移)与
[Token Usage](../plugins_py/agent_usage/README.md)。

### 实施阶段

#### 阶段 A：版本与通用迁移器

- [x] 配置条目增加 `configVersion`，缺失视为 1。
- [x] 加载时只生成迁移建议，不直接覆盖文件。
- [x] 设置保存或明确迁移操作时原子写入新版本。
- [x] 迁移失败保留旧配置并停用目标插件，不影响其他插件。

#### 阶段 B：Schema 扩展

- [x] 支持 object/array、条件显示、条件启用、regex 和 multiline。
- [x] 枚举继续使用稳定 value 与可翻译 label。
- [x] 自绘页与通用 schema 共用同一个 ConfigDraftModel。
- [x] 加入插件侧最终验证钩子。

#### 阶段 C：通用密钥路径

- [x] 用 schema 遍历替代 `py_usage_hub` 特判。
- [x] 密钥 ID 使用插件 ID + JSON Pointer + 稳定 itemKey。
- [x] DPAPI 写入与 config 原子提交形成可回滚事务。
- [x] 删除数组项时清理对应孤儿密钥。

#### 阶段 D：内置迁移

- [x] countdown/todo/intime 从宿主硬编码迁移到插件自有规则。
- [x] usage_hub 迁移到通用数组密钥。
- [x] 删除宿主中仅服务单插件的特殊逻辑。

### 测试与验收

- 从多个历史配置版本逐级迁移到最新版。
- 迁移抛异常、返回非法 JSON 或断电模拟时原配置不损坏。
- 数组重排、删除、新增不会把 A 账号凭据交给 B。
- 解密失败不会把引用对象或旧密文传给插件。
- 自绘页与通用表单执行同一套最终验证。
- 未知配置字段继续保留。

### 阶段验收记录

- 2026-08-22：阶段 A 完成。原生插件通过独立 `IPluginConfigMigration` 接口迁移，Python
  Worker 通过 `CONFIG_VERSION/migrate_config/validate_config` 在 `init()` 前迁移；两者均只
  生成内存建议，设置页明确采用并保存后才原子写回。
- 2026-08-22：配置、Manifest、运行时和 PluginManager 回归覆盖缺省/显式/未来版本、迁移
  建议、失败隔离及版本差异热重载；Python 契约测试 11/11，真实 Worker 集成测试通过。
- 2026-08-22：阶段 B 的通用表单已支持 object/array JSON 编辑、条件显示/启用、regex 与
  multiline；schema 表单和 settingsQml 均经 SettingsPluginModel/SettingsPluginProxy 访问同一
  草稿，枚举保持稳定 value 与可翻译 label 分离。
- 2026-08-22：阶段 B 完成。已加载的原生 V1/V2 插件和提供 `validate_config()` 的 Python
  插件均在写文件前执行只读终校；Python 经隔离 IPC 验证并设 5 秒上限，拒绝或超时不会调用
  `applyConfig/set_config`，也不会修改配置文件。
- 2026-08-22：阶段 C 完成。ConfigSecretProcessor 按 schema 递归处理 object/array 密钥，
  使用插件 ID + RFC 6901 JSON Pointer + 稳定 itemKey；config 与 DPAPI 由可回滚事务协调，
  数组重排、恶意跨项引用、删除孤儿和旧点号 ID 迁移均有回归覆盖，宿主不再特判 usage_hub。
- 2026-08-22：阶段 D 完成。countdown、todo、intime 通过各自的 `CONFIG_VERSION=2` 和
  `migrate_config/validate_config` 接管旧中文枚举及旧分钟字段；宿主设置模型不再按插件 ID
  迁移。Release 全量构建与 CTest 14/14 通过，Python 内置迁移和 Worker 测试 16/16 通过。

### 风险与回滚

- 自动迁移具有数据写入风险；初期只在用户点击保存时提交。
- 插件迁移代码本身不可信，Python 迁移应在 Worker 内运行并设置超时。
- 密钥事务需要先写新密钥、再保存配置、失败时恢复或删除新写入项。

### 完成定义

- [x] 宿主不再包含具体插件 ID 的配置迁移和密钥特判。
- [x] Schema object/array 与嵌套密钥通过测试。
- [x] 配置迁移可观察、可失败、可回滚。
- [x] 内置插件全部迁移并保留旧配置兼容。

---

## PF-07：标准弹窗、动作扩展与响应式布局

**优先级：** P1
**目标版本：** 0.4.0
**状态：** 已完成

### 目标

把插件反复实现的弹窗定位、焦点和关闭逻辑收归宿主，并允许插件声明快捷动作、托盘动作
和更完整的布局偏好，降低 QML 插件开发难度和界面类崩溃概率。

### 实施前问题

- 多个插件复制 `mapToGlobal + barScreenGeometry + 稳定后显现` 逻辑。
- 点击 bar 关闭、toggle 防重开、transient parent 等细节容易遗漏。
- 插件无法标准化地向托盘或 XuanHub 快捷菜单贡献动作。
- 布局只有区域、顺序和固定宽度，空间不足时只能裁剪。
- QML 加载失败只有简单占位符。

### 范围

- 提供宿主管理的 PopupHost/PopupService。
- 定义插件 Action 描述和统一调用。
- 扩展 min/max/flex/priority/overflow 布局。
- 提供标准错误、加载中和空状态组件。
- 保持插件自建 Window 作为高级兼容路径。

### 非目标

- 不在本阶段重写整个状态栏 QML 布局系统。
- 不禁止高级插件继续创建自己的 Window。
- 不引入多行状态栏或任意网格布局，先完成单行空间管理。

### 当前 UI 契约

插件通过 `import XuanHub` 使用 `PluginPopup`，设置 `anchorItem`、`pluginContext`、
`width/height`，以 `toggleFromBar/openAnchored/closePopup` 控制窗口。
宿主负责当前屏边界、顶部/底部方向、DPI、多屏、互斥、失焦、Esc 和动态高度稳定显现。
不提供旧草案中的 `PluginItem.popup` 或 `preferredWidth/preferredHeight` 接口。

动作由 Manifest 声明稳定 ID、标签、位置与状态，宿主仅调用已声明入口。
appbar 响应式布局按尺寸、priority 和 overflow 分配槽位；taskbar 和用户固定宽保持原语义。
可选 `hostContentWidth` 支持按实际内容宽度重排。
现行示例见 [标准弹窗](plugin-sdk-v2.md#标准弹窗)、[声明式动作](plugin-sdk-v2.md#声明式动作)
和[响应式布局](plugin-sdk-v2.md#响应式布局)。

### 实施阶段

#### 阶段 A：PopupHost

- [x] 从 usage_hub/todo/heartrate 提取共同定位状态机。
- [x] 实现单插件和跨插件弹窗互斥策略。
- [x] 加入多屏、顶部/底部、100–200% DPI 测试。
- [x] 迁移一个简单插件和一个异步高度复杂插件。

#### 阶段 B：Action 系统

- [x] 解析动作元数据并本地化 label。
- [x] 接入 XuanHub 快捷菜单和托盘菜单。
- [x] 动作可根据插件状态动态 enabled/checked。
- [x] Python/C++ 使用统一调用结果。

#### 阶段 C：响应式布局

- [x] 计算三区域可用宽度和插件优先级。
- [x] 支持收缩、隐藏和 overflow 菜单。
- [x] 设置窗口提供可理解的布局设置，不暴露复杂数值为默认路径。
- [x] 固定宽兼容逻辑保持不变。

### 测试与验收

- appbar/taskbar、顶部/底部和多 DPI 下弹窗不越界。
- 同时点击两个插件不会出现重叠失焦窗口。
- 语言切换和主题切换不销毁弹窗内部状态。
- Action 在托盘、快捷菜单和插件菜单行为一致。
- 状态栏空间不足时按 priority 收缩或进入 overflow，不覆盖相邻插件。
- 旧插件自建 Window 继续可用。

### 阶段验收记录

- 2026-08-22：阶段 A 完成。宿主提供 `PopupService + PluginPopup`，统一逻辑坐标定位、
  顶部/底部展开、动态高度稳定显现、bar toggle 守卫、Esc/失焦关闭和跨插件互斥；定位测试
  覆盖负坐标副屏及 100%/150%/200% 缩放。clock、usage_hub、todo、heartrate 已迁移，
  QML 静态检查通过；taskbar 便携宿主启动验证无 QML 加载错误。
- 2026-08-22：阶段 B 完成。V1/V2 原生插件与 Python 子插件统一从 Manifest 解析动作，
  `PluginActionRegistry` 负责 label 本地化、placement 聚合和动态 enabled/checked；托盘与玄枢
  快捷菜单共用受控调用入口，只接受已声明 ID。sysinfo 原生刷新和 todo Python 清理动作作为
  双运行时示例，回归覆盖未声明、动态禁用、同步结果和异步排队结果；真实宿主启动无 QML 错误。
- 2026-08-22：阶段 C 完成。Manifest 的 `region/minWidth/preferredWidth/maxWidth/flex/priority/
  overflow` 对原生与 Python 插件使用同一校验规则；appbar 按全栏可用宽度先收缩低优先级插件，
  再执行 hide/menu 溢出，宽屏时在 maxWidth 内按 flex 扩展。未声明布局、taskbar 紧凑模式和
  config 固定宽保持旧行为；设置页解释自动策略与手动覆盖关系。分配器回归覆盖宽、中、窄三档，
  内置 sysinfo/todo 已接入，真实宿主启动无 QML 错误。

### 风险与回滚

- QML Window 平台行为复杂，先迁移内置插件验证后再标记为 SDK 稳定能力。
- overflow 会改变现有布局预期，默认只在明确启用时生效。
- Action 不得直接暴露任意 QML 函数名，应通过 Runtime 验证声明的 ID。

### 完成定义

- [x] 至少三个复杂内置弹窗迁移到 PopupHost。
- [x] 快捷菜单和托盘动作扩展可用。
- [x] 响应式布局通过多宽度预算验收。
- [x] 插件开发示例不再需要复制弹窗定位代码。

---

## PF-08：Python Bridge Protocol V2

**优先级：** P1
**目标版本：** 0.4.0
**状态：** 已完成

### 目标

在保持 Python 插件易开发和独立进程隔离的前提下，增加能力握手、主动数据推送、异步调用
结果、取消、HostServices 与 EventBus，并建立清晰的背压和依赖管理策略。

### 实施前问题

- 数据只能由宿主周期性 `update()` 拉取。
- `plugin.call()` 只返回是否入队，无法得到成功、错误和结果。
- 同一插件请求完全串行，慢请求会阻塞显示更新。
- Worker 只支持固定操作集合，无法协商新能力。
- 第三方依赖只能依赖用户 Python 或手工打入 Bundle。
- IPC Token 位于命令行，主要防误连接而非同用户恶意进程。

### 范围

- 协议握手与版本协商。
- Worker 主动推送值变化和事件。
- 调用 ID、结果、错误、取消和进度。
- HostServices/EventBus V2 RPC。
- 队列上限、优先级和背压。
- Python 版本与依赖声明、doctor 检查。

### 非目标

- 不在后台静默联网安装 pip 包。
- 不允许 Python 直接获得 Qt/QML 对象。
- 不把 IPC 当作通用远程网络协议。

### 当前 Protocol V2 契约

hello 绑定一次性 token、protocol、pluginId 和传输 capabilities；插件只实现模块级函数，
不自行拼接 socket 帧。V1 hello 保持兼容，插件动态 `set_config/validate_config` 能力在初始化回执中声明。

`plugin.call()` 同步返回 `queued/id`，最终结果和进度分别通过 `callFinished/callProgress` 发出；
`cancelCall` 只取消排队项，运行中返回 `not_interruptible`。
后台 `emit_values` 发送顶层 patch，Worker 与 Qt 两端合并；`emit_event` 使用有界队列。
准确 hello、API、队列限制和线程规则见 [Bridge Protocol V2](../plugins_py/README.md#bridge-protocol-v2)
及其后续章节，不将早期协议草案作为兼容依据。

### 实施阶段

#### 阶段 A：协议层重构

- [x] 提取 FrameCodec、消息校验和协议版本。
- [x] 增加握手、能力列表和兼容测试。
- [x] IPC 限制继续保持 4 MiB、深度限制和安全 JSON 集合。

#### 阶段 B：调用结果与取消

- [x] 每次 QML 调用返回 request ID。
- [x] Worker 返回结果、稳定错误码和动态详情。
- [x] 支持取消尚未开始的请求。
- [x] 运行中 Python 代码无法强制安全取消时，明确返回“不支持中断”。

#### 阶段 C：主动推送

- [x] Worker 提供线程安全 `emit_values/emit_event` API。
- [x] 协议发送集中在单线程，后台线程不得直接写 Socket。
- [x] 宿主合并高频 patch，并限制事件队列。
- [x] heartrate 作为高频推送验证插件。

#### 阶段 D：服务和事件

- [x] 接入 PF-04 HostServices。
- [x] 接入 PF-05 EventBus。
- [x] 权限和插件身份由宿主绑定。

#### 阶段 E：依赖检查

- [x] Manifest 支持 Python 版本和包声明。
- [x] doctor 检测缺失包、版本、架构和原生扩展兼容。
- [x] 支持离线 wheel 或插件私有环境，但安装必须用户确认。

### 测试与验收

- V1 插件无需修改继续运行。
- BLE 高频数据通过 push 更新，CPU/IPC 明显低于紧循环轮询。
- 调用成功、业务错误、异常、超时、取消和 Worker 重启均返回确定状态。
- 事件队列达到上限时内存不持续增长，日志说明丢弃策略。
- 后台线程只操作 Python 状态和桥接发送队列，不触碰 QML。
- 缺少依赖时插件显示明确 doctor 建议，宿主不崩溃。

### 阶段验收记录

- 2026-08-22：阶段 A 完成。`PyBridgeProtocol` 统一处理 4 字节大端长度帧、4 MiB 上限、
  32 层 JSON 深度和对象消息校验；Worker V2 hello 绑定 protocol/pluginId/capabilities，宿主拒绝
  超前版本与身份不匹配，同时将缺少新字段的旧 hello 识别为 V1。协商版本和能力进入健康快照，
  无进程协议测试覆盖分片/连续帧、超限、深层 JSON、V1/V2 与非法握手，真实 Worker 集成通过。
- 2026-08-22：阶段 B 完成。`plugin.call()` 保留 queued 字段并返回稳定 call ID，完成后通过
  `callFinished` 交付结果或 code/message/details；Worker 将显式 `CallError`、参数错误、异常和
  超时映射到稳定错误码，进度通过 `report_progress()` 与 `callProgress` 传递。`cancelCall()` 只
  移除尚未执行的队列项；运行中调用明确返回 `not_interruptible`，Worker 故障会把所有未完成
  调用收敛为确定失败。测试覆盖成功、业务错误、异常、进度和取消。
- 2026-08-22：阶段 C 完成。`emit_values/emit_event` 可从 Python 后台线程写入受锁保护的
  内存队列，socket 只由 Worker 主循环发送；values 在 Worker 与 Qt 两端合并，sequence 拒绝
  乱序覆盖，插件事件队列固定为 128 并丢弃最新项。声明 `PUSH_VALUES = True` 后宿主只取一次
  初始快照并停止周期轮询。heartrate 的扫描、连接、曲线与心率缓存均迁移到 push；100 个连续
  心率采样合并为 1 帧，真实 heartrate Worker 验证无周期 update 定时器。
- 2026-08-22：阶段 D 完成。Worker 握手与初始化能力明确协商 `host_services.v1` 和
  `event_bus.v2`；HostServices 首批日志、通知 RPC 复用 PF-04 的确定错误模型，EventBus 支持
  publish/subscribe/unsubscribe/request/response。请求不含可覆盖的插件 ID，宿主按子插件实例
  绑定身份、声明权限与 topic scope。回归覆盖授权通知、权限拒绝及跨运行时事件请求响应。
- 2026-08-22：阶段 E 前两项完成。`python.version` 和 `python.packages` 使用无需 pip 的确定
  约束子集；只读 doctor 由实际 Worker 解释器执行，检查版本、x64 位数、distribution/导入根及
  `.pyd` ABI 标签，不加载插件 `main.py`。失败通过 host diagnostics 进入设置页“最近错误”，
  包含稳定错误码对应的包名和修复建议；缺包回归验证 Worker 未启动。
- 2026-08-22：阶段 E 完成。`python.environment` 支持 `private` 模式与插件根内的相对
  wheel 目录；宿主解析 canonical path 拒绝目录穿越/junction 越界，环境固定写入配置目录的
  `python-envs/<id>` 命名空间。设置页仅在存在完整离线计划时显示安装按钮，并在模态确认中列出
  包和 wheel 数量；确认后异步创建 venv，以 `--no-index --only-binary=:all:` 安装，成功后使用
  私有解释器加载目标插件。真实纯 Python wheel 安装、空目录拒绝、未确认不创建环境、全量测试和
  设置窗口 QML 冒烟均通过。

### 风险与回滚

- Worker 主动发送会打破严格一问一答模型，必须先重构消息分发状态机。
- Python 线程写 Socket 容易交错损坏帧，必须由桥接主线程统一发送。
- 高频 patch 应合并，不能把每个心率采样直接变成 QML 信号。

### 完成定义

- [x] V1/V2 协议兼容测试完整。
- [x] 主动推送、调用结果、取消和服务调用通过测试。
- [x] heartrate 与 usage_hub 迁移验证真实场景。
- [x] SDK 文档包含线程和背压范式。

### 总体验收记录

- 2026-08-22：PF-08 完成。协议测试覆盖 V1 回退、V2 身份/能力协商、帧分片/连续消息、
  4 MiB 和深度边界；真实 Worker 覆盖调用结果、稳定错误、进度、排队取消、HostServices、
  EventBus、配置迁移和热配置。heartrate 验证 100 个高频采样合并且无周期 update；usage_hub
  验证 push-only、热配置不重启、刷新结果和未知动作错误。依赖 doctor 与离线私有环境覆盖
  版本、x64、包、原生 ABI、canonical 路径、未确认不创建环境及真实 wheel 安装。线程、队列、
  背压和第三方 API 范式已写入 `plugins_py/README.md`。

---

## PF-09：插件包、安装、更新、签名与回滚

**优先级：** P2
**目标版本：** 0.4.0
**状态：** 已完成

### 目标

定义可验证的 `.xuanplugin` 包和本地插件管理流程，让用户无需手工复制目录即可安装、升级、
停用、卸载和回滚插件，并为未来插件仓库保留接口。

### 实施前问题

- 插件目录本身就是安装结果，没有包清单和文件哈希。
- 没有安装事务、版本回滚和来源记录。
- 不能在安装前查看权限、依赖和宿主兼容性。
- 第三方 QML/Python 文件没有签名或完整性信息。
- 宿主打包脚本只面向内置插件，不是第三方发布工具。

### 范围

- 定义离线 `.xuanplugin` 包、清单、哈希和可选签名。
- 支持本地安装、升级、停用、卸载和单版本回滚。
- 保存来源、权限、发布者和安装时间等记录。
- 在本地包流程稳定后支持用户显式配置的更新索引。

### 非目标

- 不在本阶段建设官方公开插件市场、评分或支付系统。
- 不默认自动下载安装更新。
- 不允许包安装脚本执行任意代码；安装过程只做声明式文件操作。

### 包格式

```text
plugin.json
manifest.sha256
signature.json          可选
payload/                原插件运行目录原样保存
LICENSE
README.md
```

包使用 ZIP 容器但扩展名为 `.xuanplugin`。除哈希清单自身与可选签名文件外，所有普通文件必须列入清单；禁止绝对路径、`..`、
设备名、符号链接和解压炸弹。完整 Schema 1 契约及参考命令见
`docs/xuanplugin-format.md`。

### 安装记录

```json
{
  "id": "plugin.demo",
  "version": "1.2.0",
  "source": "local-file",
  "installedAt": "ISO-8601",
  "packageHash": "sha256:...",
  "publisher": "...",
  "previousVersion": "1.1.0"
}
```

### 实施阶段

#### 阶段 A：本地包校验器

- [x] 定义包 schema 和哈希清单。
- [x] 校验路径、大小、压缩比、文件数量和 Manifest。
- [x] 复用 PF-03 兼容性和 PF-04 权限检查。
- [x] 只解压到临时目录，全部通过后再安装。

#### 阶段 B：事务安装与回滚

- [x] 安装到版本化 staging。
- [x] 停止目标插件后原子切换当前版本。
- [x] 失败恢复旧版本和旧配置。
- [x] 卸载默认保留用户数据，另提供明确“删除数据”选项。

#### 阶段 C：签名和发布者

- [x] 定义签名覆盖范围和公钥标识。
- [x] 未签名包允许本地安装但明确警告。
- [x] 签名无效必须拒绝，不能降级为普通警告。
- [x] UI 显示来源、哈希、发布者和权限。

#### 阶段 D：更新源

- [x] 先支持用户显式添加的静态索引 URL。
- [x] 检查更新与安装更新分离，默认不自动执行。
- [x] 下载后仍走同一离线包校验器。
- [x] 保留至少一个可回滚版本。

### 实施记录

- 2026-08-22：阶段 B 完成。`PluginPackageStore` 使用不可变版本目录、staging 和原子
  `current.json` 指针实现安装、升级、单版本回滚与卸载；运行中的目标插件先经 PF-02
  单插件停止，再切换版本并恢复运行，启动失败会自动切回旧指针。宿主和 pybridge 均优先
  解析当前受管版本，同 id 的内置副本作为卸载后的后备。
- 2026-08-22：设置页已接入本地 `.xuanplugin` 选择和安装确认，安装前展示运行时、版本、
  权限、来源、发布者与包 SHA-256；受管插件详情提供回滚和卸载操作，卸载默认保留用户
  数据，只有显式开启选项才删除。
- 2026-08-22：阶段 C 完成。签名包以 ECDSA P-256/SHA-256 覆盖 `manifest.sha256`
  原始字节，`plugin.json` 中受哈希保护的签名声明阻止简单移除 `signature.json` 后降级；
  Windows CNG 独立验证签名，无效签名、算法/keyId 不一致或签名文件缺失均拒绝。参考工具
  使用 RFC 6979 确定性签名并保持包可复现，生成的私钥若进入插件目录会 fail closed。
  设置页区分“签名有效”和“发布者已受信任”，同时展示 keyId；未签名本地包仍可由用户
  明确确认安装。
- 2026-08-22：阶段 D 完成。设置页支持显式维护 HTTPS 或本机 `file:` 静态索引；检查索引、
  下载验证和安装确认是三个独立动作，不自动下载或安装。下载流先限制声明大小并校验
  SHA-256，再复用离线包校验器核对 Manifest、兼容性、权限和签名；已签名插件还会固定
  原发布者 keyId。不同索引对同一版本给出冲突记录时拒绝更新，受管版本目录继续保留旧版
  供故障恢复和手动回滚。

### 测试与验收

- 路径穿越、超大文件、重复路径、符号链接和哈希不匹配被拒绝。
- 安装中断不会留下半安装插件。
- 更新失败能恢复旧插件和旧配置。
- 不兼容宿主版本、缺少依赖和权限变化在安装前显示。
- 签名包验证通过；被修改一个字节后验证失败。
- 便携模式和普通模式安装根目录正确。

### 风险与回滚

- 包安装涉及文件替换和 DLL 占用，必须依赖 PF-02 单插件停止。
- Windows 杀毒软件可能短暂锁定新文件，应使用 staging、重试和明确错误。
- 在线索引属于供应链高风险能力，必须晚于本地包校验和签名。

### 完成定义

- [x] `.xuanplugin` 规范和参考打包器完成。
- [x] 本地安装、升级、卸载和回滚通过故障注入测试。
- [x] 签名与权限信息在 UI 可见。
- [x] 在线更新不绕过离线安全门禁。

---

## PF-10：开发者 CLI、测试工具与运行时观测

**优先级：** P1
**目标版本：** 持续交付
**状态：** 已完成

### 目标

把目前依赖文档和真实宿主人工验证的开发流程变成可重复工具，为 C++、Python、QML、设置
和语言包提供统一创建、校验、测试、打包和诊断入口。

### 实施前问题

- 项目测试已覆盖部分配置、语言和 Python Worker，但没有插件 SDK 测试框架。
- QML 根节点、宽度、属性注入和弹窗契约主要靠人工遵守。
- Manifest、Schema、i18n、权限和包安全没有统一校验命令。
- 用户遇到插件问题时只能查看整份日志。
- 没有插件级 CPU、内存、队列和最近成功时间视图。

### 范围

- 提供插件创建、静态校验、Worker 测试、诊断和打包工具。
- 建立内置插件 CI 门禁和机器可读输出。
- 在设置窗口展示统一健康信息并导出脱敏诊断。
- 为 QML 提供最小 Smoke Test，不取代实际宿主视觉验收。

### 非目标

- 不把 CLI 变成另一套独立于宿主的 Manifest/Schema 实现。
- 不承诺自动判断所有视觉正确性。
- 不默认持续采集高频性能数据或上传遥测。

### CLI 规划

```text
xuanhub-plugin create
xuanhub-plugin validate
xuanhub-plugin test
xuanhub-plugin run
xuanhub-plugin doctor
xuanhub-plugin package
xuanhub-plugin install
xuanhub-plugin inspect
```

### 校验内容

- Manifest schema、ID、版本和宿主范围。
- 文件路径边界和未声明文件。
- C++ DLL 架构、Qt、MSVC、CRT 和 IID。
- Python 版本、依赖和原生扩展架构。
- QML 根节点 `property var plugin`、正宽度和 import。
- settings schema、默认值、枚举稳定值和 secret 标记。
- zh-CN/en-US 目录、上下文隔离和翻译完整度。
- 凭据形状、日志、缓存、VCS 元数据和用户绝对路径。
- 插件包哈希、签名和权限。

### 测试层级

1. **静态校验：** 不执行插件代码。
2. **Python Worker 测试：** 独立启动 Worker，验证生命周期、超时和异常。
3. **QML Smoke Test：** 在测试引擎中加载根 Item，检查契约和基本绑定。
4. **宿主集成测试：** 临时配置启用目标插件，验证布局和健康状态。
5. **人工视觉验收：** 多 DPI、多屏、主题和语言。

### 运行时观测

设置页每个插件显示：

```text
状态
版本/API 版本
启动耗时
最近成功更新时间
最近错误
重启次数
Python PID
CPU/内存（可选采样）
队列深度
打开日志
重新启动
导出诊断
```

诊断导出必须默认脱敏，不包含 API Key、Cookie、完整用户路径或配置明文。

### 实施阶段

#### 阶段 A：Validator

- [x] 先实现只读 `validate`，复用宿主 Manifest/Schema/i18n 解析器。
- [x] 输出机器可读 JSON 和用户可读文本。
- [x] CI 对所有内置插件执行。

#### 阶段 B：Python Test Harness

- [x] 模拟宿主 IPC，运行 init/update/invoke/set_locale/stop。
- [x] 支持超时、崩溃、异常、消息大小和重启测试。
- [x] 插件作者无需 Qt/MSVC 即可运行。

#### 阶段 C：QML Smoke Test

- [x] 注入最小 theme/locale/pluginContext 假对象。
- [x] 检查加载错误、根属性和尺寸。
- [x] 生成可选截图供人工对比，不把截图测试作为唯一判据。

#### 阶段 D：诊断和指标

- [x] PF-01 健康数据进入设置页。
- [x] 导出插件级脱敏诊断包。
- [x] 日志支持插件 ID 过滤和稳定错误码。

#### 阶段 E：创建和打包

- [x] `create` 生成 C++/Python 模板。
- [x] `package` 接入 PF-09 包格式和安全门禁。
- [x] 文档示例全部由模板生成或验证，避免漂移。

### 测试与验收

- 在无 Qt 环境中可以校验和测试纯 Python 插件。
- 故意构造的 Manifest、QML、i18n、secret 和凭据问题均能被定位。
- CLI JSON 输出稳定，可用于 CI。
- 诊断包通过独立敏感信息扫描。
- 内置插件全部接入 CI Validator。

### 实施记录

- 2026-08-22：新增 `scripts/xuanhub_plugin.py validate/test/run`，提供稳定 JSON 诊断、
  Protocol V2 Worker 生命周期测试和带可选截图的离屏 QML Smoke Test；10 个内置插件均
  注册独立 CTest Validator。
- 2026-08-22：设置页展示启动耗时、最近成功时间、Python PID 与最近错误码；诊断导出
  采用原子 JSON 文件，只收集目标插件身份、健康数据、非路径包信息和最多 300 条过滤日志，
  独立测试覆盖 API Key、Bearer、密码、用户路径及跨插件日志隔离。
- 2026-08-22：`PluginLog` 统一输出 `[Plugin:<id>] [code=<稳定码>]`，HostServices logger
  与 Python Worker 故障路径接入；旧 `[Plugin]/[PyBridge]/[PyWorker]` 日志继续可过滤。
- 2026-08-22：`create` 原子生成可立即校验的 C++/Python 模板，`package` 复用 PF-09
  哈希、签名和敏感信息门禁，`doctor` 检查真实 Python 依赖或原生 PE/Qt/MSVC/CRT/IID。
- 2026-08-22：安装包与 `xuanhub_plugin_contract_probe` 复用同一 C++ Manifest、Schema、
  i18n 校验；CLI 在 Qt 构建存在时自动追加权威复核，无 Qt 的 Python 预检路径保持可用。
  原生 SDK 与 Python 契约中的六个命令由 CLI 单测验证，模板输出继续接受 Validator 回归。

### 风险与回滚

- CLI 不应复制一套解析逻辑；尽量复用库或共享 schema 文件。
- QML 静态检查不能替代真实宿主测试，输出需区分“静态通过”和“运行验证”。
- 性能采样默认低频关闭，避免观测本身影响状态栏。

### 完成定义

- [x] create/validate/test/doctor/package 最小闭环可用。
- [x] CI 覆盖全部内置插件。
- [x] 设置页健康和诊断导出可用。
- [x] 插件 SDK 文档中的命令都由自动化测试验证。

---

## PF-11：原生后端进程隔离

**优先级：** P2
**目标版本：** 1.0 前完成技术评估，不承诺立即全面迁移
**状态：** 技术评估完成，产品化暂缓（正式版保留受信任 DLL + Python 隔离分层）

### 目标

评估并实现可选的原生后端隔离模式，使不完全受信任或稳定性未知的 C++/Rust 等原生插件
不能因崩溃、ABI 冲突或死锁直接终止 XuanHub。

### 实施前问题

- C++ DLL 与宿主共享进程、Qt、CRT、事件循环和地址空间。
- `init/shutdown` 卡死无法通过宿主内超时安全终止。
- 原生扩展越界、ODR/ABI 冲突和未处理异常会直接崩溃宿主。
- 权限声明对进程内代码无法强制执行。

### 方案候选

#### 方案 A：隔离后端 + 宿主 QML

- 插件包仍提供 QML，由宿主加载。
- 原生后端运行在独立 `XuanHubPluginHost.exe`。
- 数据、调用、EventBus 和 HostServices 复用 Protocol V2。
- 与 Python 插件形成统一隔离模型。

优点：UI 性能与现状接近，复用最多。
缺点：宿主仍需信任插件 QML；复杂 Qt 类型必须转 JSON。

#### 方案 B：完整插件窗口进程

- 插件进程自行渲染窗口或纹理，宿主嵌入结果。

优点：隔离更完整。
缺点：DPI、输入、透明合成、无障碍和主题同步复杂，不适合近期实施。

#### 方案 C：继续仅信任进程内 DLL

- 原生 DLL 只允许内置或签名受信任来源。
- 第三方默认使用 Python/隔离协议。

优点：近期成本最低。
缺点：第三方高性能原生插件能力受限。

初步推荐先实施 A，同时保留 C 作为受信任高性能路径，不采用 B。

### 范围

- 独立原生 PluginHost 进程。
- JSON 安全类型的 values/calls/events/services。
- 启动超时、请求超时、崩溃重启和熔断。
- 架构与协议握手。
- 可选 Job Object 和用户级进程限制。

### 非目标

- 不支持把任意现有 `IBarPlugin/1.0` DLL 无修改搬入隔离进程。
- 不传递 QObject、QImage 指针或自定义 C++ 对象。
- 不承诺恶意插件级强安全沙箱，除非未来引入 AppContainer 并完成专门审计。

### 实施阶段

#### 阶段 A：技术原型

- [x] 用独立进程实现一个计数器插件。
- [x] 复用 Python Protocol V2 FrameCodec。
- [x] 测量启动、更新、调用和内存开销。
- [x] 验证进程崩溃不影响宿主。

#### 阶段 B：Native SDK

- [x] 定义与语言无关的 C ABI 或 JSON-RPC 适配层。
- [x] 提供 C++ 参考 SDK，后续可扩展 Rust。
- [x] 明确线程、生命周期和类型限制。

#### 阶段 C：服务与安全

- [ ] 接入 HostServices、EventBus 和权限。
- [x] 使用 Windows Job Object 确保宿主退出后子进程被回收。
- [x] 评估命名管道 ACL、进程身份和 PID 验证。

#### 阶段 D：产品决策

- [x] 与进程内 DLL 比较性能、开发体验和故障率。
- [x] 决定第三方默认模式以及受信任原生插件政策。
- [x] 若收益不足，保留实验能力而不强制迁移。

### 测试与验收

- 原生 Worker 崩溃、死锁和非法退出不终止宿主。
- 超时后可以终止并重启目标进程。
- 进程退出后无残留 Job、Socket 或插件状态。
- 性能满足状态栏常规刷新；高频场景有合并和背压。
- 不兼容架构或协议在执行插件代码前拒绝。

### 实施记录

- 2026-08-22：`experiments/native_worker/` 完成独立原生计数器 Worker，直接复用
  `PyBridgeProtocol` 的 Protocol V2 `FrameCodec`；匿名管道、随机令牌、身份先验握手和
  Kill-on-close Job Object 已通过自动化测试。
- 2026-08-22：Release 样本启动 32 ms，500 次串行 update 平均 0.043 ms，工作集约
  9.25 MiB；`abort()` 与永久等待故障均未终止宿主测试进程。结果和局限记录于
  `docs/native-worker-isolation-evaluation.md`。
- 2026-08-22：产品决策为暂不接入 0.x 正式加载链路。内置 C++ 继续受信任进程内运行，
  第三方默认 Python 隔离；HostServices/EventBus 权限代理和背压保留为未来产品化门槛。

### 风险与回滚

- 这是成本最高的方向，必须先做数据验证，不以“更安全”作为无量化理由全面重写。
- QML 仍在宿主加载，因此必须继续做路径和包信任验证。
- 若原型显示启动和内存成本过高，可维持“内置 C++ + 第三方隔离协议”的分层策略。

### 完成定义

- [x] 技术原型和性能报告完成。
- [x] 明确采用、限制采用或放弃的架构决策记录。
- [x] 若采用，至少一个真实插件完成迁移和故障注入测试（本轮决定不产品化采用，条件未触发；
  计数器参考后端已完成崩溃与死锁故障注入）。
- [x] 安全边界在用户与开发者文档中准确说明。

---

## 5. 跨方向依赖与实施顺序

已完成方向的依赖关系如下，供后续改动评估影响；这不是要求重新实施的待办顺序：

```text
PF-01 运行时健康与卸载安全
  └─ PF-02 增量生命周期
       └─ PF-03 SDK V2 与 Manifest
            ├─ PF-04 HostServices 与权限
            │    ├─ PF-05 EventBus 2.0
            │    └─ PF-07 UI 扩展
            ├─ PF-06 配置与密钥
            └─ PF-09 插件包与更新

PF-05 + PF-01
  └─ PF-08 Python Protocol V2

PF-03 + PF-04 + PF-05 + PF-08
  └─ PF-11 原生后端隔离

PF-10 开发工具贯穿全部方向
```

## 6. 里程碑归属与发布记录

下列 0.2.2/0.3.0/0.4.0 为原计划划分，相关 PF 方向已完成；实际交付以发布说明为准。

### 0.2.2：稳定性版本

- PF-01：Python 刷新周期、熔断、健康模型、EventBus 卸载作用域。
- PF-02：布局不重启、单插件配置重启、Python Worker 独立启停。
- PF-10：为以上能力增加基础测试和诊断显示。

该阶段以刷新、健康状态与单插件生命周期为重点，不引入破坏性 SDK 变化。

### 0.3.0：插件 SDK V2

- PF-03：Descriptor、Manifest、V1/V2 兼容和依赖预检。
- PF-04：HostServices 与 pluginContext。
- PF-05：EventBus 2.0 基础和 Python 接入。
- PF-06：配置版本、迁移、通用嵌套密钥。
- PF-10：SDK Validator 和 Python Test Harness。

### 0.4.0：生态与体验

- PF-07：标准 PopupHost、Action 和响应式布局。
- PF-08：主动推送、调用结果、依赖 doctor。
- PF-09：本地插件包、安装、签名和回滚。
- PF-10：create/validate/test/doctor/package 工具闭环。

### 0.4.x：体验与稳定性迭代

主题外壳、菜单动作、SDK V2 内置插件迁移、Token Usage、弹窗与多屏、FluentWinUI3、
原生模块驻留等改进见 [发布记录](README.md#发布记录)。

### 0.5.0：宿主更新与插件体验

GitHub 一键更新与回滚、朝暮太阳光照及黄金时刻、米家、插件拖拽、品牌图标与运行截图
已进入 [v0.5.0](releases/v0.5.0.md)。宿主更新契约见 [软件更新](app-update.md)。

### 1.0 前：尚未承诺的产品化方向

PF-11 原型与评估已完成，产品化暂缓。HostServices/EventBus 权限代理、有界队列、独立 Worker SDK、
真实插件迁移和包类型支持是重新评估的前置条件，见[原生隔离评估](native-worker-isolation-evaluation.md)。
长期 ABI 支持周期和第三方兼容政策的进一步承诺需要另行决策，不从“SDK V2 已完成”推导。

## 7. 全局验收门禁

以下是每次发布复用的检查模板；空框不是当前版本失败或未实现的证据。执行结果应写入对应发布记录，
明确构建提交、测试范围、真实设备项目和未覆盖项，不把历史通过结果当作本次重新通过：

- [ ] Release 构建通过。
- [ ] CTest 全部通过。
- [ ] Python Worker 和内置 Python 插件测试通过。
- [ ] 中文、英文和跟随系统语言运行时切换通过。
- [ ] appbar/taskbar、顶部/底部、100%/150%/200% DPI 验收通过。
- [ ] 配置损坏、插件缺失、Worker 崩溃和 DLL 加载失败不会拖垮其他插件。
- [ ] 插件路径、包内容和凭据扫描通过。
- [ ] 便携包安全门禁与 ZIP 独立检查通过。
- [ ] V1 插件兼容测试通过，或发布说明明确列出经批准的兼容性变化。
- [ ] 文档、示例和实际接口保持一致。

## 8. 后续维护优先项

以下为待安排的维护方向，不构成已批准的新版本范围或完成承诺：

1. 在下一正式版本发布时完成从 v0.5.0 基线到新版本的真实远端升级验收，核对回滚与用户数据保留。
2. 补齐 Windows Shell、Explorer 重启、appbar/taskbar、物理多屏与实际 DPI 切换矩阵，并记录逐项结果。
3. 按最新插件版本复测朝暮完整宿主资源预算；真实账号、米家设备、位置授权和休眠唤醒分别保留验收记录。
4. 维护公开契约、内置插件示例与 CLI 的一致性；新增第三方插件能力时再评估 SDK 和包格式扩展。
5. 原生隔离保持实验状态，只有产品化前置条件与收益评估充分时再启动正式接入。
