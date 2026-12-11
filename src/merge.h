#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QVector>

#include "account.h"

#include <algorithm>

namespace LedgerMerge {

template <typename T>
inline T pickThreeWay(const T &base, const T &ours, const T &theirs,
                      const QString &oursTime, const QString &theirsTime)
{
    if (ours == theirs)
        return ours;
    if (ours == base)
        return theirs;
    if (theirs == base)
        return ours;
    return theirsTime > oursTime ? theirs : ours;
}

inline Entry mergeEntry(const Entry *base, const Entry &ours, const Entry &theirs,
                        const QString &oursAccountTime, const QString &theirsAccountTime)
{
    const QString &oursTime = ours.updatedAt.isEmpty() ? oursAccountTime : ours.updatedAt;
    const QString &theirsTime = theirs.updatedAt.isEmpty() ? theirsAccountTime : theirs.updatedAt;

    if (!base)
        return theirsTime > oursTime ? theirs : ours;

    Entry out;
    out.id = ours.id;
    out.date = pickThreeWay(base->date, ours.date, theirs.date, oursTime, theirsTime);
    out.type = pickThreeWay(base->type, ours.type, theirs.type, oursTime, theirsTime);
    out.amountMinor = pickThreeWay(base->amountMinor, ours.amountMinor, theirs.amountMinor,
                                   oursTime, theirsTime);
    out.desc = pickThreeWay(base->desc, ours.desc, theirs.desc, oursTime, theirsTime);
    out.updatedAt = std::max(oursTime, theirsTime);
    return out;
}

inline QVector<Entry> mergeEntries(const Account *base, const Account &ours, const Account &theirs)
{
    QHash<QString, Entry> baseMap, oursMap, theirsMap;
    QStringList order;

    if (base) {
        for (const auto &e : base->entries)
            baseMap.insert(e.id, e);
    }
    for (const auto &e : ours.entries) {
        oursMap.insert(e.id, e);
        order.append(e.id);
    }
    for (const auto &e : theirs.entries) {
        theirsMap.insert(e.id, e);
        if (!oursMap.contains(e.id))
            order.append(e.id);
    }

    QVector<Entry> merged;
    merged.reserve(order.size());

    for (const QString &id : order) {
        const bool inBase = baseMap.contains(id);
        const bool inOurs = oursMap.contains(id);
        const bool inTheirs = theirsMap.contains(id);

        if (inOurs && inTheirs) {
            const Entry *basePtr = inBase ? &baseMap[id] : nullptr;
            merged.append(mergeEntry(basePtr, oursMap[id], theirsMap[id],
                                     ours.updatedAt, theirs.updatedAt));
        } else if (inOurs && !inTheirs) {
            if (!inBase || !(oursMap[id] == baseMap[id]))
                merged.append(oursMap[id]);
        } else if (!inOurs && inTheirs) {
            if (!inBase || !(theirsMap[id] == baseMap[id]))
                merged.append(theirsMap[id]);
        }
    }

    std::stable_sort(merged.begin(), merged.end(), [](const Entry &a, const Entry &b) {
        return a.date < b.date;
    });
    return merged;
}

inline Account mergeAccount(const Account *base, const Account &ours, const Account &theirs)
{
    Account out;
    out.id = ours.id;
    const QString &oursTime = ours.updatedAt;
    const QString &theirsTime = theirs.updatedAt;

    if (base) {
        out.name = pickThreeWay(base->name, ours.name, theirs.name, oursTime, theirsTime);
        out.phone = pickThreeWay(base->phone, ours.phone, theirs.phone, oursTime, theirsTime);
        out.dueDate = pickThreeWay(base->dueDate, ours.dueDate, theirs.dueDate, oursTime, theirsTime);
        out.info = pickThreeWay(base->info, ours.info, theirs.info, oursTime, theirsTime);
        out.tags = pickThreeWay(base->tags, ours.tags, theirs.tags, oursTime, theirsTime);
    } else {
        const bool preferTheirs = theirsTime > oursTime;
        out.name = preferTheirs ? theirs.name : ours.name;
        out.phone = preferTheirs ? theirs.phone : ours.phone;
        out.dueDate = preferTheirs ? theirs.dueDate : ours.dueDate;
        out.info = preferTheirs ? theirs.info : ours.info;
        out.tags = normaliseTags(ours.tags + theirs.tags);
    }

    if (ours.createdAt.isEmpty())
        out.createdAt = theirs.createdAt;
    else if (theirs.createdAt.isEmpty())
        out.createdAt = ours.createdAt;
    else
        out.createdAt = std::min(ours.createdAt, theirs.createdAt);

    out.updatedAt = std::max(oursTime, theirsTime);
    out.entries = mergeEntries(base, ours, theirs);
    return out;
}

inline bool parseAccounts(const QJsonObject &doc, QVector<Account> *accountsOut)
{
    if (doc.value(QStringLiteral("version")).toInt() != kLedgerSchemaVersion)
        return false;
    const QJsonValue accountsVal = doc.value(QStringLiteral("accounts"));
    if (!accountsVal.isArray())
        return false;
    const QJsonArray arr = accountsVal.toArray();
    QVector<Account> list;
    list.reserve(arr.size());
    for (const auto &val : arr) {
        if (!val.isObject())
            return false;
        bool ok = false;
        const Account acc = Account::fromJson(val.toObject(), &ok);
        if (!ok)
            return false;
        list.append(acc);
    }
    *accountsOut = std::move(list);
    return true;
}

inline bool mergeDocuments(const QJsonObject &baseDoc, const QJsonObject &oursDoc,
                           const QJsonObject &theirsDoc, QJsonObject *mergedDocOut)
{
    QVector<Account> baseList, oursList, theirsList;
    if (!parseAccounts(baseDoc, &baseList) || !parseAccounts(oursDoc, &oursList)
        || !parseAccounts(theirsDoc, &theirsList)) {
        return false;
    }

    QHash<QString, Account> baseMap, oursMap, theirsMap;
    QStringList order;

    for (const auto &a : baseList)
        baseMap.insert(a.id, a);
    for (const auto &a : oursList) {
        oursMap.insert(a.id, a);
        order.append(a.id);
    }
    for (const auto &a : theirsList) {
        theirsMap.insert(a.id, a);
        if (!oursMap.contains(a.id))
            order.append(a.id);
    }

    QJsonArray mergedAccounts;
    for (const QString &id : order) {
        const bool inBase = baseMap.contains(id);
        const bool inOurs = oursMap.contains(id);
        const bool inTheirs = theirsMap.contains(id);

        if (inOurs && inTheirs) {
            const Account *basePtr = inBase ? &baseMap[id] : nullptr;
            mergedAccounts.append(mergeAccount(basePtr, oursMap[id], theirsMap[id]).toJson());
        } else if (inOurs && !inTheirs) {
            if (!inBase) {
                mergedAccounts.append(oursMap[id].toJson());
            } else {
                const Account &b = baseMap[id];
                const Account &o = oursMap[id];
                if (!o.metadataEquals(b) || o.entries != b.entries)
                    mergedAccounts.append(o.toJson());
            }
        } else if (!inOurs && inTheirs) {
            if (!inBase) {
                mergedAccounts.append(theirsMap[id].toJson());
            } else {
                const Account &b = baseMap[id];
                const Account &t = theirsMap[id];
                if (!t.metadataEquals(b) || t.entries != b.entries)
                    mergedAccounts.append(t.toJson());
            }
        }
    }

    QJsonObject result;
    result.insert(QStringLiteral("version"), kLedgerSchemaVersion);
    result.insert(QStringLiteral("accounts"), mergedAccounts);
    *mergedDocOut = result;
    return true;
}

} // namespace LedgerMerge
