/****************************************************************************
**
** Copyright (C) 2016-18 The Qt Company Ltd. and Simon Peter
** Modified 2022-2026 by Ömer Göktaş.
** Contact: https://www.qt.io/licensing/
**
** This file is part of the tools applications of the Qt Toolkit.
**
** $QT_BEGIN_LICENSE:GPL-EXCEPT$
** Commercial License Usage
** Licensees holding valid commercial Qt licenses may use this file in
** accordance with the commercial license agreement provided with the
** Software or, alternatively, in accordance with the terms contained in
** a written agreement between you and The Qt Company. For licensing terms
** and conditions see https://www.qt.io/terms-conditions. For further
** information use the contact form at https://www.qt.io/contact-us.
**
** GNU General Public License Usage
** Alternatively, this file may be used under the terms of the GNU
** General Public License version 3 as published by the Free Software
** Foundation with exceptions as appearing in the file LICENSE.GPL3-EXCEPT
** included in the packaging of this file. Please review the following
** information to ensure the GNU General Public License requirements will
** be met: https://www.gnu.org/licenses/gpl-3.0.html.
**
** $QT_END_LICENSE$
**
****************************************************************************/

#include "shared.h"

#include <algorithm>
#include <cstring>
#include <elf.h>
#include <iostream>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLibraryInfo>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#define QSTRING_SPLIT_BEHAVIOR_NAMESPACE QString
#else
#define QSTRING_SPLIT_BEHAVIOR_NAMESPACE Qt
#endif

QStringList excludedLibraries{"ld-linux.so.2",
                              "ld-linux-x86-64.so.2",
                              "libanl.so.1",
                              "libasound.so.2",
                              "libBrokenLocale.so.1",
                              "libcidn.so.1",
                              "libcom_err.so.2",
                              "libc.so.6",
                              "libdl.so.2",
                              "libdrm.so.2",
                              "libEGL.so.1",
                              "libexpat.so.1",
                              "libfontconfig.so.1",
                              "libfreetype.so.6",
                              "libfribidi.so.0",
                              "libgbm.so.1",
                              "libgcc_s.so.1",
                              "libglapi.so.0",
                              "libGLdispatch.so.0",
                              "libGL.so.1",
                              "libGLX.so.0",
                              "libgmp.so.10",
                              "libgpg-error.so.0",
                              "libharfbuzz.so.0",
                              "libICE.so.6",
                              "libjack.so.0",
                              "libm.so.6",
                              "libmvec.so.1",
                              "libnss_compat.so.2",
                              "libnss_dns.so.2",
                              "libnss_files.so.2",
                              "libnss_hesiod.so.2",
                              "libnss_nisplus.so.2",
                              "libnss_nis.so.2",
                              "libOpenGL.so.0",
                              "libp11-kit.so.0",
                              "libpipewire-0.3.so.0",
                              "libpthread.so.0",
                              "libresolv.so.2",
                              "librt.so.1",
                              "libSM.so.6",
                              "libstdc++.so.6",
                              "libthai.so.0",
                              "libthread_db.so.1",
                              "libusb-1.0.so.0",
                              "libutil.so.1",
                              "libuuid.so.1",
                              "libwayland-client.so.0",
                              "libwayland-cursor.so.0",
                              "libwayland-egl.so.1",
                              "libX11-xcb.so.1",
                              "libX11.so.6",
                              "libxcb-dri2.so.0",
                              "libxcb-dri3.so.0",
                              "libxcb.so.1",
                              "libz.so.1"};
QString appBinaryPath;
bool runStripEnabled = true;
bool bundleAllButBlacklistedLibs = false;
bool bundleEverything = false;
bool fhsLikeMode = false;
QString fhsPrefix;
bool alwaysOwerwriteEnabled = false;
QStringList librarySearchPath;
bool appstoreCompliant = false;
int logLevel = 1;
int qtDetected = 0;
bool qtDetectionComplete
    = 0; // As long as Qt is not detected yet, ldd may encounter "not found" messages, continue anyway
bool deployLibrary = false;
QStringList extraQtPlugins;
QStringList ignoreGlob;
bool copyCopyrightFiles = true;
bool bundleCxxRuntime = true;
QString updateInformation;
QString qtLibInfix;

using std::cout;
using std::endl;

static QMap<QString, QString> qtToBeBundledInfo;

enum Qt5Module
#if defined(Q_COMPILER_CLASS_ENUM)
    : quint64
#endif
{
    Qt5BluetoothModule = 0x0000000000000001,
    Qt5CLuceneModule = 0x0000000000000002,
    Qt5ConcurrentModule = 0x0000000000000004,
    Qt5CoreModule = 0x0000000000000008,
    Qt5DeclarativeModule = 0x0000000000000010,
    Qt5DesignerComponents = 0x0000000000000020,
    Qt5DesignerModule = 0x0000000000000040,
    Qt5GuiModule = 0x0000000000000080,
    Qt5CluceneModule = 0x0000000000000100,
    Qt5HelpModule = 0x0000000000000200,
    Qt5MultimediaModule = 0x0000000000000400,
    Qt5MultimediaWidgetsModule = 0x0000000000000800,
    Qt5MultimediaQuickModule = 0x0000000000001000,
    Qt5NetworkModule = 0x0000000000002000,
    Qt5NfcModule = 0x0000000000004000,
    Qt5OpenGLModule = 0x0000000000008000,
    Qt5PositioningModule = 0x0000000000010000,
    Qt5PrintSupportModule = 0x0000000000020000,
    Qt5QmlModule = 0x0000000000040000,
    Qt5QuickModule = 0x0000000000080000,
    Qt5QuickParticlesModule = 0x0000000000100000,
    Qt5ScriptModule = 0x0000000000200000,
    Qt5ScriptToolsModule = 0x0000000000400000,
    Qt5SensorsModule = 0x0000000000800000,
    Qt5SerialPortModule = 0x0000000001000000,
    Qt5SqlModule = 0x0000000002000000,
    Qt5SvgModule = 0x0000000004000000,
    Qt5TestModule = 0x0000000008000000,
    Qt5WidgetsModule = 0x0000000010000000,
    Qt5WinExtrasModule = 0x0000000020000000,
    Qt5XmlModule = 0x0000000040000000,
    Qt5XmlPatternsModule = 0x0000000080000000,
    Qt5WebKitModule = 0x0000000100000000,
    Qt5WebKitWidgetsModule = 0x0000000200000000,
    Qt5QuickWidgetsModule = 0x0000000400000000,
    Qt5WebSocketsModule = 0x0000000800000000,
    Qt5EnginioModule = 0x0000001000000000,
    Qt5WebEngineCoreModule = 0x0000002000000000,
    Qt5WebEngineModule = 0x0000004000000000,
    Qt5WebEngineWidgetsModule = 0x0000008000000000,
    Qt5QmlToolingModule = 0x0000010000000000,
    Qt53DCoreModule = 0x0000020000000000,
    Qt53DRendererModule = 0x0000040000000000,
    Qt53DQuickModule = 0x0000080000000000,
    Qt53DQuickRendererModule = 0x0000100000000000,
    Qt53DInputModule = 0x0000200000000000,
    Qt5LocationModule = 0x0000400000000000,
    Qt5WebChannelModule = 0x0000800000000000,
    Qt5TextToSpeechModule = 0x0001000000000000,
    Qt5SerialBusModule = 0x0002000000000000
};

enum Qt6Module
#if defined(Q_COMPILER_CLASS_ENUM)
    : quint64
#endif
{
    Qt6BluetoothModule = 0x0000000000000001,
    Qt6ConcurrentModule = 0x0000000000000002,
    Qt6CoreModule = 0x0000000000000004,
    Qt6DeclarativeModule = 0x0000000000000008,
    Qt6DesignerComponents = 0x0000000000000010,
    Qt6DesignerModule = 0x0000000000000020,
    Qt6GuiModule = 0x0000000000000040,
    Qt6HelpModule = 0x0000000000000080,
    Qt6MultimediaModule = 0x0000000000000100,
    Qt6MultimediaWidgetsModule = 0x0000000000000200,
    Qt6MultimediaQuickModule = 0x0000000000000400,
    Qt6NetworkModule = 0x0000000000000800,
    Qt6NfcModule = 0x0000000000001000,
    Qt6OpenGLModule = 0x0000000000002000,
    Qt6OpenGLWidgetsModule = 0x0000000000004000,
    Qt6PositioningModule = 0x0000000000008000,
    Qt6PrintSupportModule = 0x0000000000010000,
    Qt6QmlModule = 0x0000000000020000,
    Qt6QuickModule = 0x0000000000040000,
    Qt6QuickParticlesModule = 0x0000000000080000,
    Qt6ScriptModule = 0x0000000000100000,
    Qt6ScriptToolsModule = 0x0000000000200000,
    Qt6SensorsModule = 0x0000000000400000,
    Qt6SerialPortModule = 0x0000000000800000,
    Qt6SqlModule = 0x0000000001000000,
    Qt6SvgModule = 0x0000000002000000,
    Qt6SvgWidgetsModule = 0x0000000004000000,
    Qt6TestModule = 0x0000000008000000,
    Qt6WidgetsModule = 0x0000000010000000,
    Qt6WinExtrasModule = 0x0000000020000000,
    Qt6XmlModule = 0x0000000040000000,
    Qt6QuickWidgetsModule = 0x0000000100000000,
    Qt6WebSocketsModule = 0x0000000200000000,
    Qt6WebEngineCoreModule = 0x0000000800000000,
    Qt6WebEngineModule = 0x0000001000000000,
    Qt6WebEngineWidgetsModule = 0x0000002000000000,
    Qt6QmlToolingModule = 0x0000004000000000,
    Qt63DCoreModule = 0x0000008000000000,
    Qt63DRendererModule = 0x0000010000000000,
    Qt63DQuickModule = 0x0000020000000000,
    Qt63DQuickRendererModule = 0x0000040000000000,
    Qt63DInputModule = 0x0000080000000000,
    Qt6LocationModule = 0x0000100000000000,
    Qt6WebChannelModule = 0x0000200000000000,
    Qt6TextToSpeechModule = 0x0000400000000000,
    Qt6SerialBusModule = 0x0000800000000000,
    Qt6GamePadModule = 0x0001000000000000,
    Qt63DAnimationModule = 0x0002000000000000,
    Qt6WebViewModule = 0x0004000000000000,
    Qt63DExtrasModule = 0x0008000000000000,
    Qt6ShaderToolsModule = 0x0010000000000000
};

struct QtModuleEntry
{
    quint64 module;
    const char* option;
    const char* libraryName;
    const char* translation;
};

static QtModuleEntry* qtModuleEntries;
static size_t qtModuleEntriesCount;

static QtModuleEntry qt5ModuleEntries[]
    = {{Qt5BluetoothModule, "bluetooth", "Qt5Bluetooth", nullptr},
       {Qt5CLuceneModule, "clucene", "Qt5CLucene", "qt_help"},
       {Qt5ConcurrentModule, "concurrent", "Qt5Concurrent", "qtbase"},
       {Qt5CoreModule, "core", "Qt5Core", "qtbase"},
       {Qt5DeclarativeModule, "declarative", "Qt5Declarative", "qtquick1"},
       {Qt5DesignerModule, "designer", "Qt5Designer", nullptr},
       {Qt5DesignerComponents, "designercomponents", "Qt5DesignerComponents", nullptr},
       {Qt5EnginioModule, "enginio", "Enginio", nullptr},
       {Qt5GuiModule, "gui", "Qt5Gui", "qtbase"},
       {Qt5HelpModule, "qthelp", "Qt5Help", "qt_help"},
       {Qt5MultimediaModule, "multimedia", "Qt5Multimedia", "qtmultimedia"},
       {Qt5MultimediaWidgetsModule,
        "multimediawidgets",
        "Qt5MultimediaWidgets",
        "qtmultimedia"},
       {Qt5MultimediaQuickModule,
        "multimediaquick",
        "Qt5MultimediaQuick_p",
        "qtmultimedia"},
       {Qt5NetworkModule, "network", "Qt5Network", "qtbase"},
       {Qt5NfcModule, "nfc", "Qt5Nfc", nullptr},
       {Qt5OpenGLModule, "opengl", "Qt5OpenGL", nullptr},
       {Qt5PositioningModule, "positioning", "Qt5Positioning", nullptr},
       {Qt5PrintSupportModule, "printsupport", "Qt5PrintSupport", nullptr},
       {Qt5QmlModule, "qml", "Qt5Qml", "qtdeclarative"},
       {Qt5QmlToolingModule, "qmltooling", "qmltooling", nullptr},
       {Qt5QuickModule, "quick", "Qt5Quick", "qtdeclarative"},
       {Qt5QuickParticlesModule, "quickparticles", "Qt5QuickParticles", nullptr},
       {Qt5QuickWidgetsModule, "quickwidgets", "Qt5QuickWidgets", nullptr},
       {Qt5ScriptModule, "script", "Qt5Script", "qtscript"},
       {Qt5ScriptToolsModule, "scripttools", "Qt5ScriptTools", "qtscript"},
       {Qt5SensorsModule, "sensors", "Qt5Sensors", nullptr},
       {Qt5SerialPortModule, "serialport", "Qt5SerialPort", "qtserialport"},
       {Qt5SqlModule, "sql", "Qt5Sql", "qtbase"},
       {Qt5SvgModule, "svg", "Qt5Svg", nullptr},
       {Qt5TestModule, "test", "Qt5Test", "qtbase"},
       {Qt5WebKitModule, "webkit", "Qt5WebKit", nullptr},
       {Qt5WebKitWidgetsModule, "webkitwidgets", "Qt5WebKitWidgets", nullptr},
       {Qt5WebSocketsModule, "websockets", "Qt5WebSockets", "qtwebsockets"},
       {Qt5WidgetsModule, "widgets", "Qt5Widgets", "qtbase"},
       {Qt5WinExtrasModule, "winextras", "Qt5WinExtras", nullptr},
       {Qt5XmlModule, "xml", "Qt5Xml", "qtbase"},
       {Qt5XmlPatternsModule, "xmlpatterns", "Qt5XmlPatterns", "qtxmlpatterns"},
       {Qt5WebEngineCoreModule, "webenginecore", "Qt5WebEngineCore", nullptr},
       {Qt5WebEngineModule, "webengine", "Qt5WebEngine", "qtwebengine"},
       {Qt5WebEngineWidgetsModule, "webenginewidgets", "Qt5WebEngineWidgets", nullptr},
       {Qt53DCoreModule, "3dcore", "Qt53DCore", nullptr},
       {Qt53DRendererModule, "3drenderer", "Qt53DRenderer", nullptr},
       {Qt53DQuickModule, "3dquick", "Qt53DQuick", nullptr},
       {Qt53DQuickRendererModule, "3dquickrenderer", "Qt53DQuickRenderer", nullptr},
       {Qt53DInputModule, "3dinput", "Qt53DInput", nullptr},
       {Qt5LocationModule, "geoservices", "Qt5Location", nullptr},
       {Qt5WebChannelModule, "webchannel", "Qt5WebChannel", nullptr},
       {Qt5TextToSpeechModule, "texttospeech", "Qt5TextToSpeech", nullptr},
       {Qt5SerialBusModule, "serialbus", "Qt5SerialBus", nullptr}};

