#ifdef BUILD_GUI
#include <QApplication>
#include <QStyleFactory>
#include <QDir>
#include <QCoreApplication>
#include <QDebug>
#include <QSqlDatabase>
#include <QFileInfo>
#include <QStandardPaths>
#ifdef _WIN32
#include <windows.h>
#endif
#include "MainWindow.h"

int main(int argc, char *argv[]) {
    // Set plugin path BEFORE creating QApplication
    // Qt needs to find platform plugin during QApplication construction
    QCoreApplication::addLibraryPath(QDir::currentPath());
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);

    // Get executable path using platform-specific method
    QString appDirPath;
#ifdef _WIN32
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    QFileInfo fileInfo(QString::fromWCharArray(path));
    appDirPath = fileInfo.absolutePath();
#else
    // For non-Windows, try applicationDirPath first
    appDirPath = QCoreApplication::applicationDirPath();
    if (appDirPath.isEmpty()) {
        appDirPath = QDir::current().absolutePath();
    }
#endif

    // Set plugin paths
    QDir appDir(appDirPath);
    QString platformsDir = appDir.filePath("platforms");
    QString sqldriversDir = appDir.filePath("sqldrivers");

    // Add library paths
    QCoreApplication::addLibraryPath(appDirPath);
    if (QDir(platformsDir).exists()) {
        QCoreApplication::addLibraryPath(platformsDir);
    }
    if (QDir(sqldriversDir).exists()) {
        QCoreApplication::addLibraryPath(sqldriversDir);
    }

    // Set library paths - this tells Qt where to find plugins
    QStringList libraryPaths;
    libraryPaths << appDirPath;
    libraryPaths << platformsDir;
    libraryPaths << sqldriversDir;
    QCoreApplication::setLibraryPaths(libraryPaths);

    // Also set QT_PLUGIN_PATH environment variable as fallback
    QString pluginPathEnv = libraryPaths.join(";");
    qputenv("QT_PLUGIN_PATH", pluginPathEnv.toLocal8Bit());

    // Force Qt to look for windows platform plugin in our platforms directory
    // Try Debug version first (qwindowsd.dll), then Release version (qwindows.dll)
    QString windowsPluginPathD = QDir(platformsDir).filePath("qwindowsd.dll");
    QString windowsPluginPath = QDir(platformsDir).filePath("qwindows.dll");
    
    if (QFile::exists(windowsPluginPathD)) {
        qputenv("QT_QPA_PLATFORM_PLUGIN_PATH", windowsPluginPathD.toLocal8Bit());
    } else if (QFile::exists(windowsPluginPath)) {
        qputenv("QT_QPA_PLATFORM_PLUGIN_PATH", windowsPluginPath.toLocal8Bit());
    }

    // Create QApplication - this is where Qt looks for platform plugins
    QApplication app(argc, argv);

    // Explicitly add SQL driver plugin path
    QStringList sqlDriverPaths;
    sqlDriverPaths << sqldriversDir;
    sqlDriverPaths << appDirPath;
    QCoreApplication::addLibraryPath(sqldriversDir);
    
    // Check if SQLite driver is available
    if (!QSqlDatabase::isDriverAvailable("QSQLITE")) {
        qWarning() << "SQLite driver not available. Checking paths:";
        qWarning() << "  sqldriversDir:" << sqldriversDir;
        qWarning() << "  appDirPath:" << appDirPath;
        qWarning() << "  Library paths:" << QCoreApplication::libraryPaths();
        
        // Try to find qsqlite.dll in common locations
        QStringList possibleSqlPaths = {
            sqldriversDir + "/qsqlite.dll",
            sqldriversDir + "/qsqlited.dll",
            appDirPath + "/sqldrivers/qsqlite.dll",
            appDirPath + "/sqldrivers/qsqlited.dll"
        };
        
        for (const QString& sqlPath : possibleSqlPaths) {
            if (QFile::exists(sqlPath)) {
                qWarning() << "  Found SQL driver at:" << sqlPath;
            }
        }
    }

    // Check command line arguments for quick test
    if (argc > 1 && QString(argv[1]) == "--test") {
        QString currentPlatform = QGuiApplication::platformName();
        fprintf(stdout, "TEST MODE: QApplication created successfully!\n");
        fprintf(stdout, "Platform: %s\n", currentPlatform.toUtf8().constData());
        fprintf(stdout, "SQLite available: %s\n", QSqlDatabase::isDriverAvailable("QSQLITE") ? "YES" : "NO");
        fprintf(stdout, "Library paths:\n");
        for (const QString& libPath : QCoreApplication::libraryPaths()) {
            fprintf(stdout, "  %s\n", libPath.toUtf8().constData());
        }
        fprintf(stdout, "TEST MODE: Exiting after plugin verification\n");
        fflush(stdout);
        return 0;
    }

    // Set application properties
    app.setApplicationName("SAYL");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("StockAnalysis");

    // Set a modern style
    app.setStyle(QStyleFactory::create("Fusion"));

    // Dark theme palette (optional)
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(53, 53, 53));
    darkPalette.setColor(QPalette::WindowText, Qt::white);
    darkPalette.setColor(QPalette::Base, QColor(25, 25, 25));
    darkPalette.setColor(QPalette::AlternateBase, QColor(53, 53, 53));
    darkPalette.setColor(QPalette::ToolTipBase, Qt::white);
    darkPalette.setColor(QPalette::ToolTipText, Qt::black);
    darkPalette.setColor(QPalette::Text, Qt::white);
    darkPalette.setColor(QPalette::Button, QColor(53, 53, 53));
    darkPalette.setColor(QPalette::ButtonText, Qt::white);
    darkPalette.setColor(QPalette::BrightText, Qt::red);
    darkPalette.setColor(QPalette::Link, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::Highlight, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::HighlightedText, Qt::black);

    app.setPalette(darkPalette);

    MainWindow window;
    window.show();

    return app.exec();
}
#else
#include <iostream>

int main(int argc, char *argv[]) {
    std::cout << "StockAnalysis - Command Line Version" << std::endl;
    std::cout << "Qt GUI not available. Please install Qt and rebuild." << std::endl;
    return 0;
}
#endif
