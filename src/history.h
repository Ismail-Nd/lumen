#pragma once

#include <QObject>

// OWNER: library agent. Stub; see docs/architecture.md for the contract.
class History : public QObject {
    Q_OBJECT
public:
    explicit History(const QString &directory = {}, QObject *parent = nullptr) : QObject(parent) { Q_UNUSED(directory) }
};
