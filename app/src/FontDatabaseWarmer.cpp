// FontDatabaseWarmer.cpp — 后台线程逐族展开 Qt 字体库
#include "FontDatabaseWarmer.h"

#include <objbase.h>

#include <QDebug>
#include <QFontDatabase>

#include "ProcessClock.h"

FontDatabaseWarmer::~FontDatabaseWarmer() {
    // 必须先于 QApplication 析构（main 中声明在其后）：字体库随 QApplication 清理，
    // 后台线程不能在字体库销毁后继续访问它。
    m_stop.storeRelease(1);
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }
}

void FontDatabaseWarmer::start(QStringList families, const QStringList& prioritized) {
    if (m_thread || families.isEmpty()) return;
    // 排障开关：怀疑预热影响字体时设 XUANHUB_DISABLE_FONT_WARMUP=1，恢复全部在 GUI 线程展开
    if (qEnvironmentVariableIsSet("XUANHUB_DISABLE_FONT_WARMUP")) return;

    // 界面字体排最前：GUI 线程最先请求的就是它们，提前就绪可少等一次
    QStringList ordered;
    for (const QString& name : prioritized) {
        const int index = families.indexOf(name, 0, Qt::CaseInsensitive);
        if (index >= 0) ordered.append(families.takeAt(index));
    }
    ordered += families;
    m_thread = QThread::create([this, ordered] { run(ordered); });
    m_thread->start();
}

void FontDatabaseWarmer::stop() {
    m_stop.storeRelease(1);
}

bool FontDatabaseWarmer::wait(unsigned long msecs) {
    return !m_thread || m_thread->wait(msecs);
}

void FontDatabaseWarmer::run(const QStringList& families) {
    // DirectWrite 对象出自共享工厂，不绑定线程；仍按 COM 约定初始化本线程，
    // 避免系统内部创建对象时因未初始化而失败（失败会让该字体族缺样式）。
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED | COINIT_DISABLE_OLE1DDE);
    const qint64 startedMs = processElapsedMs();
    int withStyles = 0;
    for (const QString& family : families) {
        if (m_stop.loadAcquire()) break;
        // styles() 持字体库互斥锁，并在需要时展开该字体族。GUI 线程同时请求字体库时
        // 在此串行，最多等待一族展开完。
        if (!QFontDatabase::styles(family).isEmpty()) ++withStyles;
    }
    const bool stopped = m_stop.loadAcquire() != 0;
    const qint64 finishedMs = processElapsedMs();
    if (SUCCEEDED(com)) CoUninitialize();
    if (!stopped) {
        qInfo().noquote() << QStringLiteral(
            "[Startup] font database warmed: %1 of %2 families in %3 ms (finished at %4 ms)")
            .arg(withStyles).arg(families.size()).arg(finishedMs - startedMs).arg(finishedMs);
    }
}
