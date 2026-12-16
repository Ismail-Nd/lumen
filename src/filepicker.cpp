#include "filepicker.h"

#include "portalfilepicker.h"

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
