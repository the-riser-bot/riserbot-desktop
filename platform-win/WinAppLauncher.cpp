// 以 Windows API 啟動應用程式（用途與限制見 WinAppLauncher.h）。失敗只回 false，不會拋例外。
//
//   exists(path)  ──> URI：登錄檔有 HKCR\<scheme> 且帶 "URL Protocol" 值
//                 ──> 含 / 或 \ 的路徑：檔案存在；單純名稱：在 PATH 裡找得到
//   open(path)    ──> ShellExecuteExW(verb "open")
//                      .exe：引數依 CommandLineToArgvW 的規則逐項加引號後組成命令列
//                      URI、.lnk：不帶引數
#include "WinAppLauncher.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shellapi.h>

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace {
// scheme://… 的 scheme；不是 URI 回空字串。（不依賴 agent-core，規則同 LauncherStore::isUri。）
QString uriScheme(const QString &path) {
    const int i = path.indexOf(QStringLiteral("://"));
    if (i < 2 || i > 32) return {};
    const QString scheme = path.left(i);
    for (const QChar c : scheme)
        if (!((c >= QLatin1Char('a') && c <= QLatin1Char('z')) || (c >= QLatin1Char('0') && c <= QLatin1Char('9')) ||
              c == QLatin1Char('+') || c == QLatin1Char('.') || c == QLatin1Char('-')))
            return {};
    return scheme;
}

// 一個引數加上引號，讓 CommandLineToArgvW 能還原成原樣：反斜線只有在引號前面才需要加倍。
QString quoteArg(const QString &arg) {
    if (!arg.isEmpty() && !arg.contains(QLatin1Char(' ')) && !arg.contains(QLatin1Char('\t')) && !arg.contains(QLatin1Char('"')))
        return arg;
    QString out = QStringLiteral("\"");
    int backslashes = 0;
    for (const QChar c : arg) {
        if (c == QLatin1Char('\\')) {
            ++backslashes;
        } else if (c == QLatin1Char('"')) {
            out += QString(backslashes * 2 + 1, QLatin1Char('\\')) + QLatin1Char('"');
            backslashes = 0;
        } else {
            out += QString(backslashes, QLatin1Char('\\')) + c;
            backslashes = 0;
        }
    }
    out += QString(backslashes * 2, QLatin1Char('\\')) + QLatin1Char('"');
    return out;
}
}  // namespace

bool WinAppLauncher::exists(const QString &path) {
    const QString scheme = uriScheme(path);
    if (!scheme.isEmpty()) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CLASSES_ROOT, reinterpret_cast<LPCWSTR>(scheme.utf16()), 0, KEY_READ, &key) != ERROR_SUCCESS)
            return false;
        const bool isProtocol = RegQueryValueExW(key, L"URL Protocol", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
        RegCloseKey(key);
        return isProtocol;
    }
    if (path.contains(QLatin1Char('/')) || path.contains(QLatin1Char('\\'))) return QFileInfo::exists(path);
    return !QStandardPaths::findExecutable(path).isEmpty();
}

bool WinAppLauncher::open(const QString &path, const QStringList &args) {
    const bool isUri = !uriScheme(path).isEmpty();
    const bool isExe = !isUri && !path.endsWith(QStringLiteral(".lnk"), Qt::CaseInsensitive);
    const QString file = isUri ? path : QDir::toNativeSeparators(path);

    QString params;
    if (isExe) {
        QStringList quoted;
        for (const QString &a : args) quoted << quoteArg(a);
        params = quoted.join(QLatin1Char(' '));
    }
    // 絕對路徑的程式把工作資料夾設在它自己的資料夾，和從檔案總管雙擊一致
    QString dir;
    if (isExe && QFileInfo(path).isAbsolute()) dir = QDir::toNativeSeparators(QFileInfo(path).absolutePath());

    SHELLEXECUTEINFOW info = {};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"open";
    info.lpFile = reinterpret_cast<LPCWSTR>(file.utf16());
    info.lpParameters = params.isEmpty() ? nullptr : reinterpret_cast<LPCWSTR>(params.utf16());
    info.lpDirectory = dir.isEmpty() ? nullptr : reinterpret_cast<LPCWSTR>(dir.utf16());
    info.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&info) != FALSE;
}
