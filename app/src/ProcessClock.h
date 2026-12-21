// ProcessClock.h — 自进程创建起经过的毫秒数，供启动分段日志统一计时
#pragma once

#include <windows.h>

#include <QtGlobal>

// 以进程创建时刻为起点（main 之前还有加载器与静态初始化）。各阶段数值是累计值：
// 启动完成后与外部测量或上一版本逐段对比，即可定位变慢发生在哪一段。
inline qint64 processElapsedMs() {
    FILETIME creation = {}, exitTime = {}, kernel = {}, user = {};
    FILETIME now = {};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exitTime, &kernel, &user)) return -1;
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER started = {creation.dwLowDateTime, creation.dwHighDateTime};
    ULARGE_INTEGER current = {now.dwLowDateTime, now.dwHighDateTime};
    return static_cast<qint64>((current.QuadPart - started.QuadPart) / 10000);
}
