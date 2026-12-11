#pragma once

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <algorithm>
#include <climits>
#include <cmath>

inline constexpr int kLedgerSchemaVersion = 2;

inline QString newUuid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

inline QString nowIsoUtc()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

inline QDate ledgerDate(const QString &text)
{
    return QDate::fromString(text.trimmed(), QStringLiteral("yyyy-MM-dd"));
}

inline double minorToDouble(qint64 minor)
{
    return static_cast<double>(minor) / 100.0;
}

inline qint64 doubleToMinor(double value)
{
    if (!std::isfinite(value))
        return 0;
    return static_cast<qint64>(std::llround(value * 100.0));
}

inline QString minorToPlainText(qint64 minor)
{
    const qint64 absMinor = minor < 0 ? -minor : minor;
    const QString sign = minor < 0 ? QStringLiteral("-") : QString();
    if (absMinor % 100 == 0)
        return sign + QString::number(absMinor / 100);
    return sign + QString::number(static_cast<double>(absMinor) / 100.0, 'f', 2);
}

inline QString formatMinor(qint64 minor, const QString &currency, bool signedPrefix = false)
{
    const qint64 absMinor = minor < 0 ? -minor : minor;
    const int decimals = (absMinor % 100 == 0) ? 0 : 2;
    const QString formatted = currency + QLocale().toString(minorToDouble(absMinor), 'f', decimals);
    if (minor < 0)
        return QStringLiteral("−") + formatted;
    if (signedPrefix && minor > 0)
        return QStringLiteral("+") + formatted;
    return formatted;
}

inline bool parseAmountText(const QString &text, qint64 *minorOut)
{
    QString cleaned = text.trimmed();
    cleaned.remove(QRegularExpression(QStringLiteral("[^0-9.\\-]")));
    if (cleaned.isEmpty() || cleaned == QLatin1String("-") || cleaned == QLatin1String("."))
        return false;
    bool ok = false;
    const double parsed = cleaned.toDouble(&ok);
    if (!ok || !std::isfinite(parsed))
        return false;
    if (std::abs(parsed) > 1e12)
        return false;
    if (minorOut)
        *minorOut = doubleToMinor(parsed);
    return true;
}

inline QString normalisePhone(const QString &text)
{
    QString digits;
    digits.reserve(text.size());
    for (const QChar ch : text) {
        if (ch.isDigit())
            digits.append(ch);
    }
    return digits;
}

inline QStringList normaliseTags(const QStringList &tags)
{
    QStringList out;
    QStringList seen;
    for (const QString &raw : tags) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty())
            continue;
        const QString lower = trimmed.toLower();
        if (seen.contains(lower))
            continue;
        seen.append(lower);
        out.append(trimmed);
    }
    return out;
}

inline QStringList parseTagsText(const QString &text)
{
    return normaliseTags(text.split(QLatin1Char(','), Qt::SkipEmptyParts));
}

inline QString csvField(const QVariant &value)
{
    if (value.typeId() == QMetaType::Double || value.typeId() == QMetaType::Int
        || value.typeId() == QMetaType::LongLong || value.typeId() == QMetaType::QReal) {
        return QString::number(value.toDouble(), 'g', 15);
    }
    QString text = value.toString();
    text.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + text + QLatin1Char('"');
}

// One Khata transaction against an account:
// - "gave": You Gave money (+amountMinor, moves balance toward "they owe you")
// - "got":  You Got money  (-amountMinor, moves balance toward "you owe them")
struct Entry {
    QString id;
    QString date;
    QString type = QStringLiteral("gave");
    qint64 amountMinor = 0;
    QString desc;
    QString updatedAt;

    static bool isValidType(const QString &candidate)
    {
        return candidate == QLatin1String("gave") || candidate == QLatin1String("got");
    }