static QtModuleEntry qt6ModuleEntries[]
    = {{Qt6BluetoothModule, "bluetooth", "Qt6Bluetooth", nullptr},
       {Qt6ConcurrentModule, "concurrent", "Qt6Concurrent", "qtbase"},
       {Qt6CoreModule, "core", "Qt6Core", "qtbase"},
       {Qt6DeclarativeModule, "declarative", "Qt6Declarative", "qtquick1"},
       {Qt6DesignerModule, "designer", "Qt6Designer", nullptr},
       {Qt6DesignerComponents, "designercomponents", "Qt6DesignerComponents", nullptr},
       {Qt6GamePadModule, "gamepad", "Qt6Gamepad", nullptr},
       {Qt6GuiModule, "gui", "Qt6Gui", "qtbase"},
       {Qt6HelpModule, "qthelp", "Qt6Help", "qt_help"},
       {Qt6MultimediaModule, "multimedia", "Qt6Multimedia", "qtmultimedia"},
       {Qt6MultimediaWidgetsModule,
        "multimediawidgets",
        "Qt6MultimediaWidgets",
        "qtmultimedia"},
       {Qt6MultimediaQuickModule,
        "multimediaquick",
        "Qt6MultimediaQuick_p",
        "qtmultimedia"},
       {Qt6NetworkModule, "network", "Qt6Network", "qtbase"},
       {Qt6NfcModule, "nfc", "Qt6Nfc", nullptr},
       {Qt6OpenGLModule, "opengl", "Qt6OpenGL", nullptr},
       {Qt6OpenGLWidgetsModule, "openglwidgets", "Qt6OpenGLWidgets", nullptr},
       {Qt6PositioningModule, "positioning", "Qt6Positioning", nullptr},
       {Qt6PrintSupportModule, "printsupport", "Qt6PrintSupport", nullptr},
       {Qt6QmlModule, "qml", "Qt6Qml", "qtdeclarative"},
       {Qt6QmlToolingModule, "qmltooling", "qmltooling", nullptr},
       {Qt6QuickModule, "quick", "Qt6Quick", "qtdeclarative"},
       {Qt6QuickParticlesModule, "quickparticles", "Qt6QuickParticles", nullptr},
       {Qt6QuickWidgetsModule, "quickwidgets", "Qt6QuickWidgets", nullptr},
       {Qt6ScriptModule, "script", "Qt6Script", "qtscript"},
       {Qt6ScriptToolsModule, "scripttools", "Qt6ScriptTools", "qtscript"},
       {Qt6SensorsModule, "sensors", "Qt6Sensors", nullptr},
       {Qt6SerialPortModule, "serialport", "Qt6SerialPort", "qtserialport"},
       {Qt6SqlModule, "sql", "Qt6Sql", "qtbase"},
       {Qt6SvgModule, "svg", "Qt6Svg", nullptr},
       {Qt6SvgWidgetsModule, "svgwidgets", "Qt6SvgWidgets", nullptr},
       {Qt6TestModule, "test", "Qt6Test", "qtbase"},
       {Qt6WebSocketsModule, "websockets", "Qt6WebSockets", nullptr},
       {Qt6WidgetsModule, "widgets", "Qt6Widgets", "qtbase"},
       {Qt6WinExtrasModule, "winextras", "Qt6WinExtras", nullptr},
       {Qt6XmlModule, "xml", "Qt6Xml", "qtbase"},
       {Qt6WebEngineCoreModule, "webenginecore", "Qt6WebEngineCore", nullptr},
       {Qt6WebEngineModule, "webengine", "Qt6WebEngine", "qtwebengine"},
       {Qt6WebEngineWidgetsModule, "webenginewidgets", "Qt6WebEngineWidgets", nullptr},
       {Qt63DCoreModule, "3dcore", "Qt63DCore", nullptr},
       {Qt63DRendererModule, "3drenderer", "Qt63DRender", nullptr},
       {Qt63DQuickModule, "3dquick", "Qt63DQuick", nullptr},
       {Qt63DQuickRendererModule, "3dquickrenderer", "Qt63DQuickRender", nullptr},
       {Qt63DInputModule, "3dinput", "Qt63DInput", nullptr},
       {Qt63DAnimationModule, "3danimation", "Qt63DAnimation", nullptr},
       {Qt63DExtrasModule, "3dextras", "Qt63DExtras", nullptr},
       {Qt6LocationModule, "geoservices", "Qt6Location", nullptr},
       {Qt6WebChannelModule, "webchannel", "Qt6WebChannel", nullptr},
       {Qt6TextToSpeechModule, "texttospeech", "Qt6TextToSpeech", nullptr},
       {Qt6SerialBusModule, "serialbus", "Qt6SerialBus", nullptr},
       {Qt6WebViewModule, "webview", "Qt6WebView", nullptr},
       {Qt6ShaderToolsModule, "shadertools", "Qt6ShaderTools", nullptr}};

// The environment linuxdeployqt was started in, for the tools it runs. When it
// runs from its own AppImage, AppRun has saved each variable it changed as
// SYS_<name>, and the saved value is put back. When it runs directly, there is
// no saved value and the variable is passed on unchanged instead of emptied.
QProcessEnvironment systemEnvironment()
{
    static QProcessEnvironment env = [] {
        auto env = QProcessEnvironment::systemEnvironment();
        for (const char* name : {"PATH",
                                 "LD_LIBRARY_PATH",
                                 "PYTHONPATH",
                                 "XDG_DATA_DIRS",
                                 "PERLLIB",
                                 "GSETTINGS_SCHEMA_DIR",
                                 "QT_PLUGIN_PATH"}) {
            const QString savedName = QStringLiteral("SYS_") + QLatin1String(name);
            if (env.contains(savedName))
                env.insert(QLatin1String(name), env.value(savedName));
        }
        return env;
    }();
    return env;
}

static QProcessEnvironment lddEnvironment(systemEnvironment());

bool operator==(const LibraryInfo& a, const LibraryInfo& b)
{
    return ((a.libraryPath == b.libraryPath) && (a.binaryPath == b.binaryPath));
}

QDebug operator<<(QDebug debug, const LibraryInfo& info)
{
    debug << "Library name" << info.libraryName << "\n";
    debug << "Library directory" << info.libraryDirectory << "\n";
    debug << "Library path" << info.libraryPath << "\n";
    debug << "Binary directory" << info.binaryDirectory << "\n";
    debug << "Binary name" << info.binaryName << "\n";
    debug << "Binary path" << info.binaryPath << "\n";
    debug << "Version" << info.version << "\n";
    debug << "Install name" << info.installName << "\n";
    debug << "Deployed install name" << info.deployedInstallName << "\n";
    debug << "Source file Path" << info.sourceFilePath << "\n";
    debug << "Library Destination Directory (relative to bundle)"
          << info.libraryDestinationDirectory << "\n";
    debug << "Binary Destination Directory (relative to bundle)"
          << info.binaryDestinationDirectory << "\n";

    return debug;
}

static QString bundleLibraryDirectory;

inline QDebug operator<<(QDebug debug, const AppDirInfo& info)
{
    debug << "Application bundle path" << info.path << "\n";
    debug << "Binary path" << info.binaryPath << "\n";
    debug << "Additional libraries" << info.libraryPaths << "\n";
    return debug;
}

bool copyFilePrintStatus(const QString& frm, const QString& trm)
{
    QString from(frm);
    QString to(trm);

    static QRegularExpression exp(R"([\\\/]+)");
    from.replace(exp, "/");
    to.replace(exp, "/");
    from = QFileInfo(from).canonicalFilePath();

    if (QFile(to).exists()) {
        if (alwaysOwerwriteEnabled && QFileInfo(to) != QFileInfo(from)) {
            QFile(to).remove();
        } else {
            LogDebug() << QFileInfo(to).fileName()
                       << "already exists at target location";
            return true;
        }
    }

    QDir dir(QDir::cleanPath(to + "/../"));
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    if (QFile::copy(from, to)) {
        QFile dest(to);
        dest.setPermissions(dest.permissions() | QFile::WriteOwner | QFile::WriteUser);
        LogNormal() << " copied:" << from;
        LogNormal() << " to" << to;

        // The source file might not have write permissions set. Set the
        // write permission on the target file to make sure we can use
        // install_name_tool on it later.
        QFile toFile(to);
        if (toFile.permissions() & QFile::WriteOwner)
            return true;

        if (!toFile.setPermissions(toFile.permissions() | QFile::WriteOwner)) {
            LogError() << "Failed to set u+w permissions on target file: " << to;
            return false;
        }

        return true;
    } else {
        LogError() << "file copy failed from" << from;
        LogError() << " to" << to;
        return false;
    }
}

bool copyCopyrightFile(QString libPath)
{
    /* When deploying files (e.g., libraries) from the
     * system, then try to also deploy their copyright file.
     * This is currently only implemented for dpkg-based,
     * Debian-like systems. Pull requests welcome for other
     * systems. */

    if (!copyCopyrightFiles) {
        LogNormal() << "Skipping copyright files deployment as requested by the user";
        return false;
    }

    QString dpkgPath;
    dpkgPath = QStandardPaths::findExecutable("dpkg");
    if (dpkgPath == "") {
        LogNormal() << "dpkg not found, hence not deploying copyright files";
        return false;
    }

    QString dpkgQueryPath;
    dpkgQueryPath = QStandardPaths::findExecutable("dpkg-query");
    if (dpkgQueryPath == "") {
        LogNormal() << "dpkg-query not found, hence not deploying copyright files";
        return false;
    }

    QString copyrightFilePath;

    /* Find out which package the file being deployed belongs to. dpkg knows a
     * file only by the path its package installed it at, and on a merged /usr,
     * ldd may report /lib/... for a file installed as /usr/lib/..., so the
     * resolved path is tried as well. */

    QProcess myProcess;
    myProcess.setProcessEnvironment(systemEnvironment());
    QString strOut;
    for (const QString& path : {libPath, QFileInfo(libPath).canonicalFilePath()}) {
        if (path.isEmpty())
            continue;
        myProcess.start(dpkgPath, QStringList() << "-S" << path);
        myProcess.waitForFinished(-1);
        // The answer reads "libfoo1:amd64: /path"; keep the package with its
        // architecture, the first one when several share the file.
        strOut = QString(myProcess.readAllStandardOutput())
                     .section('\n', 0, 0)
                     .section(QStringLiteral(": "), 0, 0)
                     .section(QStringLiteral(", "), 0, 0)
                     .trimmed();
        if (strOut != "")
            break;
    }
    if (strOut == "")
        return false;

    /* Find out the copyright file in that package; dpkg-query -L lists one
     * installed path per line */
    myProcess.start(dpkgQueryPath, QStringList() << "-L" << strOut);
    myProcess.waitForFinished(-1);
    strOut = myProcess.readAllStandardOutput();

    QStringList outputLines
        = strOut.split("\n", QSTRING_SPLIT_BEHAVIOR_NAMESPACE::SkipEmptyParts);

    foreach (QString outputLine, outputLines) {
        outputLine = outputLine.trimmed();
        if (outputLine.startsWith("/usr/share/doc/")
            && outputLine.endsWith("/copyright")) {
            copyrightFilePath = outputLine;
            break;
        }
    }

    if (copyrightFilePath == "")
        return false;

    LogDebug() << "copyrightFilePath:" << copyrightFilePath;

    /* Where should we copy this file to? We are assuming the Debian-like path contains
      * the name of the package like so: copyrightFilePath: "/usr/share/doc/libpcre3/copyright"
      * this assumption is most likely only true for Debian-like systems */
    QString packageName = copyrightFilePath.split(
        "/")[copyrightFilePath.split("/").length() - 2];
    QString copyrightFileTargetPath;
    if (fhsLikeMode) {
        copyrightFileTargetPath = QDir::cleanPath(appBinaryPath + "/../../share/doc/"
                                                  + packageName + "/copyright");
    } else {
        copyrightFileTargetPath = QDir::cleanPath(appBinaryPath + "/../doc/"
                                                  + packageName + "/copyright");
    }

    /* Do the actual copying */
    return (copyFilePrintStatus(copyrightFilePath, copyrightFileTargetPath));
}

LddInfo findDependencyInfo(const QString& binaryPath)
{
    LddInfo info;
    info.binaryPath = binaryPath;

    LogDebug() << "Using ldd:";
    LogDebug() << " inspecting" << binaryPath;
    QProcess ldd;
    ldd.setProcessEnvironment(lddEnvironment);
    ldd.start("ldd", QStringList() << binaryPath);
    ldd.waitForFinished(-1);

    if (ldd.exitStatus() != QProcess::NormalExit || ldd.exitCode() != 0) {
        LogError() << "findDependencyInfo:" << ldd.readAllStandardError();
        return info;
    }

    static const QRegularExpression regexp(QStringLiteral("^.+ => (.+) \\("));

    QString output = ldd.readAllStandardOutput();
    QStringList outputLines
        = output.split("\n", QSTRING_SPLIT_BEHAVIOR_NAMESPACE::SkipEmptyParts);
    if (outputLines.size() < 2) {
        if ((output.contains("statically linked") == false)) {
            LogError() << "Could not parse ldd output under 2 lines:" << output;
        }
        return info;
    }

    foreach (QString outputLine, outputLines) {
        if (outputLine.contains("libQt6")) {
            qtDetected = 6;
            qtModuleEntries = qt6ModuleEntries;
            qtModuleEntriesCount = sizeof(qt6ModuleEntries)
                                   / sizeof(qt6ModuleEntries[0]);
        }
        if (outputLine.contains("libQt5")) {
            qtDetected = 5;
            qtModuleEntries = qt5ModuleEntries;
            qtModuleEntriesCount = sizeof(qt5ModuleEntries)
                                   / sizeof(qt5ModuleEntries[0]);
        }
        if (outputLine.contains("libQtCore.so.4")) {
            qtDetected = 4;
        }

        // LogDebug() << "ldd outputLine:" << outputLine;
        if ((outputLine.contains("not found")) && (qtDetectionComplete == 1)) {
            LogError() << "ldd outputLine:" << outputLine.replace("\t", "");
            LogError() << "for binary:" << binaryPath;
            LogError()
                << "Please ensure that all libraries can be found by ldd. Aborting.";
            exit(1);
        }
    }

    foreach (const QString& outputLine, outputLines) {
        const QRegularExpressionMatch match = regexp.match(outputLine);
        if (match.hasMatch()) {
            DylibInfo dylib;
            dylib.binaryPath = match.captured(1).trimmed();
            LogDebug() << " dylib.binaryPath" << dylib.binaryPath;
            info.dependencies << dylib;
        }
    }

    return info;
}

int containsHowOften(const QStringList& haystack, const QString& needle)
{
    return haystack.filter(needle).length();
}

QString runPatchelf(QStringList options);

/*
    Says whether a library is on the exclude list, by the path ldd gives for it.
    The ICU libraries never are: a Qt from qt.io brings its own, and no system
    can be trusted to have the same version.
*/
static bool isExcludedLibrary(const QString& path)
{
    return !path.contains("libicu")
           && containsHowOften(excludedLibraries, QFileInfo(path).completeBaseName());
}

