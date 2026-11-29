#include "core/AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>

#ifdef Q_OS_WIN
#include <QSettings>
#endif

namespace Aurora {

QString &AutoStart::errorSlot()
{
    static QString error;
    return error;
}

QString AutoStart::lastError()
{
    return errorSlot();
}

QString AutoStart::registryValueName()
{
    return QStringLiteral("ImmichDesktop");
}

QString AutoStart::launchCommand()
{
#ifndef Q_OS_WIN
    // Prefer the stable snap/flatpak launcher over the revision-specific binary path.
    const QString snapName = qEnvironmentVariable("SNAP_NAME");
    if (!snapName.isEmpty())
        return QStringLiteral("/snap/bin/%1 --autostart").arg(snapName);
    const QString flatpakId = qEnvironmentVariable("FLATPAK_ID");
    if (!flatpakId.isEmpty())
        return QStringLiteral("flatpak run %1 --autostart").arg(flatpakId);
    QString exe = QCoreApplication::applicationFilePath();
    exe.replace(u'\\', QStringLiteral("\\\\"));
    exe.replace(u'"', QStringLiteral("\\\""));
    return QStringLiteral("\"%1\" --autostart").arg(exe);
#else
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    return QStringLiteral("\"%1\" --autostart").arg(exe);
#endif
}

QString AutoStart::desktopFilePath()
{
    const QString config = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return QDir(config).filePath(QStringLiteral("autostart/immich-desktop.desktop"));
}

bool AutoStart::isSupported()
{
#if defined(Q_OS_WIN) || defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
    return true;
#else
    return false;
#endif
}

bool AutoStart::isEnabled()
{
    errorSlot().clear();
#ifdef Q_OS_WIN
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\"
                                 "CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    return run.contains(registryValueName());
#elif defined(Q_OS_LINUX)
    QFile file(desktopFilePath());
    if (!file.exists())
        return false;
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    const QString contents = QString::fromUtf8(file.readAll());
    return !contents.contains(QStringLiteral("Hidden=true"), Qt::CaseInsensitive) &&
           !contents.contains(QStringLiteral("X-GNOME-Autostart-enabled=false"),
                              Qt::CaseInsensitive);
#elif defined(Q_OS_MACOS)
    return QFile::exists(launchAgentPath());
#else
    return false;
#endif
}

bool AutoStart::setEnabled(bool enabled)
{
    errorSlot().clear();
    if (!isSupported()) {
        errorSlot() = QCoreApplication::translate("AutoStart",
                                                  "Autostart is not supported on this platform.");
        return false;
    }

#ifdef Q_OS_WIN
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\"
                                 "CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    if (enabled) {
        run.setValue(registryValueName(), launchCommand());
    } else {
        run.remove(registryValueName());
    }
    run.sync();
    if (run.status() != QSettings::NoError) {
        errorSlot() = QCoreApplication::translate("AutoStart",
                                                  "Could not update Windows startup settings.");
        return false;
    }
    return true;
#elif defined(Q_OS_LINUX)
    const QString path = desktopFilePath();
    if (!enabled) {
        if (QFile::exists(path) && !QFile::remove(path)) {
            errorSlot() = QCoreApplication::translate("AutoStart",
                                                      "Could not remove autostart entry.");
            return false;
        }
        return true;
    }

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        errorSlot() = QCoreApplication::translate("AutoStart",
                                                  "Could not create autostart entry.");
        return false;
    }

    const QString exePath = launchCommand();

    QTextStream out(&file);
    out << QStringLiteral("[Desktop Entry]\n");
    out << QStringLiteral("Type=Application\n");
    out << QStringLiteral("Version=1.0\n");
    out << QStringLiteral("Name=immich desktop\n");
    out << QStringLiteral("Comment=Immich desktop client\n");
    out << QStringLiteral("Exec=%1\n").arg(exePath);
    out << QStringLiteral("Icon=immich-desktop\n");
    out << QStringLiteral("Terminal=false\n");
    out << QStringLiteral("Categories=Graphics;Photography;\n");
    out << QStringLiteral("X-GNOME-Autostart-enabled=true\n");
    out << QStringLiteral("Hidden=false\n");
    file.close();
    return true;
#elif defined(Q_OS_MACOS)
    const QString path = launchAgentPath();
    if (!enabled) {
        if (QFile::exists(path) && !QFile::remove(path)) {
            errorSlot() = QCoreApplication::translate("AutoStart",
                                                      "Could not remove autostart entry.");
            return false;
        }
        return true;
    }

    // Launch through LaunchServices when running from an .app so the Dock treats it normally.
    QStringList arguments;
    const QString exe = QCoreApplication::applicationFilePath();
    const int bundleEnd = exe.indexOf(QStringLiteral(".app/Contents/MacOS/"));
    if (bundleEnd > 0)
        arguments << QStringLiteral("/usr/bin/open") << QStringLiteral("-a")
                  << exe.left(bundleEnd + 4) << QStringLiteral("--args");
    else
        arguments << exe;
    arguments << QStringLiteral("--autostart");

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        errorSlot() = QCoreApplication::translate("AutoStart",
                                                  "Could not create autostart entry.");
        return false;
    }
    QTextStream out(&file);
    out << QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                          "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                          "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                          "<plist version=\"1.0\">\n<dict>\n"
                          "    <key>Label</key>\n    <string>%1</string>\n"
                          "    <key>ProgramArguments</key>\n    <array>\n")
               .arg(launchAgentLabel());
    for (const QString &argument : arguments)
        out << QStringLiteral("        <string>%1</string>\n").arg(argument.toHtmlEscaped());
    out << QStringLiteral("    </array>\n"
                          "    <key>RunAtLoad</key>\n    <true/>\n"
                          "</dict>\n</plist>\n");
    file.close();
    return true;
#else
    Q_UNUSED(enabled);
    return false;
#endif
}

QString AutoStart::launchAgentLabel()
{
    return QStringLiteral("app.immich.desktop.autostart");
}

QString AutoStart::launchAgentPath()
{
    return QDir::home().filePath(
        QStringLiteral("Library/LaunchAgents/%1.plist").arg(launchAgentLabel()));
}

} // namespace Aurora
