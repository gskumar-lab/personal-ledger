#pragma once

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <climits>
#include <cmath>

// One money movement against an account. The TUI has always stored these as
// {"date", "amount", "type": "accept"|"give", "desc"}; keeping that shape
// means both apps can read the same ~/.fintui/data.json.
struct Payment {
    QString date;
    double amount = 0;
    QString type = QStringLiteral("accept");
    QString desc;
    bool initial = false;
};

// The original file stores amount as a string (jq takes it through tonumber)
// and amount_paid as a number. It is read the same lenient way here so old
// records keep working even when they hold "1,200" or "₹500".
inline double ledgerNumber(const QJsonValue &value)
{
    if (value.isString()) {
        QString cleaned = value.toString();
        cleaned.remove(QRegularExpression(QStringLiteral("[^0-9.\\-]")));
        return cleaned.toDouble();
    }
    return value.toDouble();
}

inline QString amountToText(double value)
{
    if (std::abs(value - std::round(value)) < 0.0005)
        return QString::number(static_cast<qint64>(std::llround(value)));
    return QString::number(value, 'f', 2);
}

// Parses what a person typed into an amount. Returns false for text that is
// not a number at all, so callers can explain the problem instead of storing
// a broken value that the TUI's tonumber would choke on.
inline bool parseAmountText(const QString &text, double *value)
{
    QString cleaned = text;
    cleaned.remove(QRegularExpression(QStringLiteral("[^0-9.\\-]")));
    if (cleaned.isEmpty())
        return false;
    bool ok = false;
    const double parsed = cleaned.toDouble(&ok);
    if (!ok || !std::isfinite(parsed))
        return false;
    *value = parsed;
    return true;
}

inline QDate ledgerDate(const QString &text)
{
    return QDate::fromString(text.trimmed(), QStringLiteral("yyyy-MM-dd"));
}

struct Account {
    QString id;
    QString name;
    double amount = 0;
    double amountPaid = 0;
    QVector<Payment> payments;
    QString dueDate;
    QString info;
    QString status = QStringLiteral("pending");

    double remaining() const { return amount - amountPaid; }
    bool settled() const { return status == QStringLiteral("paid"); }

    QDate due() const { return ledgerDate(dueDate); }

    // Days from today to the due date; INT_MAX when there is no valid date so
    // reminders and sorting simply leave the record alone.
    int daysUntil(const QDate &today = QDate::currentDate()) const
    {
        const QDate date = due();
        return date.isValid() ? static_cast<int>(today.daysTo(date)) : INT_MAX;
    }

    // The TUI greps the first 10-12 digit run out of the notes for the
    // WhatsApp number; do the same, dropping the leading plus.
    QString phone() const
    {
        const QRegularExpression expression(QStringLiteral("\\+?[0-9]{10,12}"));
        const auto match = expression.match(info);
        QString number = match.hasMatch() ? match.captured(0) : QString();
        number.remove(QLatin1Char('+'));
        number.remove(QLatin1Char(' '));
        return number;
    }

    QVariantList paymentMaps() const
    {
        QVariantList list;
        for (const auto &payment : payments) {
            QVariantMap map;
            map.insert(QStringLiteral("date"), payment.date);
            map.insert(QStringLiteral("amount"), payment.amount);
            map.insert(QStringLiteral("type"), payment.type);
            map.insert(QStringLiteral("desc"), payment.desc);
            map.insert(QStringLiteral("initial"), payment.initial);
            list.append(map);
        }
        return list;
    }

    QVariantMap toMap(const QDate &today = QDate::currentDate()) const
    {
        QVariantMap map;
        map.insert(QStringLiteral("id"), id);
        map.insert(QStringLiteral("name"), name);
        map.insert(QStringLiteral("amount"), amount);
        map.insert(QStringLiteral("amountPaid"), amountPaid);
        map.insert(QStringLiteral("remaining"), remaining());
        map.insert(QStringLiteral("dueDate"), dueDate);
        map.insert(QStringLiteral("info"), info);
        map.insert(QStringLiteral("status"), status);
        map.insert(QStringLiteral("paid"), settled());
        map.insert(QStringLiteral("daysUntil"), daysUntil(today));
        map.insert(QStringLiteral("phone"), phone());
        map.insert(QStringLiteral("payments"), paymentMaps());
        return map;
    }
};

inline Account accountFromJson(const QJsonObject &object)
{
    Account account;
    account.id = object.value(QStringLiteral("id")).toVariant().toString();
    account.name = object.value(QStringLiteral("name")).toString();
    account.amount = ledgerNumber(object.value(QStringLiteral("amount")));
    account.amountPaid = ledgerNumber(object.value(QStringLiteral("amount_paid")));
    account.dueDate = object.value(QStringLiteral("due_date")).toString();
    account.info = object.value(QStringLiteral("info")).toString();
    account.status = object.value(QStringLiteral("status")).toString();
    if (account.status.isEmpty())
        account.status = QStringLiteral("pending");

    const auto payments = object.value(QStringLiteral("payments")).toArray();
    for (const auto &value : payments) {
        const auto paymentObject = value.toObject();
        Payment payment;
        payment.date = paymentObject.value(QStringLiteral("date")).toString();
        payment.amount = ledgerNumber(paymentObject.value(QStringLiteral("amount")));
        payment.type = paymentObject.value(QStringLiteral("type")).toString();
        if (payment.type.isEmpty())
            payment.type = QStringLiteral("accept");
        payment.desc = paymentObject.value(QStringLiteral("desc")).toString();
        payment.initial = paymentObject.value(QStringLiteral("initial")).toBool(false);
        account.payments.append(payment);
    }
    return account;
}

// jq wrote strings quoted and numbers bare; the same is done here so an
// exported file looks like the one the TUI produced.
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