/*
    Returns the libraries a binary needs directly, by the names its dynamic
    section gives them, such as libxcb.so.1.
*/
static QStringList neededLibraries(const QString& path)
{
    static QHash<QString, QStringList> known;
    const auto found = known.constFind(path);
    if (found != known.constEnd())
        return found.value();
    const QStringList needed
        = runPatchelf(QStringList() << "--print-needed" << path)
              .split("\n", QSTRING_SPLIT_BEHAVIOR_NAMESPACE::SkipEmptyParts);
    known.insert(path, needed);
    return needed;
}

/*
    Returns the dependencies of a binary that it reaches without passing through
    an excluded library.

    ldd lists every library a binary loads, the libraries of its libraries
    included. So it also lists what only an excluded library loads, such as
    libXau, which the system's libxcb needs, or libpng, which the system's
    FreeType needs. Nothing in the AppDir uses those, and an excluded library
    has its own libraries beside it on every system, so they stay out. An
    excluded library that the binary does reach stays in the list;
    parseLddLibraryLine() leaves it out afterwards.
*/
static QList<DylibInfo> dependenciesOutsideExcludedLibraries(
    const QString& path, const QList<DylibInfo>& dependencies)
{
    if (!bundleAllButBlacklistedLibs || bundleEverything)
        return dependencies;

    QStringList queue = neededLibraries(path);
    if (queue.isEmpty())
        return dependencies;

    QHash<QString, QString> pathOfName;
    for (const DylibInfo& dependency : dependencies)
        pathOfName.insert(QFileInfo(dependency.binaryPath).fileName(),
                          dependency.binaryPath);

    QSet<QString> reached;
    while (!queue.isEmpty()) {
        const QString libraryPath = pathOfName.value(queue.takeFirst());
        if (libraryPath.isEmpty() || reached.contains(libraryPath))
            continue;
        reached.insert(libraryPath);
        if (!isExcludedLibrary(libraryPath))
            queue += neededLibraries(libraryPath);
    }

    QList<DylibInfo> result;
    for (const DylibInfo& dependency : dependencies) {
        if (reached.contains(dependency.binaryPath))
            result << dependency;
        else
            LogDebug() << "Skipping" << dependency.binaryPath
                       << "which only an excluded library loads";
    }
    return result;
}

LibraryInfo parseLddLibraryLine(const QString& line,
                                const QString& appDirPath,
                                const QSet<QString>& rpaths)
{
    (void) rpaths;

    if (fhsLikeMode == false) {
        bundleLibraryDirectory = "lib"; // relative to bundle
    } else {
        QString relativePrefix = fhsPrefix.replace(appDirPath + "/", "");
        bundleLibraryDirectory = relativePrefix + "/lib/";
    }
    LogDebug() << "bundleLibraryDirectory:" << bundleLibraryDirectory;

    LibraryInfo info;
    QString trimmed = line.trimmed();

    LogDebug() << "parsing" << trimmed;

    if (trimmed.isEmpty())
        return info;

    if (!bundleEverything) {
        if (bundleAllButBlacklistedLibs) {
            /*
              Bundle every lib including the low-level ones except those that are explicitly blacklisted.
              This is more suitable for bundling in a way that is portable between different distributions and target systems.
              Along the way, this also takes care of non-Qt libraries.
            */
            LogDebug() << "Excluded Libraries:" << excludedLibraries;
            if (isExcludedLibrary(trimmed)) {
                LogDebug() << "Skipping blacklisted" << trimmed;
                return info;
            }
        } else {
            /*
              Don't deploy low-level libraries in /usr or /lib because these tend to break if moved to a system with a different glibc.
              TODO: Could make bundling these low-level libraries optional but then the bundles might need to
              use something like patchelf --set-interpreter or http://bitwagon.com/rtldi/rtldi.html
              With the Qt provided by qt.io the libicu libraries come bundled, but that is not the case with e.g.,
              Qt from ppas. Hence we make sure libicu is always bundled since it cannot be assumed to be on target sytems
            */
            // Manual make of Qt deploys it to /usr/local/Qt-x.x.x so we cannot remove this path just like that, so let's allow known libs of Qt.
            if (!trimmed.contains("libicu") && !trimmed.contains("lib/libQt")
                && !trimmed.contains("lib/libqgsttools")) {
                if ((trimmed.startsWith("/usr") or (trimmed.startsWith("/lib")))) {
                    return info;
                }
            }
        }
    }

    enum State { QtPath, LibraryName, Version, End };
    State state = QtPath;
    int part = 0;
    QString name;
    QString qtPath;
    QString suffix = "";

    // Split the line into [Qt-path]/lib/qt[Module].library/Versions/[Version]/
    QStringList parts = trimmed.split("/");
    while (part < parts.count()) {
        // A folder name is taken as it is: two spaces in a row, or a space at
        // either end, are part of it, and squeezing them made a path that does
        // not exist.
        const QString currentPart = parts.at(part);
        ++part;
        if (currentPart == "")
            continue;

        if (state == QtPath) {
            // Check for library name part
            if (part < parts.count() && parts.at(part).contains(".so")) {
                info.libraryDirectory += "/" + qtPath + currentPart + "/";
                LogDebug() << "info.libraryDirectory:" << info.libraryDirectory;
                state = LibraryName;
                continue;
            } else if (trimmed.startsWith("/")
                       == false) { // If the line does not contain a full path, the app is using a binary Qt package.
                QStringList partsCopy = parts;
                partsCopy.removeLast();
                foreach (QString path, librarySearchPath) {
                    if (!path.endsWith("/"))
                        path += '/';
                    QString nameInPath = path + parts.join("/");
                    if (QFile::exists(nameInPath)) {
                        info.libraryDirectory = path + partsCopy.join("/");
                        break;
                    }
                }
                if (info.libraryDirectory.isEmpty())
                    info.libraryDirectory = "/usr/lib/" + partsCopy.join("/");
                if (!info.libraryDirectory.endsWith("/"))
                    info.libraryDirectory += "/";
                state = LibraryName;
                --part;
                continue;
            }
            qtPath += (currentPart + "/");

        } else if (state == LibraryName) {
            name = currentPart;
            info.isDylib = true;
            info.libraryName = name;
            info.binaryName = name.left(name.indexOf('.')) + suffix
                              + name.mid(name.indexOf('.'));
            info.deployedInstallName = "$ORIGIN"; // + info.binaryName;
            info.libraryPath = info.libraryDirectory + info.binaryName;
            info.sourceFilePath = info.libraryPath;
            if (info.libraryPath.contains(appDirPath))
                // leave libs that are already in the appdir in their current location
                info.libraryDestinationDirectory
                    = QDir(appDirPath).relativeFilePath(info.libraryDirectory);
            else
                info.libraryDestinationDirectory = bundleLibraryDirectory + "/";
            info.binaryDestinationDirectory = info.libraryDestinationDirectory;
            info.binaryDirectory = info.libraryDirectory;
            info.binaryPath = info.libraryPath;
            state = End;
            ++part;
            continue;
        } else if (state == End) {
            break;
        }
    }

    if (!info.sourceFilePath.isEmpty() && QFile::exists(info.sourceFilePath)) {
        info.installName = findDependencyInfo(info.sourceFilePath).installName;
        if (info.installName.startsWith("@rpath/"))
            info.deployedInstallName = info.installName;
    }

    return info;
}

QStringList findAppLibraries(const QString& appDirPath)
{
    QStringList ignoreGlobAbs;
    QDir appDir(appDirPath);
    foreach (const QString& glob, ignoreGlob) {
        QString globAbs = appDir.filePath(glob);
        LogDebug() << "Ignoring libraries matching" << globAbs;
        ignoreGlobAbs += globAbs;
    }

    // The C++ runtime in usr/optional stays off every RPATH on purpose; see
    // deployCxxRuntime(). A second run over the same AppDir must not treat it as
    // one of the app's libraries.
    const QString optionalPath = QDir(appDirPath).absoluteFilePath("usr/optional")
                                 + "/";

    QStringList result;
    // .so, .so.*
    QDirIterator iter(appDirPath,
                      QStringList() << QString::fromLatin1("*.so")
                                    << QString::fromLatin1("*.so.*"),
                      QDir::Files,
                      QDirIterator::Subdirectories);

    while (iter.hasNext()) {
        iter.next();
        if (QDir::match(ignoreGlobAbs, iter.fileInfo().absoluteFilePath())
            || iter.fileInfo().absoluteFilePath().startsWith(optionalPath)) {
            continue;
        }
        result << iter.fileInfo().filePath();
    }
    return result;
}

QList<LibraryInfo> getQtLibraries(const QList<DylibInfo>& dependencies,
                                  const QString& appDirPath,
                                  const QSet<QString>& rpaths)
{
    QList<LibraryInfo> libraries;
    foreach (const DylibInfo& dylibInfo, dependencies) {
        LibraryInfo info = parseLddLibraryLine(dylibInfo.binaryPath, appDirPath, rpaths);
        if (info.libraryName.isEmpty() == false) {
            LogDebug() << "Adding library:";
            LogDebug() << info;
            libraries.append(info);
        }
    }
    return libraries;
}

// Reads a binary's run path with patchelf, which linuxdeployqt carries beside
// itself, so that no objdump from binutils is needed on the machine. patchelf
// prints the DT_RUNPATH entry, or the older DT_RPATH when the binary has only
// that one; the dynamic linker searches either.
QSet<QString> getBinaryRPaths(const QString& path,
                              bool resolve = true,
                              QString executablePath = QString())
{
    QSet<QString> rpaths;

    QProcess patchelf;
    patchelf.start("patchelf", QStringList() << "--print-rpath" << path);

    if (!patchelf.waitForStarted()) {
        LogError() << "Could not start patchelf. Process error is"
                   << patchelf.errorString();
        exit(1);
    }

    patchelf.waitForFinished(-1);

    if (patchelf.exitCode() != 0) {
        LogError() << "getBinaryRPaths:" << patchelf.readAllStandardError();
    }

    if (resolve && executablePath.isEmpty()) {
        executablePath = path;
    }

    const QString rpath
        = QString::fromLocal8Bit(patchelf.readAllStandardOutput()).trimmed();
    if (!rpath.isEmpty()) {
        LogDebug() << "rpath:" << rpath;
        rpaths << rpath;
    }

    return rpaths;
}

QList<LibraryInfo> getQtLibraries(const QString& path,
                                  const QString& appDirPath,
                                  const QSet<QString>& rpaths)
{
    const LddInfo info = findDependencyInfo(path);
    return getQtLibraries(dependenciesOutsideExcludedLibraries(path, info.dependencies),
                          appDirPath,
                          rpaths + getBinaryRPaths(path));
}

QList<LibraryInfo> getQtLibrariesForPaths(const QStringList& paths,
                                          const QString& appDirPath,
                                          const QSet<QString>& rpaths)
{
    QList<LibraryInfo> result;
    QSet<QString> existing;

    foreach (const QString& path, paths) {
        if (!excludedLibraries.contains(QFileInfo(path).baseName())) {
            foreach (const LibraryInfo& info, getQtLibraries(path, appDirPath, rpaths)) {
                if (!existing.contains(info.libraryPath)) { // avoid duplicates
                    existing.insert(info.libraryPath);
                    result << info;
                }
            }
        }
    }
    return result;
}

// copies everything _inside_ sourcePath to destinationPath
bool recursiveCopy(const QString& sourcePath, const QString& destinationPath)
{
    if (!QDir(sourcePath).exists())
        return false;
    QDir().mkpath(destinationPath);

    LogNormal() << "copy:" << sourcePath << destinationPath;

    QStringList files = QDir(sourcePath)
                            .entryList(QStringList() << "*",
                                       QDir::Files | QDir::NoDotAndDotDot);
    foreach (QString file, files) {
        const QString fileSourcePath = sourcePath + "/" + file;
        const QString fileDestinationPath = destinationPath + "/" + file;
        copyFilePrintStatus(fileSourcePath, fileDestinationPath);
        LogDebug() << "copyCopyrightFile:" << fileSourcePath;
        copyCopyrightFile(fileSourcePath);
    }

    QStringList subdirs = QDir(sourcePath)
                              .entryList(QStringList() << "*",
                                         QDir::Dirs | QDir::NoDotAndDotDot);
    foreach (QString dir, subdirs) {
        recursiveCopy(sourcePath + "/" + dir, destinationPath + "/" + dir);
    }
    return true;
}

void recursiveCopyAndDeploy(const QString& appDirPath,
                            const QSet<QString>& rpaths,
                            const QString& sourcePath,
                            const QString& destinationPath)
{
    QDir().mkpath(destinationPath);

    LogNormal() << "copy:" << sourcePath << destinationPath;

    QStringList files = QDir(sourcePath)
                            .entryList(QStringList() << QStringLiteral("*"),
                                       QDir::Files | QDir::NoDotAndDotDot);
    foreach (QString file, files) {
        const QString fileSourcePath = sourcePath + QLatin1Char('/') + file;

        QString fileDestinationPath = destinationPath + QLatin1Char('/') + file;
        copyFilePrintStatus(fileSourcePath, fileDestinationPath);
        LogDebug() << "copyCopyrightFile:" << fileSourcePath;
        copyCopyrightFile(fileSourcePath);

        if (fileDestinationPath.endsWith(".so")) {
            LogDebug() << "Deploying .so in QML import" << fileSourcePath;
            runStrip(fileDestinationPath);

            // Find out the relative path to the lib/ directory and set it as the rpath
            // FIXME: remove code duplication - the next few lines exist elsewhere already
            if (fhsLikeMode == false) {
                bundleLibraryDirectory = "lib"; // relative to bundle
            } else {
                QString relativePrefix = fhsPrefix.replace(appDirPath + "/", "");
                bundleLibraryDirectory = relativePrefix + "/lib/";
            }

            QDir dir(QFileInfo(fileDestinationPath).canonicalFilePath());
            QString relativePath = dir.relativeFilePath(appDirPath + "/"
                                                        + bundleLibraryDirectory);
            relativePath.remove(0, 3); // remove initial '../'
            changeIdentification("$ORIGIN:$ORIGIN/" + relativePath,
                                 QFileInfo(fileDestinationPath).canonicalFilePath());

            QList<LibraryInfo> libraries = getQtLibraries(fileSourcePath,
                                                          appDirPath,
                                                          QSet<QString>());
            deployQtLibraries(libraries,
                              appDirPath,
                              QStringList() << destinationPath,
                              false);
        }
    }

    QStringList subdirs = QDir(sourcePath)
                              .entryList(QStringList() << QStringLiteral("*"),
                                         QDir::Dirs | QDir::NoDotAndDotDot);
    foreach (QString dir, subdirs) {
        recursiveCopyAndDeploy(appDirPath,
                               rpaths,
                               sourcePath + QLatin1Char('/') + dir,
                               destinationPath + QLatin1Char('/') + dir);
    }
}

