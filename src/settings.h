#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

// User preferences stored in ~/.config/ledger-app/ledger-app.ini so the data
// file stays purely financial.
class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(int textSize READ textSize WRITE setTextSize NOTIFY textSizeChanged)
    Q_PROPERTY(qreal textScale READ textScale NOTIFY textSizeChanged)
    Q_PROPERTY(QVariantList textSizes READ textSizes CONSTANT)
    Q_PROPERTY(QString currency READ currency WRITE setCurrency NOTIFY currencyChanged)
    Q_PROPERTY(QStringList currencyPresets READ currencyPresets CONSTANT)
    Q_PROPERTY(int reminderDays READ reminderDays WRITE setReminderDays NOTIFY reminderDaysChanged)

public:
    explicit Settings(QObject *parent = nullptr);

    int textSize() const { return m_textSize; }
    void setTextSize(int percent);
    qreal textScale() const { return m_textSize / 100.0; }
    QVariantList textSizes() const;

    QString currency() const { return m_currency; }
    void setCurrency(const QString &symbol);
    QStringList currencyPresets() const;

    int reminderDays() const { return m_reminderDays; }
    void setReminderDays(int days);

    Q_INVOKABLE void increaseTextSize();
    Q_INVOKABLE void decreaseTextSize();
    Q_INVOKABLE void resetTextSize();

signals:
    void textSizeChanged();
    void currencyChanged();
    void reminderDaysChanged();

private:
    static int nearestStep(int percent);
    void save() const;

    int m_textSize = 100;
    QString m_currency = QStringLiteral("₹");
    int m_reminderDays = 7;
};
