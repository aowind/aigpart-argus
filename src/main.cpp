// Aigpart Argus — a native task manager for Omarchy.

#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

#include <unistd.h>

namespace {
QString socketName()
{
    return QStringLiteral("aigpart-argus-%1").arg(getuid());
}
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("aigpart-argus"));
    app.setApplicationName(QStringLiteral("aigpart-argus"));
    app.setApplicationDisplayName(QStringLiteral("Aigpart Argus"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));

    // Matches the window to aigpart-argus.desktop, so the compositor and launcher
    // pick up the installed icon.
    app.setDesktopFileName(QStringLiteral("aigpart-argus"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("aigpart-argus")));

    const QStringList arguments = app.arguments();
    if (arguments.contains(QStringLiteral("--help")) || arguments.contains(QStringLiteral("-h"))) {
        QTextStream out(stdout);
        out << "Aigpart Argus — task manager\n\n"
               "Usage: aigpart-argus [--toggle] [--version]\n\n"
               "  --toggle    Show or hide a running Aigpart Argus window\n"
               "  --version   Print the version\n";
        return 0;
    }
    if (arguments.contains(QStringLiteral("--version"))) {
        QTextStream out(stdout);
        out << "aigpart-argus " << app.applicationVersion() << "\n";
        return 0;
    }

    QString screenshotPath;
    const int screenshotIndex = arguments.indexOf(QStringLiteral("--screenshot"));
    if (screenshotIndex >= 0 && screenshotIndex + 1 < arguments.size())
        screenshotPath = arguments.at(screenshotIndex + 1);
    int screenshotPage = -1;
    const int pageIndex = arguments.indexOf(QStringLiteral("--page"));
    if (pageIndex >= 0 && pageIndex + 1 < arguments.size())
        screenshotPage = arguments.at(pageIndex + 1).toInt();
    QString screenshotView;
    const int viewIndex = arguments.indexOf(QStringLiteral("--view"));
    if (viewIndex >= 0 && viewIndex + 1 < arguments.size())
        screenshotView = arguments.at(viewIndex + 1);
    QString screenshotSearch;
    const int searchIndex = arguments.indexOf(QStringLiteral("--search"));
    if (searchIndex >= 0 && searchIndex + 1 < arguments.size())
        screenshotSearch = arguments.at(searchIndex + 1);
    const bool hideSystem = arguments.contains(QStringLiteral("--hide-system"));
    const bool hideDetails = arguments.contains(QStringLiteral("--hide-details"));
    const bool helpOverlay = arguments.contains(QStringLiteral("--help-overlay"));
    const bool runDialog = arguments.contains(QStringLiteral("--run-dialog"));
    const bool selectFirst = arguments.contains(QStringLiteral("--select-first"));
    QString fileUsagePath;
    const int fileIndex = arguments.indexOf(QStringLiteral("--file-usage"));
    if (fileIndex >= 0 && fileIndex + 1 < arguments.size())
        fileUsagePath = arguments.at(fileIndex + 1);

    // A second launch (and the global shortcut) talks to the first instance
    // over a local socket instead of starting another window.
    {
        QLocalSocket socket;
        socket.connectToServer(socketName());
        if (socket.waitForConnected(150)) {
            socket.write("toggle\n");
            socket.flush();
            socket.waitForBytesWritten(200);
            socket.disconnectFromServer();
            return 0;
        }
    }

    QQuickStyle::setStyle(QStringLiteral("Material"));

    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("processModel"), backend.processModel());
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    QQuickWindow *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!screenshotView.isEmpty() || !screenshotSearch.isEmpty() || hideSystem || hideDetails) {
        QTimer::singleShot(650, &backend, [&backend, screenshotView, screenshotSearch, hideSystem, hideDetails] {
            if (hideSystem)
                backend.setHideSystemProcesses(true);
            if (hideDetails)
                backend.setDetailMode(2);
            if (!screenshotView.isEmpty())
                backend.setViewMode(screenshotView);
            if (!screenshotSearch.isEmpty())
                backend.setSearch(screenshotSearch);
        });
    }
    if (screenshotPage >= 0) {
        QTimer::singleShot(700, &backend, [&backend, screenshotPage] {
            backend.setPage(screenshotPage);
        });
    }
    if (window && helpOverlay) {
        QTimer::singleShot(900, window, [window] {
            QMetaObject::invokeMethod(window, "showHelp");
        });
    }
    if (window && runDialog) {
        QTimer::singleShot(900, window, [window] {
            QMetaObject::invokeMethod(window, "openRunDialog");
        });
    }
    if (window && !fileUsagePath.isEmpty()) {
        QTimer::singleShot(900, window, [window, fileUsagePath] {
            QMetaObject::invokeMethod(window, "openFileDialog", Q_ARG(QVariant, QVariant(fileUsagePath)));
        });
    }
    if (selectFirst) {
        QTimer::singleShot(1100, &backend, [&backend] {
            for (int i = 0; i < backend.processModel()->count(); ++i) {
                const QVariantMap row = backend.processModel()->row(i);
                if (row.value(QStringLiteral("kind")).toInt() != 2) {
                    backend.selectKey(row.value(QStringLiteral("key")).toString());
                    break;
                }
            }
        });
    }
    if (window && !screenshotPath.isEmpty()) {
        QTimer::singleShot(2600, &app, [window, screenshotPath] {
            window->grabWindow().save(screenshotPath);
            QCoreApplication::quit();
        });
    }
    if (arguments.contains(QStringLiteral("--dump"))) {
        QTimer::singleShot(2600, &app, [&backend] {
            QJsonObject root;
            root.insert(QStringLiteral("metrics"), QJsonObject::fromVariantMap(backend.metrics()));
            root.insert(QStringLiteral("total"), backend.processTotal());
            root.insert(QStringLiteral("hidden"), backend.processHidden());
            QJsonArray rows;
            for (int i = 0; i < qMin(24, backend.processModel()->count()); ++i)
                rows.append(QJsonObject::fromVariantMap(backend.processModel()->row(i)));
            root.insert(QStringLiteral("rows"), rows);
            QTextStream out(stdout);
            out << QJsonDocument(root).toJson(QJsonDocument::Indented);
            QCoreApplication::quit();
        });
    }

    QLocalServer server;
    QLocalServer::removeServer(socketName());
    if (server.listen(socketName())) {
        QObject::connect(&server, &QLocalServer::newConnection, &app, [&server, window] {
            while (QLocalSocket *socket = server.nextPendingConnection()) {
                QObject::connect(socket, &QLocalSocket::readyRead, socket, [socket, window] {
                    const QByteArray message = socket->readAll();
                    if (message.contains("toggle") && window)
                        QMetaObject::invokeMethod(window, "toggleVisibility");
                    socket->disconnectFromServer();
                });
                QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
                if (socket->bytesAvailable() > 0) {
                    const QByteArray message = socket->readAll();
                    if (message.contains("toggle") && window)
                        QMetaObject::invokeMethod(window, "toggleVisibility");
                } else {
                    QTimer::singleShot(120, socket, [socket, window] {
                        const QByteArray message = socket->readAll();
                        if (message.contains("toggle") && window)
                            QMetaObject::invokeMethod(window, "toggleVisibility");
                        socket->disconnectFromServer();
                    });
                }
            }
        });
    }

    return app.exec();
}