QString copyDylib(const LibraryInfo& library, const QString path)
{
    if (!QFile::exists(library.sourceFilePath)) {
        LogError() << "no file at" << library.sourceFilePath;
        return QString();
    }

    // Construct destination paths. The full path typically looks like
    // MyApp.app/Contents/Libraries/libfoo.dylib
    QString dylibDestinationDirectory = path + QLatin1Char('/')
                                        + library.libraryDestinationDirectory;
    QString dylibDestinationBinaryPath = dylibDestinationDirectory + QLatin1Char('/')
                                         + library.binaryName;

    // Create destination directory
    if (!QDir().mkpath(dylibDestinationDirectory)) {
        LogError() << "could not create destination directory"
                   << dylibDestinationDirectory;
        return QString();
    }

    // Retrun if the dylib has aleardy been deployed
    if (QFile::exists(dylibDestinationBinaryPath) && !alwaysOwerwriteEnabled)
        return dylibDestinationBinaryPath;

    // Copy dylib binary
    copyFilePrintStatus(library.sourceFilePath, dylibDestinationBinaryPath);
    LogDebug() << "copyCopyrightFile:" << library.sourceFilePath;
    copyCopyrightFile(library.sourceFilePath);
    return dylibDestinationBinaryPath;
}

QString runPatchelf(QStringList options)
{
    QProcess patchelftool;
    LogDebug() << "options:" << options;
    patchelftool.start("patchelf", options);
    if (!patchelftool.waitForStarted()) {
        LogError() << "Could not start patchelf tool. Process error is"
                   << patchelftool.errorString();
        exit(1);
    }
    patchelftool.waitForFinished(-1);
    if (patchelftool.exitCode() != 0) {
        LogError() << "runPatchelf:" << patchelftool.readAllStandardError();
    }
    return (patchelftool.readAllStandardOutput().trimmed());
}

bool patchQtCore(const QString&, const QString&, const QString&)
{
    return true;
}

void changeIdentification(const QString& id, const QString& binaryPath)
{
    LogNormal() << "Checking rpath in" << binaryPath;
    QString oldRpath
        = runPatchelf(QStringList() << "--print-rpath" << binaryPath).trimmed();
    LogDebug() << "oldRpath:" << oldRpath;
    if (oldRpath.startsWith("/")) {
        LogDebug() << "Old rpath in" << binaryPath
                   << "starts with /, hence adding it to LD_LIBRARY_PATH";
        // FIXME: Split along ":" characters, check each one, only append to LD_LIBRARY_PATH if not already there
        QString oldPath = lddEnvironment.value("LD_LIBRARY_PATH");
        if (not oldPath.contains(oldRpath)) {
            QString newPath
                = oldRpath + ":"
                  + oldPath; // FIXME: If we use a ldd replacement, we still need to observe this path
            // FIXME: Directory layout might be different for system Qt; cannot assume lib/ to always be inside the Qt directory
            LogDebug() << "Added to LD_LIBRARY_PATH:" << newPath;
            lddEnvironment.insert("LD_LIBRARY_PATH", newPath);
        }
    }

    QStringList rpath = oldRpath.split(":",
                                       QSTRING_SPLIT_BEHAVIOR_NAMESPACE::SkipEmptyParts);
    rpath.prepend(id.trimmed());
    rpath.removeDuplicates();
    foreach (QString path, QStringList(rpath)) {
        // remove any non-relative path that would point outside the package
        if (!path.startsWith("$ORIGIN")) {
            LogNormal() << "Removing absolute rpath of " << path << " in "
                        << binaryPath;
            rpath.removeAll(path);
        }
    }

    if (rpath.isEmpty() || (rpath.size() == 1 && rpath.first() == "$ORIGIN"))
        return;

    LogNormal() << "Changing rpath in" << binaryPath << "to" << rpath.join(":");
    runPatchelf(QStringList() << "--set-rpath" << rpath.join(":") << binaryPath);

    // qt_prfxpath:
    if (binaryPath.contains("libQt5Core") || binaryPath.contains("libQt6Core")) {
        LogDebug() << "Qt5+ detected, patching its hardcoded strings";

        /* https://codereview.qt-project.org/gitweb?p=qt/qttools.git;a=blob_plain;f=src/windeployqt/utils.cpp;h=e89496ea1f371ed86f6937284c1c801daf576572;hb=7be81b804da102b374c2089aac38353a0383c254
         * Search for "qt_prfxpath=<xxx>" in a path, and replace it with "qt_prfxpath=." or "qt_prfxpath=.." */

        if (fhsLikeMode == true) {
            patchQtCore(binaryPath, "qt_prfxpath", "..");
        } else {
            patchQtCore(binaryPath, "qt_prfxpath", ".");
        }

        patchQtCore(binaryPath, "qt_adatpath", ".");
        patchQtCore(binaryPath, "qt_docspath", "doc");
        patchQtCore(binaryPath, "qt_hdrspath", "include");
        patchQtCore(binaryPath, "qt_libspath", "lib");
        patchQtCore(binaryPath, "qt_lbexpath", "libexec");
        patchQtCore(binaryPath, "qt_binspath", "bin");
        patchQtCore(binaryPath, "qt_plugpath", "plugins");
        patchQtCore(binaryPath, "qt_impspath", "imports");
        patchQtCore(binaryPath, "qt_qml2path", "qml");
        patchQtCore(binaryPath, "qt_datapath", ".");
        patchQtCore(binaryPath, "qt_trnspath", "translations");
        patchQtCore(binaryPath, "qt_xmplpath", "examples");
        patchQtCore(binaryPath, "qt_demopath", "demos");
        patchQtCore(binaryPath, "qt_tstspath", "tests");
        patchQtCore(binaryPath, "qt_hpfxpath", ".");
        patchQtCore(binaryPath, "qt_hbinpath", "bin");
        patchQtCore(binaryPath, "qt_hdatpath", ".");
        patchQtCore(binaryPath,
                    "qt_stngpath",
                    "."); // e.g., /opt/qt53/etc/xdg; does it load Trolltech.conf from there?

        /* Qt on Arch Linux comes with more hardcoded paths
         * https://github.com/probonopd/linuxdeployqt/issues/98
        patchString(binaryPath, "lib/qt/libexec", "libexec");
        patchString(binaryPath, "lib/qt/plugins", "plugins");
        patchString(binaryPath, "lib/qt/imports", "imports");
        patchString(binaryPath, "lib/qt/qml", "qml");
        patchString(binaryPath, "lib/qt", "");
        patchString(binaryPath, "share/doc/qt", "doc");
        patchString(binaryPath, "include/qt", "include");
        patchString(binaryPath, "share/qt", "");
        patchString(binaryPath, "share/qt/translations", "translations");
        patchString(binaryPath, "share/doc/qt/examples", "examples");
        */
    }
}

void runStrip(const QString& binaryPath)
{
    if (runStripEnabled == false)
        return;

    // Since we might have a symlink, we need to find its target first
    QString resolvedPath = QFileInfo(binaryPath).canonicalFilePath();

    LogDebug() << "Determining whether to run strip:";
    LogDebug() << " checking whether" << resolvedPath << "has an rpath set";
    LogDebug() << "patchelf" << "--print-rpath" << resolvedPath;
    QProcess patchelfread;
    patchelfread.start("patchelf", QStringList() << "--print-rpath" << resolvedPath);
    if (!patchelfread.waitForStarted()) {
        LogError() << "Could not start patchelf. Process error is"
                   << patchelfread.errorString();
        // exit(1); // Do not exit because this could be a script that patchelf can't work on
    }
    patchelfread.waitForFinished(-1);

    if (patchelfread.exitCode() != 0) {
        LogError() << "Error reading rpath with patchelf"
                   << QFileInfo(resolvedPath).completeBaseName() << ":"
                   << patchelfread.readAllStandardError();
        LogError() << "Error reading rpath with patchelf"
                   << QFileInfo(resolvedPath).completeBaseName() << ":"
                   << patchelfread.readAllStandardOutput();
        exit(1);
    }

    QString rpath = patchelfread.readAllStandardOutput();

    if (rpath.startsWith("$") || rpath.trimmed().isEmpty()) {
        LogDebug() << "Already contains rpath starting with $, hence not stripping";
        LogDebug() << patchelfread.readAllStandardOutput();
        return;
    }

    // linuxdeployqt's AppImage carries binutils' strip beside it, with the
    // library strip loads, which its run path finds without LD_LIBRARY_PATH,
    // so that it strips on a machine without binutils. Run from a build tree,
    // it takes the strip on PATH.
    QString stripProgram = QCoreApplication::applicationDirPath() + "/strip";
    if (!QFileInfo(stripProgram).isExecutable())
        stripProgram = "strip";

    LogDebug() << "Using strip:" << stripProgram;
    LogDebug() << " stripping" << resolvedPath;
    QProcess strip;
    QProcessEnvironment stripEnv(systemEnvironment());
    stripEnv.remove("LD_LIBRARY_PATH");
    strip.setProcessEnvironment(stripEnv);
    strip.start(stripProgram, QStringList() << resolvedPath);
    if (!strip.waitForStarted()) {
        if (strip.errorString().contains("execvp: No such file or directory")) {
            LogError() << "Could not start strip.";
            LogError() << "Make sure it is installed on your $PATH.";
        } else {
            LogError() << "Could not start strip. Process error is"
                       << strip.errorString();
        }
        exit(1);
    }
    strip.waitForFinished(-1);

    if (strip.exitCode() == 0)
        return;

    const QByteArray stripErrors = strip.readAllStandardError();
    if (stripErrors.contains("Not enough room for program headers")) {
        LogNormal() << QFileInfo(resolvedPath).completeBaseName()
                    << "already stripped.";
    } else {
        LogError() << "Error stripping" << QFileInfo(resolvedPath).completeBaseName()
                   << ":" << stripErrors;
        LogError() << "Error stripping" << QFileInfo(resolvedPath).completeBaseName()
                   << ":" << strip.readAllStandardOutput();
        exit(1);
    }
}

void stripAppBinary(const QString& bundlePath)
{
    (void) bundlePath;

    runStrip(appBinaryPath);
}

/*
    Deploys the the libraries listed into an app bundle.
    The libraries are searched for dependencies, which are also deployed.
    (deploying Qt3Support will also deploy QtNetwork and QtSql for example.)
    Returns a DeploymentInfo structure containing the Qt path used and a
    a list of actually deployed libraries.
*/
DeploymentInfo deployQtLibraries(QList<LibraryInfo> libraries,
                                 const QString& bundlePath,
                                 const QStringList& binaryPaths,
                                 bool useLoaderPath)
{
    LogNormal() << "Deploying the following libraries:" << binaryPaths;
    QStringList copiedLibraries;
    DeploymentInfo deploymentInfo;
    deploymentInfo.requiresQtWidgetsLibrary = false;
    deploymentInfo.useLoaderPath = useLoaderPath;
    deploymentInfo.pluginPath = qtToBeBundledInfo.value("QT_INSTALL_PLUGINS");
    QSet<QString> rpathsUsed;

    while (libraries.isEmpty() == false) {
        const LibraryInfo library = libraries.takeFirst();
        copiedLibraries.append(library.libraryName);

        if (library.libraryName.contains("libQt")
            and library.libraryName.contains("Core" + qtLibInfix + ".so")) {
            LogNormal() << "Setting deploymentInfo.qtPath to:"
                        << library.libraryDirectory;
            deploymentInfo.qtPath = library.libraryDirectory;
        }

        if (library.libraryName.contains("libQt")
            and library.libraryName.contains("Widgets" + qtLibInfix + ".so")) {
            deploymentInfo.requiresQtWidgetsLibrary = true;
        }

        if (library.libraryDirectory.startsWith(bundlePath)) {
            LogNormal() << library.libraryName << "already at target location";
        }

        if (library.rpathUsed.isEmpty() != true) {
            rpathsUsed << library.rpathUsed;
        }

        // Copy the library to the app bundle.
        const QString deployedBinaryPath = copyDylib(library, bundlePath);
        // Skip the rest if already was deployed.
        if (deployedBinaryPath.isNull())
            continue;

        runStrip(deployedBinaryPath);

        if (!library.rpathUsed.length()) {
            changeIdentification(library.deployedInstallName,
                                 QFileInfo(deployedBinaryPath).canonicalFilePath());
        }

        // Check for library dependencies
        QList<LibraryInfo> dependencies = getQtLibraries(deployedBinaryPath,
                                                         bundlePath,
                                                         rpathsUsed);

        foreach (LibraryInfo dependency, dependencies) {
            if (dependency.rpathUsed.isEmpty() != true) {
                rpathsUsed << dependency.rpathUsed;
            }

            // Deploy library if necessary.
            if (copiedLibraries.contains(dependency.libraryName) == false
                && libraries.contains(dependency) == false) {
                libraries.append(dependency);
            }
        }
    }
    deploymentInfo.deployedLibraries = copiedLibraries;

    deploymentInfo.rpathsUsed += rpathsUsed;

    return deploymentInfo;
}

static QString runQmake(const QString& command)
{
    QProcess process;
    process.setProcessEnvironment(systemEnvironment());
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    process.start(command, QIODevice::ReadOnly);
#else
    process.startCommand(command, QIODevice::ReadOnly);
#endif
    process.waitForFinished(-1);

    if (process.exitStatus() != QProcess::NormalExit) {
        LogError() << command << "crashed:" << process.readAllStandardError();
    } else if (process.exitCode() != 0) {
        LogError() << command << "exited with" << process.exitCode() << ":"
                   << process.readAllStandardError();
    }

    return process.readAllStandardOutput();
}

