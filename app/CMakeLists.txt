# 玄枢主可执行 XuanHub.exe
qt_add_executable(XuanHub WIN32
    src/main.cpp

    # Windows Shell 从 PE 资源读取的多尺寸应用图标
    resources/xuanhub.rc

    src/BarWindow.h
    src/BarWindow.cpp

    src/AppBarWin32.h
    src/AppBarWin32.cpp

    src/FontDatabaseWarmer.h
    src/FontDatabaseWarmer.cpp

    src/WorkAreaGuard.h
    src/WorkAreaGuard.cpp

    src/TaskbarEmbed.h
    src/TaskbarEmbed.cpp

    src/ConfigService.h
    src/ConfigService.cpp

    src/JsonTranslator.h
    src/JsonTranslator.cpp

    src/LocaleManager.h
    src/LocaleManager.cpp

    src/SecretStore.h
    src/SecretStore.cpp

    src/ConfigSecretProcessor.h
    src/ConfigSecretProcessor.cpp

    src/ConfigHotReloader.h
    src/ConfigHotReloader.cpp

    src/PluginChangeSet.h
    src/PluginChangeSet.cpp

    src/SemanticVersion.h
    src/SemanticVersion.cpp
    src/PluginManifest.h
    src/PluginManifest.cpp
    src/PythonPluginManifest.h
    src/PythonPluginManifest.cpp
    src/PluginContractValidator.h
    src/PluginContractValidator.cpp
    src/PluginRuntime.h
    src/PluginRuntime.cpp
    src/PluginHostServices.h
    src/PluginHostServices.cpp
    src/PluginContextObject.h
    src/PluginContextObject.cpp
    src/PopupService.h
    src/PopupService.cpp
    src/PluginActionRegistry.h
    src/PluginActionRegistry.cpp
    src/ResponsiveLayoutEngine.h
    src/ResponsiveLayoutEngine.cpp
    src/PluginDependencyGraph.h
    src/PluginDependencyGraph.cpp
    src/PluginPackageValidator.h
    src/PluginPackageValidator.cpp
    src/PluginPackageStore.h
    src/PluginPackageStore.cpp
    src/PluginUpdateIndex.h
    src/PluginUpdateIndex.cpp
    src/PluginUpdateService.h
    src/PluginUpdateService.cpp
    src/AppUpdateService.h
    src/AppUpdateService.cpp
    src/AppUpdatePackage.h
    src/AppUpdatePackage.cpp
    src/PluginDiagnostics.h
    src/PluginDiagnostics.cpp

    src/AutoStart.h

    src/SettingsViewModel.h
    src/SettingsViewModel.cpp

    src/SettingsPluginModel.h
    src/SettingsPluginModel.cpp

    src/SettingsPluginSortModel.h
    src/SettingsPluginSortModel.cpp

    src/SettingsPluginProxy.h
    src/SettingsPluginProxy.cpp

    src/SettingsController.h
    src/SettingsController.cpp

    src/PluginManager.h
    src/PluginManager.cpp
    src/PluginReconciler.cpp
    src/PluginCatalog.cpp
    src/PluginCatalog.h
    src/PluginReconciler.h

    src/PluginFilterModel.h
    src/PluginFilterModel.cpp

    src/ThemeManager.h
    src/ThemeManager.cpp

    src/ThemeRegistry.h
    src/ThemeRegistry.cpp

    src/TrayIcon.h
    src/TrayIcon.cpp
    src/BrandIconRenderer.h
    src/BrandIconRenderer.cpp

    src/PluginListModel.h
    src/PluginListModel.cpp
)

qt_policy(SET QTP0001 NEW)  # QML 模块资源前缀 :/qt/qml/
qt_policy(SET QTP0004 NEW)  # 为含 .qml 的子目录自动生成 qmldir

