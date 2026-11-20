#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

// Opens xdg-desktop-portal's file chooser so the dialog belongs to the
// desktop, not to a private Qt dialog that ignores the compositor's look.
class PortalFilePicker : public QObject {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);

    void open(bool directory);

signals:
    void picked(const QString &path);
    void failed(const QString &message);

private slots:
    void handleResponse(uint code, const QVariantMap &results);

private:
    QString m_requestPath;
};