DeploymentInfo deployQtLibraries(const QString& appDirPath,
                                 const QStringList& additionalExecutables,
                                 const QString& qmake)
{
    AppDirInfo applicationBundle;

    applicationBundle.path = appDirPath;
    LogDebug() << "applicationBundle.path:" << applicationBundle.path;
    applicationBundle.binaryPath = appBinaryPath;
    LogDebug() << "applicationBundle.binaryPath:" << applicationBundle.binaryPath;

    // Find out whether Qt is a dependency of the application to be bundled
    LddInfo lddInfo = findDependencyInfo(appBinaryPath);

    if (qtDetected != 0) {
        // Determine the location of the Qt to be bundled
        LogDebug() << "Using qmake to determine the location of the Qt to be bundled";

        // Use the qmake executable passed in by the user:
        QString qmakePath = qmake;

        if (qmakePath.isEmpty()) {
            // Try to find qmake in the same path as the executable
            QString path = QCoreApplication::applicationDirPath();
            qmakePath = QStandardPaths::findExecutable("qmake", QStringList(path));
        }
        if (qmakePath.isEmpty()) {
            // Try to find a version specific qmake first
            // openSUSE has qmake for Qt 4 and qmake-qt5 for Qt 5
            // Qt 4 on Fedora comes with suffix -qt4
            // http://www.geopsy.org/wiki/index.php/Installing_Qt_binary_packages
            // Starting from Fedora 34, the package qt6-qtbase-devel provides
            // qmake-qt6
            qDebug() << "qmakePath 3=" << qmakePath;
            if (qtDetected == 6) {
                qmakePath = QStandardPaths::findExecutable("qmake-qt6");
                LogDebug() << "qmake 6";
            } else if (qtDetected == 5) {
                qmakePath = QStandardPaths::findExecutable("qmake-qt5");
                LogDebug() << "qmake 5";
            } else if (qtDetected == 4) {
                qmakePath = QStandardPaths::findExecutable("qmake-qt4");
                LogDebug() << "qmake 4";
            }

            if (qmakePath.isEmpty()) {
                // The upstream name of the binary is "qmake", for Qt 4 and Qt 5
                qmakePath = QStandardPaths::findExecutable("qmake");
            }
        }

        if (qmakePath.isEmpty()) {
            LogError() << "qmake not found on the $PATH";
            exit(1);
        }

        LogNormal() << "Using qmake: " << qmakePath;
        QString output = runQmake(qmakePath + " -query");
        LogDebug() << "-query output from qmake:" << output;

        QStringList outputLines
            = output.split("\n", QSTRING_SPLIT_BEHAVIOR_NAMESPACE::SkipEmptyParts);
        foreach (const QString& outputLine, outputLines) {
            int colonIndex = outputLine.indexOf(QLatin1Char(':'));
            if (colonIndex != -1) {
                QString name = outputLine.left(colonIndex);
                QString value = outputLine.mid(colonIndex + 1);
                qtToBeBundledInfo.insert(name, value);
            }
        }

        QString qtLibsPath = qtToBeBundledInfo.value("QT_INSTALL_LIBS");

        if (qtLibsPath.isEmpty() || !QFile::exists(qtLibsPath)) {
            LogError() << "Qt path could not be determined from qmake on the $PATH";
            LogError() << "Make sure you have the correct Qt on your $PATH";
            LogError() << "You can check this with qmake -v";
            exit(1);
        } else {
            LogDebug() << "Qt libs path determined from qmake:" << qtLibsPath;
            QString oldPath = lddEnvironment.value("LD_LIBRARY_PATH");
            QString newPath
                = qtLibsPath + ":"
                  + oldPath; // FIXME: If we use a ldd replacement, we still need to observe this path
            // FIXME: Directory layout might be different for system Qt; cannot assume lib/ to always be inside the Qt directory
            LogDebug() << "Changed LD_LIBRARY_PATH:" << newPath;
            lddEnvironment.insert("LD_LIBRARY_PATH", newPath);
        }
    }

    /* From now on let ldd exit if it doesn't find something */
    qtDetectionComplete = 1;

    QString libraryPath;
    if (fhsLikeMode == false) {
        libraryPath = QFileInfo(applicationBundle.binaryPath)
                          .dir()
                          .filePath("lib/" + bundleLibraryDirectory);
    } else {
        libraryPath = QFileInfo(applicationBundle.binaryPath)
                          .dir()
                          .filePath("../lib/" + bundleLibraryDirectory);
    }

    /* Make ldd detect pre-existing libraries in the AppDir.
    * TODO: Consider searching the AppDir for .so* files outside of libraryPath
    * and warning about them not being taken into consideration */
    QString oldPath = lddEnvironment.value("LD_LIBRARY_PATH");
    QString newPath
        = libraryPath + ":"
          + oldPath; // FIXME: If we use a ldd replacement, we still need to observe this path
    LogDebug() << "Changed LD_LIBRARY_PATH:" << newPath;
    lddEnvironment.insert("LD_LIBRARY_PATH", newPath);

    applicationBundle.libraryPaths = findAppLibraries(appDirPath);
    LogDebug() << "applicationBundle.libraryPaths:" << applicationBundle.libraryPaths;

    LogDebug() << "additionalExecutables:" << additionalExecutables;

    QStringList allBinaryPaths = QStringList() << applicationBundle.binaryPath
                                               << applicationBundle.libraryPaths
                                               << additionalExecutables;
    LogDebug() << "allBinaryPaths:" << allBinaryPaths;

    QSet<QString> allRPaths = getBinaryRPaths(applicationBundle.binaryPath, true);
    allRPaths.insert(QLibraryInfo::path(QLibraryInfo::LibrariesPath));
    LogDebug() << "allRPaths:" << allRPaths;

    QList<LibraryInfo> libraries = getQtLibrariesForPaths(allBinaryPaths,
                                                          appDirPath,
                                                          allRPaths);

    DeploymentInfo depInfo;
    if (libraries.isEmpty() && !alwaysOwerwriteEnabled) {
        LogWarning() << "Could not find any external Qt libraries to deploy in"
                     << appDirPath;
        LogWarning() << "Perhaps linuxdeployqt was already used on" << appDirPath
                     << "?";
        LogWarning() << "If so, you will need to rebuild" << appDirPath
                     << "before trying again.";
        LogWarning() << "Or ldd does not find the external Qt libraries but sees the "
                        "system ones.";
        LogWarning() << "If so, you will need to set LD_LIBRARY_PATH to the directory "
                        "containing the external Qt libraries before trying again.";
        LogWarning() << "FIXME: https://github.com/probonopd/linuxdeployqt/issues/2";
    } else {
        depInfo = deployQtLibraries(libraries,
                                    applicationBundle.path,
                                    allBinaryPaths,
                                    !additionalExecutables.isEmpty());
    }

    // The binaries given with -executable and -executable-dir are the caller's
    // own, like the application's binary, and are stripped like the plugins
    // linuxdeployqt deploys itself. That happens before their run path changes:
    // runStrip() leaves a binary alone once its run path starts with $ORIGIN,
    // because strip can break a binary that patchelf has rewritten.
    foreach (const QString& executable, additionalExecutables)
        runStrip(executable);

    foreach (const QString& executable,
             QStringList() << applicationBundle.binaryPath << additionalExecutables) {
        changeIdentification("$ORIGIN/"
                                 + QFileInfo(executable)
                                       .dir()
                                       .relativeFilePath(libraryPath),
                             QFileInfo(executable).canonicalFilePath());
    }

    return depInfo;
}

static void appendPluginToList(const QString pluginSourcePath,
                               const QString pluginName,
                               QStringList& pluginList)
{
    QStringList plugins = QDir(pluginSourcePath + "/" + pluginName)
                              .entryList(QStringList() << QStringLiteral("*.so"));
    foreach (const QString& plugin, plugins) {
        pluginList.append(pluginName + "/" + plugin);
    }
}

// All Qt 6 plugins are bases on windeployqt code for Qt 6.3.1, see
// https://github.com/qt/qtbase/blob/8483dcde90f40cdfd0a0ec4245b03610b46b6cae/src/tools/windeployqt/main.cpp#L835-L869
void deployPlugins(const AppDirInfo& appDirInfo,
                   const QString& pluginSourcePath,
                   const QString pluginDestinationPath,
                   DeploymentInfo deploymentInfo)
{
    LogNormal() << "Deploying plugins from" << pluginSourcePath;

    if (!pluginSourcePath.contains(deploymentInfo.pluginPath))
        return;

    // Plugin white list:
    QStringList pluginList;

    LogDebug() << "deploymentInfo.deployedLibraries before attempting to bundle "
                  "required plugins:"
               << deploymentInfo.deployedLibraries;

    // Platform plugin:
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5Gui")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6Gui")) {
        LogDebug() << "libQt5Gui/libQt6Gui detected";

        // The Wayland platform plugin, and of its own plugins what a desktop
        // app needs: the xdg-shell integration, which every desktop's
        // compositor speaks, the EGL integration, which OpenGL draws through,
        // and the window decorations, for a compositor that draws none, such as
        // GNOME's. Qt's other Wayland plugins serve embedded shells and Qt's
        // own compositor. Nothing of xcb is deployed, so the app runs on a
        // Wayland session and not on an X11 one. Qt 6.10 and later have one
        // platform plugin, libqwayland.so, and earlier ones the two below.
        const int pluginCountBefore = pluginList.size();
        const QStringList waylandPlugins
            = {"platforms/libqwayland.so",
               "platforms/libqwayland-generic.so",
               "platforms/libqwayland-egl.so",
               "wayland-shell-integration/libxdg-shell.so",
               "wayland-graphics-integration-client/libqt-plugin-wayland-egl.so"};
        foreach (const QString& plugin, waylandPlugins) {
            if (QFile::exists(pluginSourcePath + "/" + plugin))
                pluginList.append(plugin);
        }
        if (pluginList.size() == pluginCountBefore
            || !pluginList.at(pluginCountBefore).startsWith("platforms/")) {
            LogError() << "This Qt has no Wayland platform plugin in"
                       << pluginSourcePath + "/platforms"
                       << "and an app without one cannot open a window. Aborting.";
            exit(1);
        }
        appendPluginToList(pluginSourcePath, "wayland-decoration-client", pluginList);

        // Platform plugin contexts - apparently needed to enter special characters
        QStringList platformPluginContexts
            = QDir(pluginSourcePath + QStringLiteral("/platforminputcontexts"))
                  .entryList(QStringList() << QStringLiteral("*.so"));
        foreach (const QString& plugin, platformPluginContexts) {
            pluginList.append(QStringLiteral("platforminputcontexts/") + plugin);
        }
        // Platform themes - make Qt look more native e.g., on Gtk+ 3 (if available in Qt installation)
        // FIXME: Do not do this until we find a good way to do this without also deploying their dependencies
        // See https://github.com/probonopd/linuxdeployqt/issues/236
        /*
        QStringList platformThemes = QDir(pluginSourcePath +  QStringLiteral("/platformthemes")).entryList(QStringList() << QStringLiteral("*.so"));
        foreach (const QString &plugin, platformThemes) {
            pluginList.append(QStringLiteral("platformthemes/") + plugin);
        }
    */

        // Make the bundled application look good on, e.g., Xfce
        // Note: http://code.qt.io/qt/qtstyleplugins.git must be compiled (using libgtk2.0-dev)
        // https://askubuntu.com/a/910143
        // https://askubuntu.com/a/748186
        // This functionality used to come as part of Qt by default in earlier versions
        // At runtime, export QT_QPA_PLATFORMTHEME=gtk2 (Xfce does this itself)
        // NOTE: Commented out due to the issues linked at https://github.com/linuxdeploy/linuxdeploy-plugin-qt/issues/109
        /*
        QStringList extraQtPluginsAdded = { "platformthemes/libqgtk2.so", "styles/libqgtk2style.so" };
        foreach (const QString &plugin, extraQtPluginsAdded) {
            if (QFile::exists(pluginSourcePath + "/" + plugin)) {
                pluginList.append(plugin);
                LogDebug() << plugin << "appended";
            } else {
                LogWarning() <<"Plugin" << pluginSourcePath + "/" + plugin << "not found, skipping";
        }
        }
        */
        // Always bundle iconengines,imageformats
        // https://github.com/probonopd/linuxdeployqt/issues/82
        // https://github.com/probonopd/linuxdeployqt/issues/325
        // FIXME
        // The following does NOT work;
        // findDependencyInfo: "ldd: /usr/local/Qt-5.9.3/plugins/iconengines: not regular file"
        // pluginList.append("iconengines");
        // pluginList.append("imageformats");
        // TODO: Need to traverse the directories and add each contained plugin individually
        QStringList extraQtPluginDirs = {"iconengines", "imageformats"};
        foreach (const QString& plugin, extraQtPluginDirs) {
            QDir pluginDirectory(pluginSourcePath + "/" + plugin);
            if (pluginDirectory.exists()) {
                //If it is a plugin directory we will deploy the entire directory
                QStringList plugins = pluginDirectory.entryList(
                    QStringList() << QStringLiteral("*.so"));
                foreach (const QString& pluginFile, plugins) {
                    pluginList.append(plugin + "/" + pluginFile);
                    LogDebug() << plugin + "/" + pluginFile << "appended";
                }
            }
        }

        // Handle the Qt 6 specific plugins
        if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Gui")) {
            appendPluginToList(pluginSourcePath, "accessible", pluginList);
            appendPluginToList(pluginSourcePath, "virtualkeyboard", pluginList);
        }
    }

    // Also deploy plugins/iconengines/libqsvgicon.so whenever libQt5Svg.so.* is about to be deployed,
    // https://github.com/probonopd/linuxdeployqt/issues/36
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5Svg")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6Svg")) {
        pluginList.append(QStringLiteral("iconengines/libqsvgicon.so"));
    }

    // CUPS print support
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5PrintSupport")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6PrintSupport")) {
        appendPluginToList(pluginSourcePath, "printsupport", pluginList);
    }

    // Network
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5Network")) {
        appendPluginToList(pluginSourcePath, "bearer", pluginList);
    }
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Network")) {
        appendPluginToList(pluginSourcePath, "networkaccess", pluginList);
        appendPluginToList(pluginSourcePath, "networkinformation", pluginList);
        appendPluginToList(pluginSourcePath, "tls", pluginList);
    }

    // Sql plugins if QtSql library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5Sql")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6Sql")) {
        appendPluginToList(pluginSourcePath, "sqldrivers", pluginList);
    }

    // Positioning plugins if QtPositioning library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5Positioning")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6Positioning")) {
        appendPluginToList(pluginSourcePath, "position", pluginList);
    }

    // Multimedia plugins if QtMultimedia library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5Multimedia")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6Multimedia")) {
        appendPluginToList(pluginSourcePath, "audio", pluginList);
        appendPluginToList(pluginSourcePath, "mediaservice", pluginList);

        // This plugin is specific to Qt 6
        if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Multimedia")) {
            appendPluginToList(pluginSourcePath, "playlistformats", pluginList);
            appendPluginToList(pluginSourcePath, "multimedia", pluginList);
        }
    }

    // 3D plugins if Qt3D library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt63DRender")) {
        appendPluginToList(pluginSourcePath, "geometryloaders", pluginList);
        appendPluginToList(pluginSourcePath, "renderers", pluginList);
        appendPluginToList(pluginSourcePath, "renderplugins", pluginList);
        appendPluginToList(pluginSourcePath, "sceneparsers", pluginList);
    }

    // Sensors plugins if QtSensors library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Sensors")) {
        appendPluginToList(pluginSourcePath, "sensorgestures", pluginList);
        appendPluginToList(pluginSourcePath, "sensors", pluginList);
    }

    // CAN bus plugin if QtSerialBus library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6SerialBus")) {
        appendPluginToList(pluginSourcePath, "canbus", pluginList);
    }

    // Text to speech plugins if QtTextToSpeech library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6TextToSpeech")) {
        appendPluginToList(pluginSourcePath, "texttospeech", pluginList);
    }

    // Location plugins if QtLocation library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Location")) {
        appendPluginToList(pluginSourcePath, "geoservices", pluginList);
    }

    // Qt Quick plugins if QtQuick* libraries are in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Quick")) {
        appendPluginToList(pluginSourcePath, "qmltooling", pluginList);
        appendPluginToList(pluginSourcePath, "scenegraph", pluginList);
    }

    // Qt declarative plugins if QtDeclarative library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "Qt6Declarative")) {
        appendPluginToList(pluginSourcePath, "qml1tooling", pluginList);
    }

    // Gamepad plugins if QtGamepad library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6Gamepad")) {
        appendPluginToList(pluginSourcePath, "gamepads", pluginList);
    }

    // Web view plugins if QtWebView library is in use
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt6WebView")) {
        appendPluginToList(pluginSourcePath, "webview", pluginList);
    }

    QString sourcePath;
    QString destinationPath;

    // Qt WebEngine if libQt5WebEngineCore is in use
    // https://doc-snapshots.qt.io/qt5-5.7/qtwebengine-deploying.html
    // TODO: Rather than hardcode the source paths, somehow get them dynamically
    // from the Qt instance that is to be bundled (pull requests welcome!)
    // especially since stuff that is supposed to come from resources actually
    // seems to come in libexec in the upstream Qt binary distribution
    if (containsHowOften(deploymentInfo.deployedLibraries, "libQt5WebEngineCore")
        || containsHowOften(deploymentInfo.deployedLibraries, "libQt6WebEngineCore")) {
        // Find directories with needed files:
        QString qtLibexecPath = qtToBeBundledInfo.value("QT_INSTALL_LIBEXECS");
        QString qtDataPath = qtToBeBundledInfo.value("QT_INSTALL_DATA");
        QString qtTranslationsPath = qtToBeBundledInfo.value("QT_INSTALL_TRANSLATIONS");
        // create destination directories:
        QString dstLibexec;
        QString dstResources;
        QString dstTranslations;
        if (fhsLikeMode) {
            QFileInfo qfi(appDirInfo.binaryPath);
            QString qtTargetDir = qfi.absoluteDir().absolutePath() + "/../";
            dstLibexec = qtTargetDir + "/libexec";
            dstResources = qtTargetDir + "/resources";
            dstTranslations = qtTargetDir + "/translations";
        } else {
            dstLibexec = appDirInfo.path + "/libexec";
            dstResources = appDirInfo.path + "/resources";
            dstTranslations = appDirInfo.path + "/translations";
        }
        QDir().mkpath(dstLibexec);
        QDir().mkpath(dstResources);
        QDir().mkpath(dstTranslations);
        // WebEngine executable:
        sourcePath = QDir::cleanPath(qtLibexecPath + "/QtWebEngineProcess");
        destinationPath = QDir::cleanPath(dstLibexec + "/QtWebEngineProcess");
        copyFilePrintStatus(sourcePath, destinationPath);
        // put qt.conf file next to browser process so it can also make use of our local Qt resources
        createQtConfForQtWebEngineProcess(dstLibexec);
        // Resources:
        sourcePath = QDir::cleanPath(qtDataPath
                                     + "/resources/qtwebengine_resources.pak");
        destinationPath = QDir::cleanPath(dstResources + "/qtwebengine_resources.pak");
        copyFilePrintStatus(sourcePath, destinationPath);
        sourcePath = QDir::cleanPath(qtDataPath
                                     + "/resources/qtwebengine_devtools_resources.pak");
        destinationPath = QDir::cleanPath(dstResources
                                          + "/qtwebengine_devtools_resources.pak");
        copyFilePrintStatus(sourcePath, destinationPath);
        sourcePath = QDir::cleanPath(qtDataPath
                                     + "/resources/qtwebengine_resources_100p.pak");
        destinationPath = QDir::cleanPath(dstResources
                                          + "/qtwebengine_resources_100p.pak");
        copyFilePrintStatus(sourcePath, destinationPath);
        sourcePath = QDir::cleanPath(qtDataPath
                                     + "/resources/qtwebengine_resources_200p.pak");
        destinationPath = QDir::cleanPath(dstResources
                                          + "/qtwebengine_resources_200p.pak");
        copyFilePrintStatus(sourcePath, destinationPath);
        sourcePath = QDir::cleanPath(qtDataPath + "/resources/icudtl.dat");
        destinationPath = QDir::cleanPath(dstResources + "/icudtl.dat");
        copyFilePrintStatus(sourcePath, destinationPath);
        // Translations:
        sourcePath = QDir::cleanPath(qtTranslationsPath + "/qtwebengine_locales");
        destinationPath = QDir::cleanPath(dstTranslations + "/qtwebengine_locales");
        recursiveCopy(sourcePath, destinationPath);
    }

    if (!extraQtPlugins.isEmpty()) {
        LogNormal() << "Deploying extra plugins.";
        foreach (const QString& plugin, extraQtPlugins) {
            QDir pluginDirectory(pluginSourcePath + "/" + plugin);
            if (pluginDirectory.exists()) {
                //If it is a plugin directory we will deploy the entire directory
                QStringList plugins = pluginDirectory.entryList(
                    QStringList() << QStringLiteral("*.so"));
                foreach (const QString& pluginFile, plugins) {
                    pluginList.append(plugin + "/" + pluginFile);
                    LogDebug() << plugin + "/" + pluginFile << "appended";
                }
            } else {
                //If it isn't a directory we asume it is an explicit plugin and we will try to deploy that
                if (!pluginList.contains(plugin)) {
                    if (QFile::exists(pluginSourcePath + "/" + plugin)) {
                        pluginList.append(plugin);
                        LogDebug() << plugin << "appended";
                    } else {
                        LogWarning() << "The plugin" << pluginSourcePath + "/" + plugin
                                     << "could not be found. Please check spelling and "
                                        "try again!";
                    }
                } else {
                    LogDebug() << "The plugin" << plugin << "was already deployed.";
                }
            }
        }
    }

    LogNormal() << "pluginList after having detected hopefully all required plugins:"
                << pluginList;

    foreach (const QString& plugin, pluginList) {
        sourcePath = pluginSourcePath + "/" + plugin;
        destinationPath = pluginDestinationPath + "/" + plugin;
        if (!excludedLibraries.contains(QFileInfo(sourcePath).baseName())) {
            QDir dir;
            dir.mkpath(QFileInfo(destinationPath).path());
            QList<LibraryInfo> libraries = getQtLibraries(sourcePath,
                                                          appDirInfo.path,
                                                          deploymentInfo.rpathsUsed);
            LogDebug() << "Deploying plugin" << sourcePath;
            if (copyFilePrintStatus(sourcePath, destinationPath)) {
                runStrip(destinationPath);
                deployQtLibraries(libraries,
                                  appDirInfo.path,
                                  QStringList() << destinationPath,
                                  deploymentInfo.useLoaderPath);
                /* See whether this makes any difference */
                // Find out the relative path to the lib/ directory and set it as the rpath.
                // A plugin without libraries to deploy has no such directory to point to.
                if (!libraries.isEmpty()) {
                    QDir dir(destinationPath);
                    QString relativePath = dir.relativeFilePath(
                        appDirInfo.path + "/"
                        + libraries[0].libraryDestinationDirectory);
                    relativePath.remove(0, 3); // remove initial '../'
                    changeIdentification("$ORIGIN/" + relativePath,
                                         QFileInfo(destinationPath).canonicalFilePath());
                }
            }
            LogDebug() << "copyCopyrightFile:" << sourcePath;
            copyCopyrightFile(sourcePath);
        }
    }
}

