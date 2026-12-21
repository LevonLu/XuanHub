// FontDatabaseWarmupTest.cpp — 字体库后台预热与 GUI 线程展开的结果一致性
#include "FontDatabaseWarmer.h"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

namespace {

// 与 Qt 回退解析同一种展开方式：逐族请求样式。返回每个字体族的样式与书写系统快照。
QByteArray fontDatabaseSnapshot() {
    QJsonObject families;
    const QStringList names = QFontDatabase::families();
    for (const QString& name : names) {
        QJsonArray styles;
        for (const QString& style : QFontDatabase::styles(name)) styles.append(style);
        QJsonArray systems;
        for (QFontDatabase::WritingSystem system : QFontDatabase::writingSystems(name))
            systems.append(int(system));
        families.insert(name, QJsonObject{{QStringLiteral("styles"), styles},
                                          {QStringLiteral("systems"), systems}});
    }
    return QJsonDocument(QJsonObject{{QStringLiteral("count"), names.size()},
                                     {QStringLiteral("families"), families}})
        .toJson(QJsonDocument::Compact);
}

// 用宿主界面字体渲染样本：中英文、CJK 标点和表情。表情与部分标点不在界面字体里，
// 会走字体回退，正好经过预热所展开的那批字体族。返回未预乘的 ARGB32 像素。
QByteArray renderTextSample() {
    QImage image(1100, 140, QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setPen(Qt::black);
    QFont font = QGuiApplication::font();
    font.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Microsoft YaHei UI")});
    font.setPointSize(12);
    painter.setFont(font);
    const QStringList lines = {
        QStringLiteral("玄枢 XuanHub 0.6.0 — 状态栏 Settings 设置 CPU 12% 内存 45%"),
        QStringLiteral("The quick brown fox jumps over the lazy dog 0123456789"),
        QStringLiteral("你好，世界！测试：标点「引号」……—— ± ≥ ⇧ →"),
        QStringLiteral("表情与符号 🙂 🎵 ✓ ● ◆ ▶"),
    };
    int y = 4;
    for (const QString& line : lines) {
        painter.drawText(QRectF(8, y, image.width() - 16, 32), Qt::AlignLeft | Qt::AlignVCenter,
                         line);
        y += 34;
    }
    painter.end();
    return QByteArray(reinterpret_cast<const char*>(image.constBits()), qsizetype(image.sizeInBytes()));
}

}

// 子进程入口：mode 为 warm（后台线程预热后再取快照）或 gui（GUI 线程直接展开）。
// 标准输出留空，避免与测试框架自身的输出混在一起。
int runSnapshotChild(const QString& mode, const QString& outputPath) {
    if (mode == QStringLiteral("warm")) {
        FontDatabaseWarmer warmer;
        warmer.start(QFontDatabase::families(), QGuiApplication::font().families());
        if (!warmer.wait(60000)) {
            QTextStream(stderr) << "font database warm-up did not finish in time\n";
            return 3;
        }
    }
    QFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly)) {
        QTextStream(stderr) << "cannot write " << outputPath << ": " << output.errorString() << '\n';
        return 2;
    }
    output.write(fontDatabaseSnapshot());
    QFile pixels(outputPath + QStringLiteral(".raw"));
    if (!pixels.open(QIODevice::WriteOnly)) {
        QTextStream(stderr) << "cannot write " << pixels.fileName() << ": "
                            << pixels.errorString() << '\n';
        return 2;
    }
    pixels.write(renderTextSample());
    return 0;
}

namespace {

struct Snapshot {
    QByteArray database;
    QByteArray pixels;
};

// 启动本测试程序自身按指定方式取一份字体库快照与文本渲染结果。失败原因写入 error。
bool launchSnapshotChild(const QString& mode, const QString& outputPath, Snapshot* snapshot,
                         QString* error) {
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove(QStringLiteral("XUANHUB_DISABLE_FONT_WARMUP"));
    QProcess child;
    child.setProcessEnvironment(environment);
    child.start(QCoreApplication::applicationFilePath(), {mode, outputPath});
    if (!child.waitForFinished(60000)) {
        *error = QStringLiteral("%1 child did not finish: %2").arg(mode, child.errorString());
        return false;
    }
    const QByteArray stdErr = child.readAllStandardError();
    if (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0) {
        *error = QStringLiteral("%1 child failed: exit code %2, stderr: %3")
                     .arg(mode).arg(child.exitCode()).arg(QString::fromLocal8Bit(stdErr));
        return false;
    }
    QFile database(outputPath);
    QFile pixels(outputPath + QStringLiteral(".raw"));
    if (!database.open(QIODevice::ReadOnly) || !pixels.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("%1 child snapshot unreadable: %2 / %3")
                     .arg(mode, database.errorString(), pixels.errorString());
        return false;
    }
    snapshot->database = database.readAll();
    snapshot->pixels = pixels.readAll();
    if (snapshot->database.isEmpty() || snapshot->pixels.isEmpty()) {
        *error = QStringLiteral("%1 child wrote an empty font database snapshot").arg(mode);
        return false;
    }
    return true;
}

} // namespace

class FontDatabaseWarmupTest final : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // 字体库展开是进程内一次性的，所以用两个子进程分别按两种方式展开，再比对快照与渲染结果。
    void warmupProducesSameDatabaseAsGuiThread() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString error;
        Snapshot gui;
        Snapshot warm;
        QVERIFY2(launchSnapshotChild(QStringLiteral("gui"),
                                     QDir(dir.path()).filePath(QStringLiteral("gui.json")), &gui, &error),
                 qPrintable(error));
        QVERIFY2(launchSnapshotChild(QStringLiteral("warm"),
                                     QDir(dir.path()).filePath(QStringLiteral("warm.json")), &warm, &error),
                 qPrintable(error));
        QVERIFY2(warm.database == gui.database,
                 "warmed font database differs from GUI-thread population");
        QVERIFY2(warm.pixels == gui.pixels,
                 "text rendered after warm-up differs from GUI-thread population");
    }

    void stopHandsRemainingFamiliesToGuiThread() {
        const QStringList families = QFontDatabase::families();
        QVERIFY(!families.isEmpty());
        {
            FontDatabaseWarmer warmer;
            warmer.start(families, QGuiApplication::font().families());
            warmer.stop();
            // stop() 只置标志：后台线程做完当前字体族必须自行退出
            QVERIFY(warmer.wait(30000));
        }
        QVERIFY2(!fontDatabaseSnapshot().isEmpty(),
                 "GUI thread cannot populate the font database after warm-up stop");
        QVERIFY2(!renderTextSample().isEmpty(),
                 "GUI thread cannot render text after warm-up stop");
    }
};

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.size() == 3
        && (arguments.at(1) == QStringLiteral("warm") || arguments.at(1) == QStringLiteral("gui"))) {
        return runSnapshotChild(arguments.at(1), arguments.at(2));
    }
    FontDatabaseWarmupTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "FontDatabaseWarmupTest.moc"
