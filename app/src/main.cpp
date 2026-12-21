// main.cpp — 玄枢 / XuanHub 入口
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QIcon>
#include <QTextStream>
#include <QDateTime>
#include <QFontDatabase>
#include <QLockFile>
#include <QAbstractNativeEventFilter>
#include <QAbstractEventDispatcher>
#include <QPointer>
#include <QQuickStyle>
#include <QStyleHints>
#include <QTimer>
#include <QMutex>
#include <QMutexLocker>

#include <windows.h>

#include "BarWindow.h"
#include "ConfigHotReloader.h"
#include "ConfigService.h"
#include "FontDatabaseWarmer.h"
#include "PluginManager.h"
#include "PluginActionRegistry.h"
#include "PluginListModel.h"
#include "SettingsController.h"
#include "AppUpdateService.h"
#include "ThemeManager.h"
#include "ThemeRegistry.h"
#include "TrayIcon.h"
#include "LocaleManager.h"
#include "ProcessClock.h"
#include "barplugin/EventBus.h"

// ── 日志系统 ──────────────────────────────────────────────
static QFile g_logFile;
static QMutex g_logMutex;

static void logToFile(QtMsgType type, const QMessageLogContext&, const QString& msg) {
    // Qt 日志可能来自 SysInfo worker 或 Python 后台回调；同一 QFile 不能无锁并发
    // 写入，否则行内容会交错且 QTextStream 状态不可靠。
    QMutexLocker locker(&g_logMutex);
    if (g_logFile.isOpen()) {
        QTextStream s(&g_logFile);
        const QString now = QDateTime::currentDateTime()
                                .toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
        const char* level = "D";
        switch (type) {
            case QtDebugMsg:    level = "D"; break;
            case QtInfoMsg:     level = "I"; break;
            case QtWarningMsg:  level = "W"; break;
            case QtCriticalMsg: level = "C"; break;
            case QtFatalMsg:    level = "F"; break;
        }
        s << "[" << now << "] [" << level << "] " << msg << "\n";
        s.flush();
    }
    OutputDebugStringW(reinterpret_cast<const wchar_t*>(msg.utf16()));
}

// ── TaskbarCreated 守卫 ──────────────────────────────────
class TaskbarMonitor : public QAbstractNativeEventFilter {
public:
    explicit TaskbarMonitor(QPointer<TrayIcon> tray, QPointer<BarWindow> window)
        : m_tray(tray), m_window(window) {}
    bool nativeEventFilter(const QByteArray&, void* msg, qintptr*) override {
        static const UINT s_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
        auto* m = static_cast<MSG*>(msg);
        if (m->message == s_taskbarCreated) {
            // TaskbarCreated 是广播：进程内每个顶层窗口（bar、设置窗口、插件
            // 弹窗）都会收到一份，不去重一次 explorer 重启会触发 N 次完整重建；
            // 且在消息分发栈内同步 destroy/create 平台窗口属重入。
            // 合并到事件循环里只执行一次。
            if (m_pending) return true;
            m_pending = true;
            QTimer::singleShot(0, qApp, [this] {
                m_pending = false;
                // explorer 重启：托盘图标丢失需重建；taskbar 模式下我们的子窗口
                // 随任务栏销毁，需重建平台窗口重新嵌入（非 taskbar 模式内部忽略）
                if (m_tray) m_tray->recreate();
                if (m_window) m_window->recreateForTaskbar();
            });
            return true;
        }
        return false;
    }
private:
    bool m_pending = false;
    QPointer<TrayIcon> m_tray;
    QPointer<BarWindow> m_window;
};

// ── 启动耗时 ──────────────────────────────────────────────
// 统一时钟见 ProcessClock.h

