// PythonRuntimeProbe.h — 检查 Windows Python 运行时目录的文件地标
#pragma once

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace xuanhub::pybridge {

inline QString runtimeExecutableAt(const QString& home) {
    if (home.isEmpty()) return {};
    const QDir directory(home);
    const QRegularExpression pattern(QStringLiteral(R"(^python3(\d+)\.dll$)"),
                                     QRegularExpression::CaseInsensitiveOption);
    int minor = -1;
    for (const QString& file : directory.entryList({QStringLiteral("python3*.dll")}, QDir::Files)) {
        const auto match = pattern.match(file);
        if (match.hasMatch()) {
            minor = match.captured(1).toInt();
            break;
        }
    }
    if (minor < 12) return {};

    // CPython 只按自己的小版本寻找标准库 ZIP，其他版本的残留不能充当地标。
    const QString archiveName = QStringLiteral("python3%1.zip").arg(minor);
    if (!QFileInfo(directory.filePath(QStringLiteral("Lib/os.py"))).isFile()
        && !QFileInfo(directory.filePath(archiveName)).isFile()) return {};

    for (const QString& name : {QStringLiteral("python.exe"), QStringLiteral("python3.exe")}) {
        const QString candidate = directory.absoluteFilePath(name);
        if (QFileInfo(candidate).isFile()) return candidate;
    }
    return {};
}

} // namespace xuanhub::pybridge