void createQtConf(const QString& appDirPath)
{
    // See, https://doc.qt.io/qt-6/qt-conf.html#overriding-paths
    QByteArray contents = fhsLikeMode ? "[Paths]\nPrefix = ../"
                                      : "[Paths]\nPrefix = ./";
    QString filePath = appDirPath
                       + "/"; // Is picked up when placed next to the main executable
    QString fileName = QDir::cleanPath(appBinaryPath + "/../qt.conf");

    QDir().mkpath(filePath);

    QFile qtconf(fileName);
    if (qtconf.exists() && !alwaysOwerwriteEnabled) {
        LogWarning() << fileName << "already exists, will not overwrite.";
        return;
    }

    qtconf.open(QIODevice::WriteOnly);
    if (qtconf.write(contents) != -1) {
        LogNormal() << "Created configuration file:" << fileName;
    }
}

void createQtConfForQtWebEngineProcess(const QString& appDirPath)
{
    QByteArray contents = "[Paths]\n"
                          "Prefix = ../\n";
    QString filePath = appDirPath + "/";
    QString fileName = filePath + "qt.conf";

    QDir().mkpath(filePath);

    QFile qtconf(fileName);
    if (qtconf.exists() && !alwaysOwerwriteEnabled) {
        LogWarning() << fileName << "already exists, will not overwrite.";
        return;
    }

    qtconf.open(QIODevice::WriteOnly);
    if (qtconf.write(contents) != -1) {
        LogNormal() << "Created configuration file for Qt WebEngine process:"
                    << fileName;
        LogNormal() << "This file sets the prefix option to parent directory of "
                       "browser process executable";
    }
}

void deployPlugins(const QString& appDirPath, DeploymentInfo deploymentInfo)
{
    AppDirInfo applicationBundle;
    applicationBundle.path = appDirPath;
    applicationBundle.binaryPath = appBinaryPath;

    QString pluginDestinationPath;
    if (fhsLikeMode) {
        QFileInfo qfi(applicationBundle.binaryPath);
        QString qtTargetDir = qfi.absoluteDir().absolutePath() + "/../";
        pluginDestinationPath = qtTargetDir + "/plugins";
    } else {
        pluginDestinationPath = appDirPath + "/" + "plugins";
    }
    deployPlugins(applicationBundle,
                  deploymentInfo.pluginPath,
                  pluginDestinationPath,
                  deploymentInfo);
}

void deployQmlImport(const QString& appDirPath,
                     const QSet<QString>& rpaths,
                     const QString& importSourcePath,
                     const QString& importName)
{
    AppDirInfo applicationBundle;
    applicationBundle.path = appDirPath;
    applicationBundle.binaryPath = appBinaryPath;

    QString importDestinationPath;
    if (fhsLikeMode) {
        QFileInfo qfi(applicationBundle.binaryPath);
        QString qtTargetDir = qfi.absoluteDir().absolutePath() + "/../";
        importDestinationPath = qtTargetDir + "/qml/" + importName;
    } else {
        importDestinationPath = appDirPath + "/qml/" + importName;
    }

    // Skip already deployed imports. This can happen in cases like "QtQuick.Controls.Styles",
    // where deploying QtQuick.Controls will also deploy the "Styles" sub-import.
    // NOTE: this stops the deployment of certain imports if there is a folder in them, for example
    //       - if QtQuick.Controls.Styles is already there QtQuick.Controls is skipped
    //       - if QtQuick.Extras.Private is there QtQuick.Extras is skipped
    QDir destDir(importDestinationPath);
    if (destDir.exists()) {
        destDir.setFilter(QDir::Files | QDir::NoDotAndDotDot);
        if (destDir.entryInfoList().length() > 0)
            return;
    }

    recursiveCopyAndDeploy(appDirPath, rpaths, importSourcePath, importDestinationPath);
}

// Scan qml files in qmldirs for import statements, deploy used imports from Qml2ImportsPath to ./qml.
bool deployQmlImports(const QString& appDirPath,
                      DeploymentInfo deploymentInfo,
                      QStringList& qmlDirs,
                      QStringList& qmlImportPaths)
{
    if (!qtDetected) {
        LogDebug() << "Skipping QML imports since no Qt detected";
        return false;
    }

    LogNormal() << "";
    LogNormal() << "Deploying QML imports ";
    LogNormal() << "Application QML file path(s) is" << qmlDirs;
    LogNormal() << "QML module search path(s) is" << qmlImportPaths;

    // Use qmlimportscanner from QLibraryInfo::BinariesPath
    QString qmlImportScannerPath = QDir::cleanPath(
                                       qtToBeBundledInfo.value("QT_INSTALL_BINS"))
                                   + "/qmlimportscanner";
    LogDebug() << "Looking for qmlimportscanner at" << qmlImportScannerPath;

    // The location of qmlimportscanner has changed starting from Qt 6
    if (!QFile(qmlImportScannerPath).exists()) {
        qmlImportScannerPath = QDir::cleanPath(
                                   qtToBeBundledInfo.value("QT_INSTALL_LIBEXECS"))
                               + "/qmlimportscanner";
        LogDebug() << "Fallback, looking for Qt 6 qmlimportscanner at"
                   << qmlImportScannerPath;
    }

    // Fallback: Look relative to the linuxdeployqt binary
    if (!QFile(qmlImportScannerPath).exists()) {
        qmlImportScannerPath = QCoreApplication::applicationDirPath()
                               + "/qmlimportscanner";
        LogDebug() << "Fallback, looking for qmlimportscanner at"
                   << qmlImportScannerPath;
    }

    // Verify that we found a qmlimportscanner binary
    if (!QFile(qmlImportScannerPath).exists()) {
        LogError() << "qmlimportscanner not found at" << qmlImportScannerPath;
        LogError() << "Please install it if you want to bundle QML based applications.";
        return true;
    }

    // build argument list for qmlimportsanner: "-rootPath foo/ -rootPath bar/ -importPath path/to/qt/qml"
    // ("rootPath" points to a directory containing app qml, "importPath" is where the Qt imports are installed)
    QStringList argumentList;
    foreach (const QString& qmlDir, qmlDirs) {
        argumentList.append("-rootPath");
        argumentList.append(qmlDir);
    }

    foreach (const QString& importPath, qmlImportPaths) {
        argumentList.append("-importPath");
        argumentList.append(importPath);
    }

    argumentList.append("-importPath");
    argumentList.append(qtToBeBundledInfo.value("QT_INSTALL_QML"));

    LogDebug() << "qmlImportsPath (QT_INSTALL_QML):"
               << qtToBeBundledInfo.value("QT_INSTALL_QML");

    // run qmlimportscanner
    QProcess qmlImportScanner;
    qmlImportScanner.setProcessEnvironment(systemEnvironment());
    LogDebug() << qmlImportScannerPath << argumentList;
    qmlImportScanner.start(qmlImportScannerPath, argumentList);
    if (!qmlImportScanner.waitForStarted()) {
        LogError() << "Could not start qmlimportscanner. Process error is"
                   << qmlImportScanner.errorString();
        return false;
    }
    qmlImportScanner.waitForFinished(-1);

    // log qmlimportscanner errors
    qmlImportScanner.setReadChannel(QProcess::StandardError);
    QByteArray errors = qmlImportScanner.readAll();
    if (!errors.isEmpty()) {
        LogWarning() << "QML file parse error (deployment will continue):";
        LogWarning() << errors;
    }

    // parse qmlimportscanner json
    qmlImportScanner.setReadChannel(QProcess::StandardOutput);
    QByteArray json = qmlImportScanner.readAll();
    QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray()) {
        LogError() << "qmlimportscanner output error. Expected json array, got:";
        LogError() << json;
        return false;
    }

    bool qtQuickContolsInUse = false; // condition for QtQuick.PrivateWidgets below

    // deploy each import
    foreach (const QJsonValue& importValue, doc.array()) {
        if (!importValue.isObject())
            continue;

        QJsonObject import = importValue.toObject();
        QString name = import["name"].toString();
        QString path = import["path"].toString();
        QString type = import["type"].toString();

        if (import["name"].toString() == "QtQuick.Controls")
            qtQuickContolsInUse = true;

        LogNormal() << "Deploying QML import" << name;
        LogDebug() << "path:" << path;
        LogDebug() << "type:" << type;

        // Skip imports with missing info - path will be empty if the import is not found.
        if (name.isEmpty() || path.isEmpty()) {
            LogNormal() << "  Skip import: name or path is empty";
            LogNormal() << "";
            continue;
        }

        // Deploy module imports only, skip directory (local/remote) and js imports. These
        // should be deployed as a part of the application build.
        if (type != QStringLiteral("module")) {
            LogNormal() << "  Skip non-module import";
            LogNormal() << "";
            continue;
        }

        // Create the destination path from the name
        // and version (grabbed from the source path)
        // ### let qmlimportscanner provide this.
        name.replace(QLatin1Char('.'), QLatin1Char('/'));
        int secondTolast = path.length() - 2;
        QString version = path.mid(secondTolast);
        if (version.startsWith(QLatin1Char('.')))
            name.append(version);

        deployQmlImport(appDirPath, deploymentInfo.rpathsUsed, path, name);
        LogNormal() << "";
    }

    // Special case:
    // Use of QtQuick/PrivateWidgets is not discoverable at deploy-time.
    // Recreate the run-time logic here as best as we can - deploy it iff
    //      1) QtWidgets library is used
    //      2) QtQuick.Controls is used
    // The intended failure mode is that libwidgetsplugin.dylib will be present
    // in the app bundle but not used at run-time.
    if (deploymentInfo.requiresQtWidgetsLibrary && qtQuickContolsInUse) {
        LogNormal() << "Deploying QML import QtQuick/PrivateWidgets";
        QString name = "QtQuick/PrivateWidgets";
        QString path = qtToBeBundledInfo.value("QT_INSTALL_QML") + QLatin1Char('/')
                       + name;
        deployQmlImport(appDirPath, deploymentInfo.rpathsUsed, path, name);
        LogNormal() << "";
    }
    return true;
}

