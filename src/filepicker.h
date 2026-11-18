#pragma once

#include <QObject>
#include <QString>
#include <functional>

// A save dialog, so tests can answer immediately and the real app can ask
// xdg-desktop-portal without either side knowing about the other.
class FilePicker : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(bool accepted, const QString &path, const QString &error)>;

    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void saveFile(const QString &title, const QString &suggestedName, Callback callback) = 0;
};