// ── main ──────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    const qint64 startupEntryMs = processElapsedMs();
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    // QSystemTrayIcon 需要 QApplication（QGuiApplication 无 Widgets 支持）
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("XuanHub"));
    app.setOrganizationName(QStringLiteral("XuanHub"));
    // 唯一版本源来自根 CMake project(VERSION)，QML 通过 Qt.application.version 读取。
    app.setApplicationVersion(QStringLiteral(XUANHUB_VERSION));
    // Windows Shell 使用 PE 内嵌 .ico；Qt 顶层窗口使用同源 PNG，保证设置窗口、
    // 任务栏预览和运行时窗口拥有一致的品牌标识。
    app.setWindowIcon(QIcon(QStringLiteral(
        ":/qt/qml/XuanHub/resources/xuanhub-icon-256.png")));
    // BarWindow 是 Qt::Tool，lastWindowClosed 机制会把它排除在"可见顶层窗口"之外，
    // 于是设置窗口（唯一普通顶层窗口）被 close 隐藏后 Qt 误判"已无窗口"→ 默认退出整个进程。
    // 玄枢的生命周期由托盘 "退出" 显式控制，关闭这条隐式退出路径。
    app.setQuitOnLastWindowClosed(false);

    // 进程级样式必须先于所有 QML 引擎；未实现的控件由 Qt 的 Fusion 样式回退。
    QQuickStyle::setStyle(QStringLiteral("FluentWinUI3"));
    // 显式提供中文回退，避免 Segoe UI 缺少汉字时退到衬线字体。
    QFont uiFont;
    uiFont.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Microsoft YaHei UI")});
    uiFont.setPointSize(10);
    app.setFont(uiFont);
    const qint64 startupAppMs = processElapsedMs();

    // 字体库预热：声明在 app 之后，析构先于 app（线程会先被停下并 join）。
    // 越早启动，越能与后面的插件加载、QML 加载重叠。
    FontDatabaseWarmer fontWarmer;
    fontWarmer.start(QFontDatabase::families(), uiFont.families());

    const QString exeDir = QCoreApplication::applicationDirPath();
    if (AppUpdateService::handlePendingUpdate(exeDir)) return 0;

    // 便携标记：exeDir 下存在 portable 文件时，强制所有运行时数据（配置、日志、锁）
    // 留在 exeDir；独立更新器的临时事务使用 %TEMP%，不迁移这些持久数据。
    const bool isPortable = QFile::exists(QDir(exeDir).absoluteFilePath(QStringLiteral("portable")));

    // 配置目录：便携模式用 exeDir；常规模式用 %APPDATA%/XuanHub，不可用时退回 exeDir
    QString configDir;
    if (isPortable) {
        configDir = exeDir;
    } else {
        const QString appData = qEnvironmentVariable("APPDATA");
        if (!appData.isEmpty())
            configDir = QDir(appData).absoluteFilePath(QStringLiteral("XuanHub"));
        if (configDir.isEmpty() || !QDir().mkpath(configDir))
            configDir = exeDir;
    }

    // 单实例守卫：必须在日志初始化之前——
    // 失败实例不能以 Truncate 方式截断正在运行实例的日志
    QLockFile instLock(QDir(configDir).absoluteFilePath(QStringLiteral("XuanHub.lock")));
    if (!instLock.tryLock(100)) {
        OutputDebugStringW(L"[XuanHub] another instance is already running, exit\n");
        return 0;
    }

    // 日志写到可写的配置目录（exeDir 在 Program Files 安装场景下不可写）
    g_logFile.setFileName(QDir(configDir).absoluteFilePath(QStringLiteral("xuanhub.log")));
    g_logFile.open(QIODevice::WriteOnly | QIODevice::Truncate);
    qInstallMessageHandler(logToFile);

    qDebug() << "=== XuanHub start ===" << "configDir =" << configDir;

    // 栈顺序保证析构安全（构造顺序 = 声明顺序，析构逆序）
    xuanhub::EventBus bus;
    ConfigService config;
    config.load(exeDir, configDir);

    // 翻译器必须先于托盘、插件和任何 QML 引擎安装，首次创建即使用正确语言。
    LocaleManager locale(&bus, exeDir);
    locale.setRequestedLanguage(config.language());
    QObject::connect(&config, &ConfigService::languageChanged, &locale,
                     [&config, &locale] { locale.setRequestedLanguage(config.language()); });

    // 主题包注册表：扫描 themes/*/theme.json，解析校验后缓存所有已安装主题包
    ThemeRegistry registry;
    registry.reload(QDir(exeDir).absoluteFilePath(QStringLiteral("themes")));

    ThemeManager theme(&bus, &registry, config.themeId(), config.theme());

    // Fluent 的图形资源按 colorScheme 选择，只有 palette 会导致深浅背景混用。
    // 跟随已应用主题而非设置草稿，保持“应用/保存后生效”的现有契约。
    const auto syncColorScheme = [&theme] {
        QGuiApplication::styleHints()->setColorScheme(
            theme.mode() == QStringLiteral("light") ? Qt::ColorScheme::Light
                                                     : Qt::ColorScheme::Dark);
    };
    syncColorScheme();
    QObject::connect(&theme, &ThemeManager::themeChanged, &app, syncColorScheme);

    // 托盘（先于插件加载创建：插件加载期间可能经 EventBus "app.notify"
    // 请求气泡提示——如 pybridge 未检测到 Python 环境，订阅必须先于发布）
    TrayIcon tray(&theme, &bus, &config, &locale);
    tray.show();

    PluginManager::HostEnvironment pluginHostEnvironment;
    pluginHostEnvironment.activeLocale = [&locale] { return locale.activeLocale(); };
    pluginHostEnvironment.currentPalette = [&theme] { return theme.colors(); };
    pluginHostEnvironment.localeNotifier = &locale;
    pluginHostEnvironment.themeNotifier = &theme;
    PluginManager pm(&bus, configDir, std::move(pluginHostEnvironment));
    pm.loadFrom(QDir(exeDir).absoluteFilePath(QStringLiteral("plugins")),
                config.pluginEntries());
    const qint64 startupPluginsMs = processElapsedMs();
    // 下面创建 QML 视图，GUI 线程即将首次使用字体库：先让预热线程退出，避免争抢字体库互斥锁
    fontWarmer.stop();
    PluginActionRegistry pluginActions(&pm, &locale);
    tray.setPluginActions(&pluginActions);

    PluginListModel model;
    model.setPlugins(pm.loaded());
    model.setLoadErrors(pm.loadErrors());

    BarWindow window(&config, &model, &theme, &locale, &pluginActions);
    window.create();
    window.setupBar();
    window.show();
    const qint64 startupShownMs = processElapsedMs();
    // 首帧真正上屏后才输出；各数值均为自进程创建起的累计毫秒数。
    QObject::connect(&window, &QQuickWindow::frameSwapped, &window,
        [startupEntryMs, startupAppMs, startupPluginsMs, startupShownMs] {
            qInfo().noquote() << QStringLiteral(
                "[Startup] first frame at %1 ms (main %2, qApp %3, plugins %4, shown %5)")
                .arg(processElapsedMs()).arg(startupEntryMs).arg(startupAppMs)
                .arg(startupPluginsMs).arg(startupShownMs);
        }, static_cast<Qt::ConnectionType>(Qt::SingleShotConnection));

    // 配置热重载（M7）：文件监听自动触发（plugins 段未变则跳过插件重载），
    // 托盘 "重新加载配置" 手动触发走 forceReload（全量重建实例，同路径 DLL 更新须重启）
    ConfigHotReloader reloader(&config, &theme, &registry, &pm, &model, &window,
                               &locale, exeDir, configDir);
    QObject::connect(&tray, &TrayIcon::reloadRequested,
                     &reloader, &ConfigHotReloader::forceReload);

    // 设置窗口（M8）：托盘按需打开；关闭释放视图，后台任务状态由控制器保留。
    AppUpdateService appUpdater(exeDir, configDir);
    SettingsController settingsCtl(&config, &theme, &registry, &locale, exeDir,
                                   &model, &pm, &pluginActions, &appUpdater);
    QObject::connect(&tray, &TrayIcon::softwareUpdateRequested,
                     &settingsCtl, &SettingsController::openUpdates);
    QObject::connect(&appUpdater, &AppUpdateService::updateAvailable,
                     &tray, &TrayIcon::showUpdateNotification);
    appUpdater.scheduleAutomaticCheck();
    QTimer::singleShot(3000, &app, [&window, exeDir] {
        if (window.status() == QQuickView::Ready && window.isVisible())
            AppUpdateService::reportReady(exeDir);
    });
    QObject::connect(&tray, &TrayIcon::settingsRequested,
                     &settingsCtl, &SettingsController::open);
    bus.subscribe(QStringLiteral("app.settings.open"), &settingsCtl,
                  "openForPlugin(QVariantMap)");

    // 调试入口：--settings 启动即打开设置窗口（开发/验收用，免去托盘点击）
    if (QCoreApplication::arguments().contains(QStringLiteral("--settings")))
        settingsCtl.open();

    // 栈对象而非堆分配：进程退出时随 main 栈帧析构，避免泄漏；
    // exec() 返回后必须先从事件分发器摘除过滤器（分发器是进程级单例，
    // 不摘除则后续静态析构期的事件分发会回调到已销毁的栈对象）
    TaskbarMonitor monitor(&tray, &window);
    QAbstractEventDispatcher::instance()->installNativeEventFilter(&monitor);

    const int code = app.exec();

    QAbstractEventDispatcher::instance()->removeNativeEventFilter(&monitor);

    qDebug() << "=== XuanHub exit code=" << code;
    // 日志收尾：g_logFile 是 static，其析构发生在 main 返回之后——
    // 不先摘除 message handler，此后静态对象析构里打的日志会访问
    // 已析构的 g_logFile（UB）
    qInstallMessageHandler(nullptr);
    g_logFile.close();
    return code;
}
