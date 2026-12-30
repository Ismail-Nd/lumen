#pragma once

#include <QObject>
#include <QPointer>
#include <QVariantList>

class Player;
class Settings;
class QNetworkAccessManager;
class QNetworkReply;

// Finds subtitles on OpenSubtitles for the video that is playing and loads
// the chosen one. A search tries the file's fingerprint first (an exact match
// for that release), then its title, guessed from the file name.
class OnlineSubtitles : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    // The title the next search uses unless one is typed: from the file name.
    Q_PROPERTY(QString guess READ guess NOTIFY guessChanged)
    // ISO 639-2 code of the language to search in ("eng").
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    // Fetch the best match by itself when a video has no subtitles.
    Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY automaticChanged)

public:
    explicit OnlineSubtitles(const QString &version, Settings *settings = nullptr, QObject *parent = nullptr);

    void attach(Player *player);

    bool busy() const { return m_busy; }
    QVariantList results() const { return m_results; }
    QString status() const { return m_status; }
    QString guess() const { return m_guess.title; }
    QString language() const { return m_language; }
    void setLanguage(const QString &code);
    bool automatic() const { return m_automatic; }
    void setAutomatic(bool on);

    // Lists matches; an empty query searches for the playing video.
    Q_INVOKABLE void search(const QString &query = {});
    // Downloads result `index` and shows it.
    Q_INVOKABLE void download(int index);
    // Searches and loads the best match in one step.
    Q_INVOKABLE void fetchBest();
    // The languages offered in the picker: [{code, name}].
    Q_INVOKABLE QVariantList languages() const;

    struct Guess {
        QString title;
        int year = 0;
        int season = 0;
        int episode = 0;
    };
    // "Show.Name.S01E02.1080p.WEB" → Show Name, season 1, episode 2.
    static Guess guessFromFileName(const QString &fileName);
    // OpenSubtitles' fingerprint: the size plus the 64-bit words of the first
    // and last 64 KiB. Empty when the file can't be read.
    static QString fileHash(const QString &path);
    // Results from the API, best first: exact release, then title and year,
    // then the most downloaded. Each is a map ready for QML.
    static QVariantList rank(const QByteArray &json, const Guess &guess);
    // Drops the advertising cues sites add to the start and end of a file.
    static QByteArray removeAds(const QByteArray &srt);
    static QByteArray gunzip(const QByteArray &data);

signals:
    void changed();
    void guessChanged();
    void languageChanged();
    void automaticChanged();
    void message(const QString &text);
    // A subtitle was saved and loaded; `exact` when made for this very file.
    void downloaded(const QString &path, bool exact);

private:
    enum class Then { List, LoadBest };
    void start(const QString &query, Then then);
    void request(const QString &path, std::function<void(const QByteArray &)> done);
    void finish(Then then);
    void setStatus(bool busy, const QString &text);
    void videoLoaded();
    QString savePath(const QVariantMap &result) const;

    QString m_version;
    QPointer<Settings> m_settings;
    QPointer<Player> m_player;
    QNetworkAccessManager *m_network = nullptr;
    QList<QPointer<QNetworkReply>> m_pending;
    bool m_busy = false;
    QVariantList m_results;
    QString m_status;
    QString m_language;
    bool m_automatic = false;
    Guess m_guess;
    QString m_video;
    // Bumped by each search so a stale reply is dropped.
    int m_generation = 0;
    QVariantList m_collected;
};
