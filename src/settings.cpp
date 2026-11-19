#include "settings.h"

#include <QSettings>

#include <algorithm>

namespace {
// A short, predictable ladder: enough range for a small laptop or a large
// monitor without letting a stray keypress make the window unusable.
const QList<int> kSteps{85, 100, 115, 130, 150};
const int kDefault = 100;

} // namespace

Settings::Settings(QObject *parent)
    : QObject(parent)
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("ledger-app"), QStringLiteral("ledger-app"));
    m_textSize = nearestStep(settings.value(QStringLiteral("ui/textSize"), kDefault).toInt());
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
    setTextSize(kDefault);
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
}
