#include "settings.h"

#include <QSettings>

#include <algorithm>

namespace {
const QList<int> kSteps{85, 100, 115, 130, 150};
const int kDefaultTextSize = 100;
const int kDefaultReminderDays = 7;
} // namespace

Settings::Settings(QObject *parent)
    : QObject(parent)
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    m_textSize = nearestStep(settings.value(QStringLiteral("ui/textSize"), kDefaultTextSize).toInt());

    const QString savedCurrency = settings.value(QStringLiteral("ledger/currency"),
                                                 QStringLiteral("₹")).toString().trimmed();
    if (!savedCurrency.isEmpty())
        m_currency = savedCurrency.left(4);

    bool ok = false;
    const int savedDays = settings.value(QStringLiteral("ledger/reminderDays"),
                                         kDefaultReminderDays).toInt(&ok);
    m_reminderDays = ok ? qBound(1, savedDays, 90) : kDefaultReminderDays;
}

int Settings::nearestStep(int percent)
{
    const auto closest = std::min_element(kSteps.cbegin(), kSteps.cend(),
                                          [percent](int a, int b) {
                                              return qAbs(a - percent) < qAbs(b - percent);
                                          });
    return *closest;
}

void Settings::setTextSize(int percent)
{
    const int value = nearestStep(percent);
    if (value == m_textSize)
        return;
    m_textSize = value;
    save();
    emit textSizeChanged();
}

void Settings::setCurrency(const QString &symbol)
{
    const QString cleaned = symbol.trimmed().left(4);
    if (cleaned.isEmpty() || cleaned == m_currency)
        return;
    m_currency = cleaned;
    save();
    emit currencyChanged();
}

QStringList Settings::currencyPresets() const
{
    return {QStringLiteral("₹"), QStringLiteral("$"), QStringLiteral("€"),
            QStringLiteral("£"), QStringLiteral("¥")};
}

void Settings::setReminderDays(int days)
{
    const int clamped = qBound(1, days, 90);
    if (clamped == m_reminderDays)
        return;
    m_reminderDays = clamped;
    save();
    emit reminderDaysChanged();
}

void Settings::increaseTextSize()
{
    const int index = kSteps.indexOf(m_textSize);
    setTextSize(kSteps.at(std::min(index + 1, int(kSteps.size()) - 1)));
}

void Settings::decreaseTextSize()
{
    const int index = kSteps.indexOf(m_textSize);
    setTextSize(kSteps.at(std::max(index - 1, 0)));
}

void Settings::resetTextSize()
{
    setTextSize(kDefaultTextSize);
}

QVariantList Settings::textSizes() const
{
    QVariantList sizes;
    sizes.reserve(kSteps.size());
    for (const int step : kSteps)
        sizes.append(step);
    return sizes;
}

void Settings::save() const
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    settings.setValue(QStringLiteral("ui/textSize"), m_textSize);
    settings.setValue(QStringLiteral("ledger/currency"), m_currency);
    settings.setValue(QStringLiteral("ledger/reminderDays"), m_reminderDays);
}