# UiMetrics 是设计令牌 singleton：需标记 QT_QML_SINGLETON_TYPE，
# 让自动生成的 qmldir 以 singleton 注册（各 Ui*.qml 经 import XuanHub 引用）
set_source_files_properties(qml/UiMetrics.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(XuanHub
    URI XuanHub
    VERSION 1.0
    QML_FILES
        qml/main.qml
        qml/Bar.qml
        qml/StandardBarChrome.qml
        qml/PluginSlot.qml
        qml/PluginPopup.qml
        qml/SettingsWindow.qml
        qml/AppUpdateCard.qml
        qml/SettingsPluginList.qml
        qml/BrandIcon.qml
        qml/MenuIconSelector.qml
        # FluentWinUI3 控件封装与设置卡片（保留插件共用接口）
        qml/UiMetrics.qml
        qml/UiButton.qml
        qml/UiSwitch.qml
        qml/UiComboBox.qml
        qml/UiSpinBox.qml
        qml/UiTextField.qml
        qml/UiCard.qml
        qml/UiSettingRow.qml
    RESOURCES
        resources/default_config.json
        i18n/zh-CN.json
        i18n/en-US.json
        # 窗口使用完整品牌图标；托盘另用针对 16–24 px 简化的紧凑 X 图标
        resources/xuanhub-icon-256.png
        resources/xuanhub-tray-icon-64.png
)

target_link_libraries(XuanHub PRIVATE
    xuanhub_app_update_core
    Qt6::Quick
    Qt6::QuickControls2   # 设置窗口（M8）的表单控件
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test             # --uitest 调试钩子用 QTest 注入鼠标/键盘（devUiEvent）
    Qt6::CorePrivate      # QZipReader：锁定 Qt 6.9.3 的离线插件包读取边界
    barplugin            # 插件接口库
    shell32              # SHAppBarMessage
    user32               # SetWindowPos / 工作区
    gdi32
    crypt32              # Windows DPAPI（插件 API Key 密钥库）
    ole32                # 字体库预热线程的 CoInitializeEx
    bcrypt               # .xuanplugin ECDSA P-256 发布者签名校验
)

# 更新器只链接 Core；运行前连同 Core 和 CRT 复制到独立事务目录，避免锁住被替换的运行库。
add_library(xuanhub_app_update_core STATIC
    src/AppUpdateManifest.cpp src/AppUpdateManifest.h
    src/AppUpdateTransaction.cpp src/AppUpdateTransaction.h
    src/SemanticVersion.cpp src/SemanticVersion.h)
target_include_directories(xuanhub_app_update_core PUBLIC src)
target_link_libraries(xuanhub_app_update_core PUBLIC Qt6::Core)
target_compile_definitions(xuanhub_app_update_core PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
qt_add_executable(XuanHubUpdater WIN32 src/AppUpdaterMain.cpp)
target_link_libraries(XuanHubUpdater PRIVATE xuanhub_app_update_core Qt6::Core user32)
target_compile_definitions(XuanHubUpdater PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
set_target_properties(XuanHubUpdater PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${XUANHUB_BIN_DIR}")
add_dependencies(XuanHub XuanHubUpdater)

# 开发者 CLI 在 Qt 构建可用时调用这个轻量探针，确保 Manifest、设置 Schema
# 与 i18n 使用安装/运行链路中的同一份 C++ 校验代码；纯 Python 开发仍可离线预检。
add_executable(xuanhub_plugin_contract_probe
    src/PluginContractProbeMain.cpp
    src/PluginContractValidator.h
    src/PluginContractValidator.cpp
    src/PythonPluginManifest.h
    src/PythonPluginManifest.cpp
    src/PluginManifest.h
    src/PluginManifest.cpp
    src/SemanticVersion.h
    src/SemanticVersion.cpp
)
target_include_directories(xuanhub_plugin_contract_probe PRIVATE src)
target_link_libraries(xuanhub_plugin_contract_probe PRIVATE Qt6::Core barplugin)
target_compile_definitions(xuanhub_plugin_contract_probe PRIVATE
    XUANHUB_VERSION="${PROJECT_VERSION}")
set_target_properties(xuanhub_plugin_contract_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${XUANHUB_BIN_DIR}")
add_custom_command(TARGET xuanhub_plugin_contract_probe POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:barplugin>" "$<TARGET_FILE_DIR:xuanhub_plugin_contract_probe>"
    VERBATIM)

target_compile_definitions(XuanHub PRIVATE
    XUANHUB_VERSION="${PROJECT_VERSION}"
    QT_DISABLE_DEPRECATED_BEFORE=0x060000
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
)

set_target_properties(XuanHub PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${XUANHUB_BIN_DIR}"
)

# 构建后自动重部署：补齐 Qt 运行时 DLL 与 QML 插件（--qmldir 扫描 QML import，
# 缺它会漏 qml/QtQuick/*/插件 DLL —— M8 设置窗口曾因此打开空白）。
# 每次 XuanHub 重新链接后执行；手动部署说明见 AGENTS.md §8。
# 优先用 Qt6 自带的 windeployqt 导入目标（随 Qt 定位，天然无机器路径）；
# 目标不存在时退回 find_program（CMAKE_PREFIX_PATH 可能是列表，逐个拼 bin）
if(TARGET Qt6::windeployqt)
    set(WINDEPLOYQT_EXE "$<TARGET_FILE:Qt6::windeployqt>")
else()
    set(_windeployqt_hints "")
    foreach(_prefix IN LISTS CMAKE_PREFIX_PATH)
        list(APPEND _windeployqt_hints "${_prefix}/bin")
    endforeach()
    find_program(WINDEPLOYQT_EXE NAMES windeployqt HINTS ${_windeployqt_hints} NO_CACHE)
endif()
# 每次 XuanHub 重新链接都会执行，所以同时裁掉运行时用不到的大文件（Qt Quick 在 Windows 默认走 D3D11）：
#   --no-opengl-sw        软件 OpenGL 光栅器（19.7 MB）。只有桌面 OpenGL 路径才会加载它
#                         （QSG_RHI_BACKEND=opengl，或 QT_OPENGL=software）。
#   --no-system-dxc-compiler  DXC（dxcompiler.dll + dxil.dll，15.1 MB）只有 D3D12 后端
#                         运行时编译着色器才加载，由 Qt6Gui.dll 动态取用。
#   --no-translations     Qt 自带翻译不使用（打包脚本原本也会删除）。
# D3Dcompiler_47.dll 必须保留：D3D11 后端运行时编译 HLSL 着色器依赖它。
if(WINDEPLOYQT_EXE)
    add_custom_command(TARGET XuanHub POST_BUILD
        COMMAND "${WINDEPLOYQT_EXE}" "$<IF:$<CONFIG:Debug>,--debug,--release>"
                --no-opengl-sw
                --no-system-dxc-compiler
                --no-translations
                --qmldir "${CMAKE_SOURCE_DIR}/app/qml"
                --qmldir "${CMAKE_SOURCE_DIR}/plugins"
                --qmldir "${CMAKE_SOURCE_DIR}/plugins_py"
                "$<TARGET_FILE:XuanHub>"
        VERBATIM
    )
else()
    message(WARNING "windeployqt 未找到，dist 不会自动部署 Qt 依赖（请手动执行，见 AGENTS.md §8）")
endif()

# M9：部署 themes/ 主题包和许可证到运行时目录。
# 每次 XuanHub 链接后整树同步主题，并确保二进制分发满足 BSD-3-Clause 署名要求。
add_custom_command(TARGET XuanHub POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/themes"
        "${XUANHUB_BIN_DIR}/themes"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/LICENSE"
        "${XUANHUB_BIN_DIR}/LICENSE"
    VERBATIM
)
