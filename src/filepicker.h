#pragma once

#include <QObject>

// OWNER: media agent. Stub; see docs/architecture.md for the contract.
class FilePicker : public QObject {
    Q_OBJECT
public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
};
