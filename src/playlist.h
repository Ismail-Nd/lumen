#pragma once

#include <QAbstractListModel>

// OWNER: library agent. Stub; see docs/architecture.md for the contract.
class Playlist : public QAbstractListModel {
    Q_OBJECT
public:
    explicit Playlist(QObject *parent = nullptr) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex & = {}) const override { return 0; }
    QVariant data(const QModelIndex &, int) const override { return {}; }
};
