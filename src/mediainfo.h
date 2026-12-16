#pragma once

#include <QObject>

// OWNER: media agent. Stub; see docs/architecture.md for the contract.
class MediaInfo : public QObject {
    Q_OBJECT
public:
    explicit MediaInfo(QObject *parent = nullptr) : QObject(parent) {}
};
