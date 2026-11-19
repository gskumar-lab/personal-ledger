#pragma once

#include <QList>
#include <QObject>
#include <QVariantList>

// Preferences that describe the window rather than the ledger. They live in the
// same ini as the sync toggle, so the data file stays purely financial.
class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(int textSize READ textSize WRITE setTextSize NOTIFY textSizeChanged)
    Q_PROPERTY(qreal textScale READ textScale NOTIFY textSizeChanged)
    Q_PROPERTY(QVariantList textSizes READ textSizes CONSTANT)

public:
    explicit Settings(QObject *parent = nullptr);

    int textSize() const { return m_textSize; }
    void setTextSize(int percent);
    qreal textScale() const { return m_textSize / 100.0; }
    QVariantList textSizes() const;

    Q_INVOKABLE void increaseTextSize();
    Q_INVOKABLE void decreaseTextSize();
    Q_INVOKABLE void resetTextSize();

signals:
    void textSizeChanged();

private:
    static int nearestStep(int percent);
    void save() const;

    int m_textSize = 100;
};
