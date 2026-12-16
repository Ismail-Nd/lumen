#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

// The dialogs Lumen asks for. A backend shows them (the xdg desktop portal in
// the app, a fake in tests) and answers with `picked`, or with nothing when
// the user cancels.
//
// The abstract-picker-plus-portal split is Omacut's
// (https://github.com/omacom/omacut, src/filepicker.h); there it is called
// FilePicker, here FilePickerBackend, because FilePicker is the concrete
// object QML talks to.
class FilePickerBackend : public QObject {
    Q_OBJECT

public:
    explicit FilePickerBackend(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePickerBackend() override = default;

    // Media files to play, several at once.
    virtual void openFiles() = 0;
    // A folder whose media files become the playlist.
    virtual void openFolder() = 0;
    // One subtitle file for the playing video.
    virtual void openSubtitle() = 0;
    // Where to save something, a playlist for instance. `suggestedName` is a
    // file name or an absolute path.
    virtual void saveFile(const QString &suggestedName) = 0;

    // The folder dialogs open in: the playing file's, so adding subtitles or
    // the next episode starts where the video is. Empty means ~/Videos.
    void setStartFolder(const QString &folder) { m_startFolder = folder; }
    QString startFolder() const { return m_startFolder; }

signals:
    // `purpose` is "files", "folder", "subtitle" or "save"; `urls` are file:// URLs.
    void picked(const QString &purpose, const QStringList &urls);
    void failed(const QString &message);

private:
    QString m_startFolder;
};

// The `picker` context property. Constructed with no backend it uses the xdg
// desktop portal; tests hand it a fake.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr);
    // Takes ownership of `backend`.
    explicit FilePicker(FilePickerBackend *backend, QObject *parent = nullptr);

    Q_INVOKABLE void openFiles();
    Q_INVOKABLE void openFolder();
    Q_INVOKABLE void openSubtitle();
    Q_INVOKABLE void saveFile(const QString &suggestedName = {});
    // Dialogs open in the folder of this local file (or folder) from now on.
    Q_INVOKABLE void followFile(const QString &pathOrUrl);

    FilePickerBackend *backend() const { return m_backend; }

signals:
    void picked(const QString &purpose, const QStringList &urls);
    void failed(const QString &message);

private:
    FilePickerBackend *m_backend;
};
