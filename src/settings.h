#pragma once

#include <QObject>

// OWNER: library agent. Stub; see docs/architecture.md for the contract.
class Settings : public QObject {
    Q_OBJECT
public:
    explicit Settings(const QString &directory = {}, QObject *parent = nullptr) : QObject(parent) { Q_UNUSED(directory) }
};
