#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>

class QProcess;
class QTimer;
class Player;

// What is inside a media file, read by ffprobe in the background for the
// info panel. `info` holds:
//   path, name, container, containerLong, duration (s), bitrate (bit/s), size (bytes),
//   video {codec, codecLong, profile, width, height, fps, pixfmt, bitrate, hdr, bitDepth, colorSpace},
//   audio {codec, codecLong, channels, layout, samplerate, bitrate, language},
//   videoStreams, audioStreams (counts), audioTracks[] (each like `audio`),
//   subtitles[] {codec, language, title, forced, default}, chapters (count), tags {}.
// `video`/`audio` are empty maps when the file has none (album art is not video).
class MediaInfo : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap info READ info NOTIFY infoChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString source READ source NOTIFY sourceChanged)

public:
    explicit MediaInfo(QObject *parent = nullptr);
    ~MediaInfo() override;

    QVariantMap info() const { return m_info; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    QString source() const { return m_source; }

    // Probes a path or URL; a probe still running for an earlier file is
    // dropped. An empty location clears the info.
    Q_INVOKABLE void load(const QString &location);
    Q_INVOKABLE void clear();
    // "1.4 GB", "820 KB", in the user's locale.
    Q_INVOKABLE QString formatBytes(qint64 bytes) const;
    // "4.5 Mb/s", "320 kb/s".
    Q_INVOKABLE QString formatBitrate(qint64 bitsPerSecond) const;

    // Follows the player: probes each file it loads, clears when it stops.
    void attach(Player *player);

    // Turns ffprobe's JSON into the `info` map; public for tests.
    static QVariantMap parse(const QByteArray &json);

    // The ffprobe binary to run; tests point it elsewhere.
    void setProgram(const QString &program) { m_program = program; }

signals:
    void infoChanged();
    void loadingChanged();
    void errorChanged();
    void sourceChanged();
    // A probe finished, with or without an error.
    void finished();

private:
    void stopProbe();
    void setLoading(bool loading);
    void setError(const QString &error);

    QString m_program = QStringLiteral("ffprobe");
    QPointer<QProcess> m_process;
    QTimer *m_timeout = nullptr;
    QVariantMap m_info;
    QString m_source;
    QString m_error;
    bool m_loading = false;
};
