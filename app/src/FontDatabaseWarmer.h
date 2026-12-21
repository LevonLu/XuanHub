// FontDatabaseWarmer.h — 启动期在后台线程预热 Qt 字体库
#pragma once

#include <climits>

#include <QAtomicInt>
#include <QStringList>
#include <QThread>

// Qt 在首次文字排版解析回退字体时，会把系统里每一个字体族完整展开
// （QPlatformFontDatabase::fallbacksForFamily 对全部族调用 ensurePopulated）。
// 装了几百个字体的机器上，这段 DirectWrite 工作在 GUI 线程上同步耗时数百毫秒，
// 且 QML 缓存对它无效。
// QFontDatabase 的全部静态函数按 Qt 文档是线程安全的（内部持字体库互斥锁），因此把
// "逐族展开"挪到后台线程，与插件加载并行。展开的是同一批数据，文字渲染结果不变，
// 只是挪出了 GUI 线程的关键路径。
// 字体库互斥锁不保证先来先得：后台线程逐族连续加锁时，GUI 线程可能一直抢不到，
// 反而等到预热结束。所以 GUI 线程在首次使用字体库之前必须调用 stop()。
class FontDatabaseWarmer {
public:
    FontDatabaseWarmer() = default;
    ~FontDatabaseWarmer();
    FontDatabaseWarmer(const FontDatabaseWarmer&) = delete;
    FontDatabaseWarmer& operator=(const FontDatabaseWarmer&) = delete;

    // 必须在 GUI 线程调用，且晚于 QApplication 构造。
    // families：QFontDatabase::families() 的结果；prioritized：界面最先用到的字体族，排在最前展开。
    void start(QStringList families, const QStringList& prioritized);

    // GUI 线程首次使用字体库（创建 QML 视图）之前调用：后台线程做完当前字体族即退出，
    // 剩余字体族由 GUI 线程按原逻辑展开。只置标志、不等待；线程在析构时 join。
    void stop();

    // 等待后台线程结束（不请求它停止）；未启动线程时立即返回 true。
    bool wait(unsigned long msecs = ULONG_MAX);

private:
    void run(const QStringList& families);

    QAtomicInt m_stop{0};
    QThread* m_thread = nullptr;
};