void changeQtLibraries(const QList<LibraryInfo> /*libraries*/,
                       const QStringList& binaryPaths,
                       const QString& absoluteQtPath)
{
    LogNormal() << "Changing" << binaryPaths << "to link against";
    LogNormal() << "Qt in" << absoluteQtPath;
    // QString finalQtPath = absoluteQtPath;

    // finalQtPath += "/lib/";

    // foreach (LibraryInfo library, libraries) {
    //     const QString oldBinaryId = library.installName;
    //     const QString newBinaryId = finalQtPath + library.libraryName
    //                                 + library.binaryPath;
    // }
}

void changeQtLibraries(const QString appPath, const QString& qtPath)
{
    const QStringList libraryPaths = findAppLibraries(appPath);
    const QList<LibraryInfo> libraries
        = getQtLibrariesForPaths(QStringList() << appBinaryPath << libraryPaths,
                                 appPath,
                                 getBinaryRPaths(appBinaryPath, true));
    if (libraries.isEmpty()) {
        LogWarning() << "Could not find any _external_ Qt libraries to change in"
                     << appPath;
        return;
    } else {
        const QString absoluteQtPath = QDir(qtPath).absolutePath();
        changeQtLibraries(libraries,
                          QStringList() << appBinaryPath << libraryPaths,
                          absoluteQtPath);
    }
}

bool checkAppImagePrerequisites(const QString& appDirPath)
{
    if (fhsLikeMode == true) {
        /* In FHS-like mode, we assume that there will be a desktop file
         * and icon file that appimagetool will be able to pick up */
        return true;
    }

    QDirIterator iter(appDirPath,
                      QStringList() << QString::fromLatin1("*.desktop"),
                      QDir::Files,
                      QDirIterator::Subdirectories);
    if (!iter.hasNext()) {
        LogWarning() << "Desktop file missing, creating a default one (you will "
                        "probably want to edit it)";
        QFile file(appDirPath + "/default.desktop");
        file.open(QIODevice::WriteOnly | QIODevice::Text);
        QTextStream out(&file);
        out << "[Desktop Entry]\n";
        out << "Type=Application\n";
        out << "Name=Application\n";
        out << "Exec=AppRun %F\n";
        out << "Icon=default\n";
        out << "Comment=Edit this default file\n";
        out << "Terminal=true\n";
        file.close();
    }

    // TODO: Compare whether the icon filename matches the Icon= entry without ending in the *.desktop file above
    QDirIterator iter2(appDirPath,
                       QStringList() << QString::fromLatin1("*.png"),
                       QDir::Files,
                       QDirIterator::Subdirectories);
    if (!iter2.hasNext()) {
        LogWarning() << "Icon file missing, creating an empty one (you will probably "
                        "want to replace it)";
        QFile file2(appDirPath + "/default.png");
        file2.open(QIODevice::WriteOnly);
        file2.close();
    }
    return true;
}

/*
    Bundles the C++ runtime, libstdc++.so.6 and libgcc_s.so.1, so that the app
    also runs on systems whose own runtime is older than this machine's.

    Each library is copied from where the deployed binaries find it on this
    machine into usr/optional/libstdc++/ or usr/optional/libgcc_s/. No RPATH
    points there, so nothing loads the copies by default. At startup AppRun runs
    usr/optional/checkrt, which names the copies that are newer than the
    system's own, and puts their directories in front of LD_LIBRARY_PATH. A
    process can load only one copy of each library, and a newer copy runs
    everything built for an older one, so the newer of the two is always the
    right one. An older bundled copy would break the system libraries that get
    loaded into the app, such as GPU drivers, when they need the system's newer
    runtime.

    With -max-glibc, a copy that needs a newer glibc than that is left out.
    checkrt loads a copy only on a system whose own runtime is older, and such
    a system may have no more than that glibc: the copy could not load there and
    would stop the app, which the system's own runtime would have run.
*/
static bool needsGlibcAbove(const QString& path,
                            const QVersionNumber& limit,
                            QVersionNumber* need);

void deployCxxRuntime(const QString& appDirPath,
                      const QStringList& binaryPaths,
                      const QVersionNumber& maxGlibc)
{
    struct Runtime
    {
        QString fileName;
        QString directory;
    };
    const QList<Runtime> runtimes{{"libstdc++.so.6", "libstdc++"},
                                  {"libgcc_s.so.1", "libgcc_s"}};

    // ldd reports the copy each binary resolves to on this machine, as it did
    // for every other library during the deployment.
    QMap<QString, QString> lddPaths;
    for (const QString& binaryPath : binaryPaths) {
        for (const DylibInfo& dependency : findDependencyInfo(binaryPath).dependencies) {
            const QString fileName = QFileInfo(dependency.binaryPath).fileName();
            if (!lddPaths.contains(fileName))
                lddPaths.insert(fileName, dependency.binaryPath);
        }
        if (lddPaths.contains(runtimes[0].fileName)
            && lddPaths.contains(runtimes[1].fileName))
            break;
    }

    const QString appDirCanonicalPath = QDir(appDirPath).canonicalPath() + "/";
    const QString optionalPath = appDirPath + "/usr/optional";
    bool bundled = false;
    for (const Runtime& runtime : runtimes) {
        const QString lddPath = lddPaths.value(runtime.fileName);
        const QString sourcePath = QFileInfo(lddPath).canonicalFilePath();
        if (sourcePath.isEmpty()) {
            LogNormal() << "Not bundling" << runtime.fileName
                        << "because no deployed binary uses it";
            continue;
        }
        if (sourcePath.startsWith(appDirCanonicalPath)) {
            LogWarning() << runtime.fileName << "is already inside the AppDir at"
                         << sourcePath << "so it is not bundled in usr/optional";
            continue;
        }

        // Always replace the copy, which may be left from a run on an older
        // runtime.
        const QString destinationDirectory = optionalPath + "/" + runtime.directory;
        const QString destinationPath = destinationDirectory + "/" + runtime.fileName;
        QFile::remove(destinationPath);

        // Rocky Linux 9's libgcc_s.so.1 is such a copy: it calls
        // _dl_find_object@GLIBC_2.35, which Red Hat added to the glibc 2.34 of
        // RHEL 9 and which glibc itself has only from 2.35 on.
        QVersionNumber need;
        if (!maxGlibc.isNull() && needsGlibcAbove(sourcePath, maxGlibc, &need)) {
            LogNormal() << qUtf8Printable(
                QStringLiteral("Not bundling %1, since it needs glibc %2, above %3, "
                               "and a system with glibc %3 could not load it")
                    .arg(sourcePath, need.toString(), maxGlibc.toString()));
            continue;
        }

        QDir().mkpath(destinationDirectory);
        if (!QFile::copy(sourcePath, destinationPath)
            || !QFile::setPermissions(destinationPath,
                                      QFile::ReadOwner | QFile::WriteOwner
                                          | QFile::ReadGroup | QFile::ReadOther)) {
            LogError() << "Could not copy" << sourcePath << "to" << destinationPath;
            continue;
        }
        LogNormal() << "Bundled the C++ runtime" << sourcePath << "as"
                    << destinationPath;
        copyCopyrightFile(lddPath);
        bundled = true;
    }
    if (!bundled)
        return;

    const QString checkrtPath = optionalPath + "/checkrt";
    QFile::remove(checkrtPath);
    if (!QFile::copy(":/assets/checkrt", checkrtPath)
        || !QFile::setPermissions(checkrtPath,
                                  QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                                      | QFile::ReadGroup | QFile::ExeGroup
                                      | QFile::ReadOther | QFile::ExeOther)) {
        LogError() << "Could not write" << checkrtPath
                   << "so the bundled C++ runtime will never be used";
        return;
    }

    // linuxdeployqt's own AppRun runs checkrt, but an AppRun the AppDir already
    // had is kept as it is and may not.
    QFile appRun(appDirPath + "/AppRun");
    if (!appRun.open(QIODevice::ReadOnly)
        || !appRun.readAll().contains("usr/optional/checkrt")) {
        LogWarning() << "AppRun does not run usr/optional/checkrt, so the bundled "
                        "C++ runtime will never be used.";
        LogWarning() << "Delete AppRun to let linuxdeployqt write its own, or run "
                        "checkrt from it as linuxdeployqt's AppRun does.";
    }
}

/*
    Gives the program that a desktop file's Exec key starts, read as the Desktop
    Entry Specification says: the key's value in the [Desktop Entry] group, with
    the escapes of a string value, \s, \n, \t, \r and \\, first replaced, then
    its first argument, which may be quoted with double quotes, inside which
    \", \`, \$ and \\ stand for the character after the backslash, and in which
    %% stands for a percent sign. Splitting the value at its first space instead
    left the quotes in and cut a quoted name with a space in two. Gives an empty
    string when the file has no Exec key there.
*/
QString desktopExecProgram(const QString& desktopFilePath)
{
    QFile file(desktopFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    QString value;
    bool inDesktopEntry = false;
    bool found = false;
    while (!file.atEnd() && !found) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith('[')) {
            inDesktopEntry = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        const int equals = line.indexOf('=');
        if (inDesktopEntry && equals > 0
            && line.left(equals).trimmed() == QLatin1String("Exec")) {
            value = line.mid(equals + 1).trimmed();
            found = true;
        }
    }

    QString unescaped;
    for (int i = 0; i < value.size(); ++i) {
        if (value.at(i) == '\\' && i + 1 < value.size()) {
            const QChar next = value.at(++i);
            if (next == 's') {
                unescaped += ' ';
            } else if (next == 'n') {
                unescaped += '\n';
            } else if (next == 't') {
                unescaped += '\t';
            } else if (next == 'r') {
                unescaped += '\r';
            } else if (next == '\\') {
                unescaped += '\\';
            } else {
                unescaped += '\\';
                unescaped += next;
            }
        } else {
            unescaped += value.at(i);
        }
    }

    QString program;
    if (unescaped.startsWith('"')) {
        for (int i = 1; i < unescaped.size() && unescaped.at(i) != '"'; ++i) {
            if (unescaped.at(i) == '\\' && i + 1 < unescaped.size()
                && QStringLiteral("\"`$\\").contains(unescaped.at(i + 1))) {
                ++i;
            }
            program += unescaped.at(i);
        }
    } else {
        for (int i = 0; i < unescaped.size() && unescaped.at(i) != ' '; ++i) {
            program += unescaped.at(i);
        }
    }
    program.replace(QStringLiteral("%%"), QStringLiteral("%"));
    return program;
}

/* Gives text quoted for a POSIX shell: in single quotes, with a single quote
   itself written as '\'' */
QString shellQuoted(const QString& text)
{
    QString quoted = text;
    quoted.replace(QStringLiteral("'"), QStringLiteral("'\\''"));
    return QStringLiteral("'") + quoted + QStringLiteral("'");
}

int createAppImage(const QString& appDirPath, const QString& appImageOutputPath)
{
    QStringList arguments{"-v", appDirPath, "-n"};
    if (!updateInformation.isEmpty())
        arguments << "-u" << updateInformation;

    // linuxdeployqt carries the AppImage runtime beside itself, the one its
    // build pins. Without --runtime-file, appimagetool downloads a runtime from
    // the network on every run and checks nothing about it.
    // APPIMAGETOOL_RUNTIME_FILE in the environment names another runtime to
    // pack with. linuxdeployqt hands that file over itself, because the
    // appimagetool it carries, 1.9.1, does not read the variable.
    QString runtimeFile = qEnvironmentVariable("APPIMAGETOOL_RUNTIME_FILE");
    if (!runtimeFile.isEmpty() && !QFile::exists(runtimeFile)) {
        LogError() << "APPIMAGETOOL_RUNTIME_FILE names a file that does not exist:"
                   << runtimeFile << "\n";
        return EXIT_FAILURE;
    }
    if (runtimeFile.isEmpty())
        runtimeFile = QCoreApplication::applicationDirPath() + "/appimage-runtime";
    if (QFile::exists(runtimeFile))
        arguments << "--runtime-file" << runtimeFile;
    if (!appImageOutputPath.isEmpty())
        arguments << appImageOutputPath;

    const QString appImageTool = QStandardPaths::findExecutable("appimagetool");
    if (appImageTool.isEmpty()) {
        LogError() << "Could not find appimagetool\n";
        return EXIT_FAILURE;
    }

    LogNormal() << appImageTool << arguments;
    QProcess process;
    process.setProcessChannelMode(QProcess::ForwardedChannels);
    process.start(appImageTool, arguments);
    if (!process.waitForStarted()) {
        LogError() << "Could not start appimagetool:" << process.errorString() << "\n";
        return EXIT_FAILURE;
    }
    process.waitForFinished(-1);
    if (process.exitStatus() != QProcess::NormalExit) {
        LogError() << "appimagetool crashed\n";
        return EXIT_FAILURE;
    }

    LogNormal() << "appimagetool exited with" << process.exitCode();
    return process.exitCode();
}

void findUsedModules(DeploymentInfo& info)
{
    LogDebug() << "Creating mask of used modules";

    const QStringList& libraries = info.deployedLibraries;

    for (size_t i = 0; i < qtModuleEntriesCount; ++i) {
        QtModuleEntry& entry = qtModuleEntries[i];
        const QString name = QLatin1String(qtModuleEntries[i].libraryName);

        bool found = false;
        foreach (const QString& library, libraries) {
            if (library.contains(name, Qt::CaseInsensitive)) {
                LogDebug() << "Found dependency:" << name;
                found = true;
                break;
            }
        }

        if (found) {
            info.usedModulesMask |= entry.module;
        }
    }
}

