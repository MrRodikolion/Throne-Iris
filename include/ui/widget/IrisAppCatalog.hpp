#pragma once

#include <QDirIterator>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#include <utility>

namespace IrisAppCatalog {
    struct App {
        QString name;
        QString executable;
    };

    inline QString pathKey(QString path) {
        path = QDir::cleanPath(QDir::fromNativeSeparators(path.trimmed()));
#ifdef Q_OS_WIN
        path = path.toCaseFolded();
#endif
        return path;
    }

    inline bool matches(const App &app, const QString &query) {
        static const QRegularExpression space(QStringLiteral("\\s+"));
        const QString searchable = app.name + QLatin1Char(' ') + app.executable;
        for (const auto &word : query.split(space, Qt::SkipEmptyParts))
            if (!searchable.contains(word, Qt::CaseInsensitive)) return false;
        return true;
    }

    // Only desktop entries/shortcuts with a concrete local executable. Never launch the entries.
    inline QList<App> scan() {
        QList<App> apps;
        QSet<QString> seen;
        const auto add = [&](const QString &name, QString path) {
            if (name.isEmpty() || path.isEmpty() || path.startsWith("//") || path.startsWith("\\\\")
                || !QDir::isAbsolutePath(path)) return;
            const QFileInfo exe(path);
            if (!exe.isFile() || !exe.isExecutable()) return;
#ifdef Q_OS_WIN
            if (exe.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) != 0) return;
            static const QStringList launchers{QStringLiteral("cmd.exe"), QStringLiteral("powershell.exe"),
                QStringLiteral("rundll32.exe"), QStringLiteral("explorer.exe"), QStringLiteral("update.exe")};
            if (launchers.contains(exe.fileName(), Qt::CaseInsensitive)) return;
#endif
            path = QDir::toNativeSeparators(exe.absoluteFilePath());
            const auto key = pathKey(path);
            if (seen.contains(key)) return;
            seen.insert(key);
            apps.append({name, path});
        };
        auto roots = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
#ifdef Q_OS_WIN
        const auto programData = qEnvironmentVariable("ProgramData");
        if (!programData.isEmpty())
            roots.append(QDir(programData).filePath(QStringLiteral("Microsoft/Windows/Start Menu/Programs")));
        const auto desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        if (!desktop.isEmpty()) roots.append(desktop);
        roots.removeDuplicates();
        for (const auto &root : std::as_const(roots)) {
            QDirIterator it(root, {QStringLiteral("*.lnk")}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QFileInfo entry(it.next());
                add(entry.completeBaseName(), entry.symLinkTarget());
            }
        }
#else
        for (const auto &root : std::as_const(roots)) {
            QDirIterator it(root, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QSettings file(it.next(), QSettings::IniFormat);
                const auto prefix = QStringLiteral("Desktop Entry/");
                if (file.value(prefix + "Hidden").toBool() || file.value(prefix + "NoDisplay").toBool() ||
                    file.value(prefix + "Type").toString() != QStringLiteral("Application")) continue;
                const auto words = QProcess::splitCommand(file.value(prefix + "Exec").toString());
                if (words.isEmpty() || words.first() == QStringLiteral("env")) continue;
                const auto path = QStandardPaths::findExecutable(words.first());
                add(file.value(prefix + "Name").toString(), path);
            }
        }
#endif
        std::sort(apps.begin(), apps.end(), [](const App &a, const App &b) {
            const auto order = QString::localeAwareCompare(a.name, b.name);
            return order == 0 ? a.executable < b.executable : order < 0;
        });
        return apps;
    }
}