    qint64 signedDeltaMinor() const
    {
        return type == QLatin1String("gave") ? amountMinor : -amountMinor;
    }

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), id);
        obj.insert(QStringLiteral("date"), date);
        obj.insert(QStringLiteral("type"), type);
        obj.insert(QStringLiteral("amount"), minorToDouble(amountMinor));
        if (!desc.isEmpty())
            obj.insert(QStringLiteral("desc"), desc);
        if (!updatedAt.isEmpty())
            obj.insert(QStringLiteral("updated_at"), updatedAt);
        return obj;
    }

    static Entry fromJson(const QJsonObject &obj, bool *ok = nullptr)
    {
        Entry entry;
        entry.id = obj.value(QStringLiteral("id")).toString().trimmed();
        if (entry.id.isEmpty())
            entry.id = newUuid();
        entry.date = obj.value(QStringLiteral("date")).toString().trimmed();
        entry.type = obj.value(QStringLiteral("type")).toString().trimmed();
        if (!isValidType(entry.type)) {
            if (ok)
                *ok = false;
            return {};
        }
        const QJsonValue amountVal = obj.value(QStringLiteral("amount"));
        if (!amountVal.isDouble()) {
            if (ok)
                *ok = false;
            return {};
        }
        entry.amountMinor = std::llabs(doubleToMinor(amountVal.toDouble()));
        entry.desc = obj.value(QStringLiteral("desc")).toString();
        entry.updatedAt = obj.value(QStringLiteral("updated_at")).toString();
        if (ok)
            *ok = true;
        return entry;
    }

    QVariantMap toMap(qint64 runningMinor = 0) const
    {
        QVariantMap map;
        map.insert(QStringLiteral("id"), id);
        map.insert(QStringLiteral("date"), date);
        map.insert(QStringLiteral("type"), type);
        map.insert(QStringLiteral("amount"), minorToDouble(amountMinor));
        map.insert(QStringLiteral("amountMinor"), amountMinor);
        map.insert(QStringLiteral("runningBalance"), minorToDouble(runningMinor));
        map.insert(QStringLiteral("runningBalanceMinor"), runningMinor);
        map.insert(QStringLiteral("desc"), desc);
        map.insert(QStringLiteral("updatedAt"), updatedAt);
        return map;
    }

    bool operator==(const Entry &other) const
    {
        return id == other.id && date == other.date && type == other.type
               && amountMinor == other.amountMinor && desc == other.desc;
    }
};

struct Account {
    QString id;
    QString name;
    QString phone;
    QString dueDate;
    QString info;
    QStringList tags;
    QString createdAt;
    QString updatedAt;
    QVector<Entry> entries;

    qint64 totalGaveMinor() const
    {
        qint64 sum = 0;
        for (const auto &entry : entries)
            if (entry.type == QLatin1String("gave"))
                sum += entry.amountMinor;
        return sum;
    }

    qint64 totalGotMinor() const
    {
        qint64 sum = 0;
        for (const auto &entry : entries)
            if (entry.type == QLatin1String("got"))
                sum += entry.amountMinor;
        return sum;
    }

    qint64 remainingMinor() const
    {
        return totalGaveMinor() - totalGotMinor();
    }

    bool settled() const { return remainingMinor() == 0; }
    QString status() const { return settled() ? QStringLiteral("paid") : QStringLiteral("pending"); }

    QDate due() const { return ledgerDate(dueDate); }

    int daysUntil(const QDate &today = QDate::currentDate()) const
    {
        const QDate date = due();
        return date.isValid() ? static_cast<int>(today.daysTo(date)) : INT_MAX;
    }

    QString effectivePhone() const
    {
        const QString explicitDigits = normalisePhone(phone);
        if (!explicitDigits.isEmpty())
            return explicitDigits;
        const QRegularExpression expression(QStringLiteral("\\+?[0-9]{10,12}"));
        const auto match = expression.match(info);
        QString number = match.hasMatch() ? match.captured(0) : QString();
        number.remove(QLatin1Char('+'));
        return number;
    }

    QVariantList entryMaps() const
    {
        QVariantList list;
        list.reserve(entries.size());
        qint64 running = 0;
        for (const auto &entry : entries) {
            running += entry.signedDeltaMinor();
            list.append(entry.toMap(running));
        }
        return list;
    }