void deployTranslations(const QString& appDirPath, quint64 usedQtModules)
{
    LogDebug() << "Deploying translations...";
    QString qtTranslationsPath = qtToBeBundledInfo.value("QT_INSTALL_TRANSLATIONS");
    if (qtTranslationsPath.isEmpty() || !QFile::exists(qtTranslationsPath)) {
        LogDebug() << "Qt translations path could not be determined, maybe there are "
                      "no translations?";
        return;
    }

    QString translationsDirPath;
    if (!fhsLikeMode) {
        translationsDirPath = appDirPath + QStringLiteral("/translations");
    } else {
        // TODO: refactor this global variables hack
        QFileInfo appBinaryFI(appBinaryPath);
        QString appRoot = appBinaryFI.absoluteDir().absolutePath() + "/../";
        translationsDirPath = appRoot + QStringLiteral("/translations");
    }

    LogNormal() << "Using" << translationsDirPath
                << "as translations directory for App";
    LogNormal() << "Using" << qtTranslationsPath << " to search for Qt translations";

    QFileInfo fi(translationsDirPath);
    if (!fi.isDir()) {
        if (!QDir().mkpath(translationsDirPath)) {
            LogError() << "Failed to create translations directory";
        }
    } else {
        LogDebug() << "Translations directory already exists";
    }

    if (!deployTranslations(qtTranslationsPath, translationsDirPath, usedQtModules)) {
        LogError() << "Failed to copy translations";
    }
}

QStringList translationNameFilters(quint64 modules, const QString& prefix)
{
    QStringList result;
    for (size_t i = 0; i < qtModuleEntriesCount; ++i) {
        if ((qtModuleEntries[i].module & modules) && qtModuleEntries[i].translation) {
            const QString name = QLatin1String(qtModuleEntries[i].translation)
                                 + QLatin1Char('_') + prefix + QStringLiteral(".qm");
            if (!result.contains(name))
                result.push_back(name);
        }
    }
    LogDebug() << "Translation name filters:" << result;
    return result;
}

bool deployTranslations(const QString& sourcePath,
                        const QString& target,
                        quint64 usedQtModules)
{
    LogDebug() << "Translations target is" << target;

    // Find available languages prefixes by checking on qtbase.
    QStringList prefixes;
    QDir sourceDir(sourcePath);
    const QStringList qmFilter = QStringList(QStringLiteral("qt*.qm"));
    foreach (QString qmFile, sourceDir.entryList(qmFilter)) {
        qmFile.chop(3);
        qmFile.remove(0, 7);
        prefixes.push_back(qmFile);
    }
    if (prefixes.isEmpty()) {
        LogError() << "Could not find any translations in " << sourcePath
                   << " (developer build?)";
        return true;
    }
    // Run lconvert to concatenate all files into a single named "qt_<prefix>.qm" in the application folder
    // Use QT_INSTALL_TRANSLATIONS as working directory to keep the command line short.
    const QString absoluteTarget = QFileInfo(target).absoluteFilePath();

    QString lconvertPath = QDir::cleanPath(qtToBeBundledInfo.value("QT_INSTALL_BINS"))
                           + "/lconvert";
    LogDebug() << "Looking for lconvert at" << lconvertPath;

    // Fallback: Look relative to the linuxdeployqt binary
    if (!QFile(lconvertPath).exists()) {
        lconvertPath = QCoreApplication::applicationDirPath() + "/lconvert";
        LogDebug() << "Fallback, looking for lconvert at" << lconvertPath;
    }

    // Verify that we found a lconvert binary
    if (!QFile(lconvertPath).exists()) {
        LogError() << "lconvert not found at" << lconvertPath;
        return false;
    }

    LogNormal() << "Found lconvert at" << lconvertPath;

    QStringList arguments;
    foreach (const QString& prefix, prefixes) {
        arguments.clear();
        const QString targetFile = QStringLiteral("qt_") + prefix
                                   + QStringLiteral(".qm");
        arguments.append(QStringLiteral("-o"));
        const QString currentTargetFile = absoluteTarget + QLatin1Char('/')
                                          + targetFile;
        arguments.append(currentTargetFile);

        foreach (const QFileInfo& qmFileInfo,
                 sourceDir.entryInfoList(translationNameFilters(usedQtModules, prefix)))
            arguments.append(qmFileInfo.absoluteFilePath());

        LogNormal() << "Creating " << currentTargetFile << "...";
        LogDebug() << "lconvert arguments:" << arguments;

        QProcess lconvert;
        lconvert.setProcessEnvironment(systemEnvironment());
        lconvert.start(lconvertPath, arguments);
        lconvert.waitForFinished(-1);

        if (lconvert.exitStatus() != QProcess::NormalExit) {
            LogError() << "Fail in lconvert on file" << currentTargetFile;
        }
    } // for prefixes.
    return true;
}

/* What one ELF file needs of glibc: the highest GLIBC_ version it names, and
   each dynamic symbol that needs a version above the limit, with that
   version. */
struct GlibcNeeds
{
    QVersionNumber highest;
    QMap<QByteArray, QVersionNumber> symbolsAbove;
};

/* Copies a structure out of the mapped file, or gives false when it does not
   lie wholly inside the file. memcpy also avoids reading a misaligned
   structure in place. */
template <typename T>
static bool readElfStruct(const uchar* data, quint64 size, quint64 offset, T* result)
{
    if (offset > size || sizeof(T) > size - offset) {
        return false;
    }
    std::memcpy(result, data + offset, sizeof(T));
    return true;
}

/* Gives the string at the given offset of a string table section, or an empty
   one when the offset or the section lies outside the file. */
static QByteArray elfString(const uchar* data,
                            quint64 size,
                            const Elf64_Shdr& table,
                            quint64 offset)
{
    if (table.sh_offset > size || table.sh_size > size - table.sh_offset
        || offset >= table.sh_size) {
        return QByteArray();
    }
    const char* start = reinterpret_cast<const char*>(data + table.sh_offset + offset);
    return QByteArray(start, qsizetype(qstrnlen(start, table.sh_size - offset)));
}

/* Gives the version of a name such as GLIBC_2.34 or GLIBC_2.2.5, or a null
   version for any other name, GLIBC_PRIVATE among them. */
static QVersionNumber glibcVersionOf(const QByteArray& name)
{
    static const QRegularExpression pattern(
        QStringLiteral("^GLIBC_([0-9]+\\.[0-9]+(\\.[0-9]+)?)$"));
    const QRegularExpressionMatch match = pattern.match(QString::fromLatin1(name));
    return match.hasMatch() ? QVersionNumber::fromString(match.captured(1))
                            : QVersionNumber();
}

/* Tells whether a version is above the limit by its first two numbers alone,
   so that GLIBC_2.2.5 counts as 2.2. */
static bool isAboveGlibc(const QVersionNumber& version, const QVersionNumber& limit)
{
    return QVersionNumber(version.majorVersion(), version.minorVersion()) > limit;
}

/* Reads the glibc versions that a 64-bit little-endian ELF file needs, from
   its own version tables, with no outside program. The version needs section
   (.gnu.version_r) lists each library the file needs and, under it, the
   versions it needs of that library, each with an index. The version symbol
   section (.gnu.version) gives each dynamic symbol (.dynsym) one of those
   indexes. Gives false for a file that is not such an ELF file. */
static bool readGlibcNeeds(const QString& path,
                           const QVersionNumber& limit,
                           GlibcNeeds* needs)
{
    if (QSysInfo::ByteOrder != QSysInfo::LittleEndian) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    // The header is read first, so that a large file that is not an ELF file
    // is never mapped.
    Elf64_Ehdr header;
    if (file.read(reinterpret_cast<char*>(&header), sizeof(header)) != sizeof(header)
        || std::memcmp(header.e_ident, ELFMAG, SELFMAG) != 0
        || header.e_ident[EI_CLASS] != ELFCLASS64
        || header.e_ident[EI_DATA] != ELFDATA2LSB) {
        return false;
    }
    if (header.e_shoff == 0 || header.e_shentsize != sizeof(Elf64_Shdr)) {
        return true;
    }

    const quint64 size = quint64(file.size());
    const uchar* data = file.map(0, file.size());
    if (data == nullptr) {
        LogDebug() << "Could not map" << path << "to read its glibc needs";
        return false;
    }

    // A file with very many sections keeps their count in the first section
    // header instead.
    quint64 sectionCount = header.e_shnum;
    Elf64_Shdr section;
    if (sectionCount == 0) {
        if (!readElfStruct(data, size, header.e_shoff, &section)) {
            return true;
        }
        sectionCount = section.sh_size;
    }
    QList<Elf64_Shdr> sections;
    for (quint64 i = 0; i < sectionCount; ++i) {
        if (!readElfStruct(data,
                           size,
                           header.e_shoff + i * sizeof(Elf64_Shdr),
                           &section)) {
            return true;
        }
        sections.append(section);
    }

    const auto linked = [&sections](const Elf64_Shdr& from, Elf64_Shdr* to) {
        if (from.sh_link >= quint64(sections.size())) {
            return false;
        }
        *to = sections.at(from.sh_link);
        return true;
    };

    // The glibc version behind each version index the file needs
    QHash<quint16, QVersionNumber> glibcByIndex;
    Elf64_Shdr versionSymbols{};
    bool hasVersionSymbols = false;
    for (const Elf64_Shdr& current : std::as_const(sections)) {
        if (current.sh_type == SHT_GNU_versym) {
            versionSymbols = current;
            hasVersionSymbols = true;
        }
        Elf64_Shdr strings;
        if (current.sh_type != SHT_GNU_verneed || !linked(current, &strings)) {
            continue;
        }
        const quint64 end = current.sh_offset + current.sh_size;
        quint64 needOffset = current.sh_offset;
        Elf64_Verneed need;
        while (needOffset < end && readElfStruct(data, size, needOffset, &need)) {
            quint64 auxOffset = needOffset + need.vn_aux;
            Elf64_Vernaux aux;
            for (Elf64_Half i = 0; i < need.vn_cnt && auxOffset < end
                                   && readElfStruct(data, size, auxOffset, &aux);
                 ++i) {
                const QVersionNumber version = glibcVersionOf(
                    elfString(data, size, strings, aux.vna_name));
                if (!version.isNull()) {
                    glibcByIndex.insert(aux.vna_other & 0x7fff, version);
                    if (version > needs->highest) {
                        needs->highest = version;
                    }
                }
                if (aux.vna_next == 0) {
                    break;
                }
                auxOffset += aux.vna_next;
            }
            if (need.vn_next == 0) {
                break;
            }
            needOffset += need.vn_next;
        }
    }

    const bool anyAbove = std::any_of(glibcByIndex.cbegin(),
                                      glibcByIndex.cend(),
                                      [&limit](const QVersionNumber& version) {
                                          return isAboveGlibc(version, limit);
                                      });
    Elf64_Shdr symbols;
    Elf64_Shdr symbolNames;
    if (!anyAbove || !hasVersionSymbols || !linked(versionSymbols, &symbols)
        || !linked(symbols, &symbolNames)) {
        return true;
    }

    // The version symbol section has one index for each dynamic symbol, in
    // the same order. The top bit only marks a hidden symbol.
    const quint64 symbolCount = std::min<quint64>(symbols.sh_size / sizeof(Elf64_Sym),
                                                  versionSymbols.sh_size
                                                      / sizeof(Elf64_Half));
    for (quint64 i = 0; i < symbolCount; ++i) {
        Elf64_Half index;
        Elf64_Sym symbol;
        if (!readElfStruct(data,
                           size,
                           versionSymbols.sh_offset + i * sizeof(index),
                           &index)
            || !readElfStruct(data,
                              size,
                              symbols.sh_offset + i * sizeof(Elf64_Sym),
                              &symbol)) {
            break;
        }
        const QVersionNumber version = glibcByIndex.value(index & 0x7fff);
        if (version.isNull() || !isAboveGlibc(version, limit)) {
            continue;
        }
        const QByteArray name = elfString(data, size, symbolNames, symbol.st_name);
        if (!name.isEmpty()) {
            needs->symbolsAbove.insert(name, version);
        }
    }
    return true;
}

/* Tells whether an ELF file needs a glibc above the limit, and gives the
   highest version it needs. A file that is no such ELF file needs none. */
static bool needsGlibcAbove(const QString& path,
                            const QVersionNumber& limit,
                            QVersionNumber* need)
{
    GlibcNeeds needs;
    if (!readGlibcNeeds(path, limit, &needs) || needs.highest.isNull()) {
        return false;
    }
    *need = needs.highest;
    return isAboveGlibc(needs.highest, limit);
}

/* Warns about every ELF file in the AppDir that needs a glibc above
   maxGlibc, with the functions that need it, and ends with one line about
   the whole AppDir. The files are found by their content, so a library, a
   plugin and a program are all checked. Symbolic links are skipped, since the
   file they point to is checked under its own name. */
void checkGlibcNeeds(const QString& appDirPath, const QVersionNumber& maxGlibc)
{
    const QString limit = maxGlibc.toString();
    QStringList paths;
    QDirIterator it(appDirPath,
                    QDir::Files | QDir::Hidden | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        paths.append(it.next());
    }
    paths.sort();

    const QDir appDir(appDirPath);
    QVersionNumber highest;
    QString highestFile;
    int elfFiles = 0;
    int filesAbove = 0;
    for (const QString& path : std::as_const(paths)) {
        GlibcNeeds needs;
        if (!readGlibcNeeds(path, maxGlibc, &needs)) {
            continue;
        }
        ++elfFiles;
        if (needs.highest.isNull()) {
            continue;
        }
        const QString relativePath = appDir.relativeFilePath(path);
        if (needs.highest > highest) {
            highest = needs.highest;
            highestFile = relativePath;
        }
        if (!isAboveGlibc(needs.highest, maxGlibc)) {
            continue;
        }
        ++filesAbove;

        // The functions that need the newest versions come first.
        QList<QPair<QVersionNumber, QByteArray>> symbols;
        for (auto symbol = needs.symbolsAbove.cbegin();
             symbol != needs.symbolsAbove.cend();
             ++symbol) {
            symbols.append({symbol.value(), symbol.key()});
        }
        std::sort(symbols.begin(), symbols.end(), [](const auto& a, const auto& b) {
            return a.first != b.first ? a.first > b.first : a.second < b.second;
        });
        const int shown = 8;
        QStringList names;
        for (int i = 0; i < symbols.size() && i < shown; ++i) {
            names.append(QString::fromLatin1(symbols.at(i).second) + "@GLIBC_"
                         + symbols.at(i).first.toString());
        }
        QString message = QStringLiteral("%1 needs glibc %2, above %3")
                              .arg(relativePath, needs.highest.toString(), limit);
        if (!names.isEmpty()) {
            message += ", for " + names.join(", ");
        }
        if (symbols.size() > shown) {
            message += QStringLiteral(" and %1 more").arg(symbols.size() - shown);
        }
        LogWarning() << qUtf8Printable(message);
    }

    if (filesAbove > 0) {
        LogWarning() << qUtf8Printable(
            QStringLiteral("%1 of %2 ELF files in the AppDir need a glibc above %3; "
                           "the highest need is glibc %4, in %5")
                .arg(QString::number(filesAbove),
                     QString::number(elfFiles),
                     limit,
                     highest.toString(),
                     highestFile));
    } else if (logLevel >= 1) {
        const QString needed
            = highest.isNull() ? QStringLiteral("none of them names a glibc version")
                               : QStringLiteral("the highest need is glibc %1, in %2")
                                     .arg(highest.toString(), highestFile);
        qInfo().noquote() << QStringLiteral(
                                 "Every one of the %1 ELF files in the AppDir stays at "
                                 "or below glibc %2; %3")
                                 .arg(QString::number(elfFiles), limit, needed);
    }
}
