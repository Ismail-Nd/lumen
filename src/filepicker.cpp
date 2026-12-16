#include "filepicker.h"

#include "portalfilepicker.h"

#include <QFileInfo>
#include <QUrl>

FilePicker::FilePicker(QObject *parent) : FilePicker(new PortalFilePicker, parent) {}

FilePicker::FilePicker(FilePickerBackend *backend, QObject *parent) : QObject(parent), m_backend(backend) {
    m_backend->setParent(this);
    connect(m_backend, &FilePickerBackend::picked, this, &FilePicker::picked);
    connect(m_backend, &FilePickerBackend::failed, this, &FilePicker::failed);
}

void FilePicker::openFiles() { m_backend->openFiles(); }
void FilePicker::openFolder() { m_backend->openFolder(); }
void FilePicker::openSubtitle() { m_backend->openSubtitle(); }
void FilePicker::saveFile(const QString &suggestedName) { m_backend->saveFile(suggestedName); }

void FilePicker::followFile(const QString &pathOrUrl) {
    const QUrl url(pathOrUrl);
    const QString path = url.isLocalFile() ? url.toLocalFile() : pathOrUrl;
    // Streams have no folder; keep the last one a local file gave.
    if (path.isEmpty() || path.contains(QStringLiteral("://")))
        return;
    const QFileInfo info(path);
    const QString folder = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    if (QFileInfo(folder).isDir())
        m_backend->setStartFolder(folder);
}