    QVariantMap toMap(const QDate &today = QDate::currentDate(), int reminderDays = 7) const
    {
        const qint64 gave = totalGaveMinor();
        const qint64 got = totalGotMinor();
        const qint64 rem = gave - got;
        const int days = daysUntil(today);
        const bool isSettled = (rem == 0);

        QVariantMap map;
        map.insert(QStringLiteral("id"), id);
        map.insert(QStringLiteral("name"), name);
        map.insert(QStringLiteral("phone"), effectivePhone());
        map.insert(QStringLiteral("rawPhone"), phone);
        map.insert(QStringLiteral("totalGave"), minorToDouble(gave));
        map.insert(QStringLiteral("totalGot"), minorToDouble(got));
        map.insert(QStringLiteral("remaining"), minorToDouble(rem));
        map.insert(QStringLiteral("remainingMinor"), rem);
        map.insert(QStringLiteral("dueDate"), dueDate);
        map.insert(QStringLiteral("info"), info);
        map.insert(QStringLiteral("tags"), tags);
        map.insert(QStringLiteral("tagsText"), tags.join(QStringLiteral(", ")));
        map.insert(QStringLiteral("status"), status());
        map.insert(QStringLiteral("paid"), isSettled);
        map.insert(QStringLiteral("daysUntil"), days);
        map.insert(QStringLiteral("overdue"), !isSettled && days != INT_MAX && days < 0);
        map.insert(QStringLiteral("dueSoon"), !isSettled && days != INT_MAX && days >= 0 && days <= reminderDays);
        map.insert(QStringLiteral("createdAt"), createdAt);
        map.insert(QStringLiteral("updatedAt"), updatedAt);
        map.insert(QStringLiteral("entries"), entryMaps());
        map.insert(QStringLiteral("entryCount"), entries.size());
        return map;
    }

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), id);
        obj.insert(QStringLiteral("name"), name);
        if (!phone.isEmpty())
            obj.insert(QStringLiteral("phone"), phone);
        if (!dueDate.isEmpty())
            obj.insert(QStringLiteral("due_date"), dueDate);
        if (!info.isEmpty())
            obj.insert(QStringLiteral("info"), info);
        if (!tags.isEmpty())
            obj.insert(QStringLiteral("tags"), QJsonArray::fromStringList(tags));
        if (!createdAt.isEmpty())
            obj.insert(QStringLiteral("created_at"), createdAt);
        if (!updatedAt.isEmpty())
            obj.insert(QStringLiteral("updated_at"), updatedAt);

        QJsonArray arr;
        for (const auto &entry : entries)
            arr.append(entry.toJson());
        obj.insert(QStringLiteral("entries"), arr);
        return obj;
    }

    static Account fromJson(const QJsonObject &obj, bool *ok = nullptr)
    {
        Account account;
        account.id = obj.value(QStringLiteral("id")).toString().trimmed();
        account.name = obj.value(QStringLiteral("name")).toString();
        account.phone = obj.value(QStringLiteral("phone")).toString();
        account.dueDate = obj.value(QStringLiteral("due_date")).toString();
        account.info = obj.value(QStringLiteral("info")).toString();
        account.createdAt = obj.value(QStringLiteral("created_at")).toString();
        account.updatedAt = obj.value(QStringLiteral("updated_at")).toString();

        const QJsonArray tagArr = obj.value(QStringLiteral("tags")).toArray();
        QStringList parsedTags;
        for (const auto &tagVal : tagArr)
            parsedTags.append(tagVal.toString());
        account.tags = normaliseTags(parsedTags);

        const QJsonValue entriesVal = obj.value(QStringLiteral("entries"));
        if (!entriesVal.isUndefined() && !entriesVal.isArray()) {
            if (ok)
                *ok = false;
            return {};
        }

        const QJsonArray entriesArr = entriesVal.toArray();
        account.entries.reserve(entriesArr.size());
        for (const auto &val : entriesArr) {
            if (!val.isObject()) {
                if (ok)
                    *ok = false;
                return {};
            }
            bool entryOk = false;
            const Entry entry = Entry::fromJson(val.toObject(), &entryOk);
            if (!entryOk) {
                if (ok)
                    *ok = false;
                return {};
            }
            account.entries.append(entry);
        }

        if (account.id.isEmpty())
            account.id = newUuid();
        if (ok)
            *ok = true;
        return account;
    }

    bool metadataEquals(const Account &other) const
    {
        return name == other.name && phone == other.phone && dueDate == other.dueDate
               && info == other.info && tags == other.tags;
    }
};
