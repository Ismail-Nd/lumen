#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QStringList>

class History;
class Player;

class Playlist : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(QString repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(double totalDuration READ totalDuration NOTIFY totalDurationChanged)

public:
    explicit Playlist(QObject *parent = nullptr);
    enum Role { UrlRole = Qt::UserRole + 1, TitleRole, DurationRole, CurrentRole, IndexRole };
    QHash<int, QByteArray> roleNames() const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    int count() const { return int(m_entries.size()); }
    int currentIndex() const { return m_current; }
    QString repeat() const { return m_repeat; }
    bool shuffle() const { return m_shuffle; }
    double totalDuration() const { return m_total; }
    void setRepeat(const QString &repeat);
    void setShuffle(bool shuffle);
    void setPlayer(Player *player);
    void setHistory(History *history);

    Q_INVOKABLE int addUrls(const QStringList &urls, bool replace);
    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void sortBy(const QString &key);
    Q_INVOKABLE bool save(const QString &m3uPath) const;
    Q_INVOKABLE bool load(const QString &m3uPath);
    Q_INVOKABLE void setDuration(int index, double seconds);

signals:
    void countChanged();
    void currentIndexChanged();
    void repeatChanged();
    void shuffleChanged();
    void totalDurationChanged();

private:
    struct Entry {
        QString url;
        QString title;
        double duration = 0;
        quint64 id = 0;
        bool pending = false;
    };
    static Entry entry(const QString &location);
    static QList<Entry> expand(const QStringList &urls);
    static QList<Entry> readList(const QString &location);
    void insertEntries(int row, QList<Entry> entries);
    void finishExpansion(quint64 id, QList<Entry> entries);
    int rowForId(quint64 id) const;
    void resetOrder();
    void advance(int step);
    void selectRow(int row);
    void updateMetadata();

    QPointer<Player> m_player;
    QPointer<History> m_history;
    QList<Entry> m_entries;
    QList<quint64> m_order;
    quint64 m_nextId = 1;
    quint64 m_revision = 0;
    int m_current = -1;
    QString m_repeat = "off";
    bool m_shuffle = false;
    double m_total = 0;
};
