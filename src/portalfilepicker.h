#pragma once

// The xdg-desktop-portal file chooser, copied from Omacut
// (https://github.com/omacom/omacut, src/portalfilepicker.{h,cpp}) and given
// Lumen's dialogs: several media files, a folder, a subtitle, a save target.

#include <QVariantMap>

#include "filepicker.h"

class QDBusPendingCallWatcher;

class PortalFilePicker : public FilePickerBackend {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void openFiles() override;
    void openFolder() override;
    void openSubtitle() override;
    void saveFile(const QString &suggestedName) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    void requestFile(const QString &method, const QString &title, QVariantMap options, const QString &purpose);
    bool connectToRequestPath(const QString &path);
    void clearPending();
    // Best-effort Close of the pending portal request, if there is one.
    void closePendingRequest();

    QString m_pendingPath;
    // The purpose of the request in flight, empty when there is none.
    QString m_pendingPurpose;
    // Bumped per request, so a late reply for a replaced request is ignored.
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
