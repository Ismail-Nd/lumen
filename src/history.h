#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class Player;

class History : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)

public:
    explicit History(const QString &directory = {}, QObject *parent = nullptr);
    ~History() override;

    void attach(Player *player);
    QVariantList recent() const { return m_recent; }
    Q_INVOKABLE double resumePosition(const QString &url) const;
    Q_INVOKABLE void record(const QString &url, const QString &title, double position, double duration);
    Q_INVOKABLE void removeRecent(const QString &url);
    Q_INVOKABLE void clearRecent();
    Q_INVOKABLE QVariantList bookmarks(const QString &url) const;
    Q_INVOKABLE void addBookmark(const QString &url, double time, const QString &title);
    Q_INVOKABLE void removeBookmark(const QString &url, int index);

signals:
    void recentChanged();
    void bookmarksChanged(const QString &url);

private:
    int findRecent(const QString &url) const;
    void flush();

    QString m_path;
    QVariantList m_recent;
    QVariantMap m_bookmarks;
    QTimer m_save;
    QPointer<Player> m_player;
};
