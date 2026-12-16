#pragma once

#include <QObject>

// OWNER: media agent. Stub; see docs/architecture.md for the contract.
class Thumbnailer : public QObject {
    Q_OBJECT
public:
    explicit Thumbnailer(QObject *parent = nullptr) : QObject(parent) {}
};
