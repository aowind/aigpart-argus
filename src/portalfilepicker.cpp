#include "portalfilepicker.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUrl>
#include <QUuid>

PortalFilePicker::PortalFilePicker(QObject *parent)
    : QObject(parent)
{
}

void PortalFilePicker::open(bool directory)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()
        || !bus.interface()->isServiceRegistered(QStringLiteral("org.freedesktop.portal.Desktop"))) {
        emit failed(tr("The desktop portal is not available. Type a path instead."));
        return;
    }

    const QString token = QStringLiteral("aigpartargus%1").arg(QUuid::createUuid().toString(QUuid::Id128));
    QVariantMap options{{QStringLiteral("handle_token"), token},
                        {QStringLiteral("multiple"), false},
                        {QStringLiteral("modal"), true}};
    if (directory)
        options.insert(QStringLiteral("directory"), true);

    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"),
        QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.portal.FileChooser"),
        QStringLiteral("OpenFile"));
    message << QString() << tr("Choose a file") << options;

    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> reply = *call;
        if (reply.isError()) {
            emit failed(reply.error().message());
            return;
        }
        const QString path = reply.value().path();
        if (path.isEmpty()) {
            emit failed(tr("The file chooser returned no request."));
            return;
        }
        if (!m_requestPath.isEmpty())
            QDBusConnection::sessionBus().disconnect(QStringLiteral("org.freedesktop.portal.Desktop"), m_requestPath,
                                                     QStringLiteral("org.freedesktop.portal.Request"),
                                                     QStringLiteral("Response"), this, SLOT(handleResponse(uint,QVariantMap)));
        m_requestPath = path;
        QDBusConnection::sessionBus().connect(QStringLiteral("org.freedesktop.portal.Desktop"), path,
                                              QStringLiteral("org.freedesktop.portal.Request"),
                                              QStringLiteral("Response"), this, SLOT(handleResponse(uint,QVariantMap)));
    });
}

void PortalFilePicker::handleResponse(uint code, const QVariantMap &results)
{
    QDBusConnection::sessionBus().disconnect(QStringLiteral("org.freedesktop.portal.Desktop"), m_requestPath,
                                             QStringLiteral("org.freedesktop.portal.Request"),
                                             QStringLiteral("Response"), this, SLOT(handleResponse(uint,QVariantMap)));
    m_requestPath.clear();
    if (code != 0) {
        emit failed(tr("The file chooser was cancelled."));
        return;
    }
    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    if (uris.isEmpty()) {
        emit failed(tr("The file chooser returned no path."));
        return;
    }
    const QString path = QUrl(uris.first()).toLocalFile();
    if (path.isEmpty())
        emit failed(tr("The selected item is not a local path."));
    else
        emit picked(path);
}
