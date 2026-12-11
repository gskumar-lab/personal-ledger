#include "accountsmodel.h"

#include <algorithm>

AccountsModel::AccountsModel(QObject *parent) : QAbstractListModel(parent) {}

int AccountsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_accounts.size();
}

QVariant AccountsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_accounts.size())
        return {};
    return roleValue(m_accounts.at(index.row()), role);
}

QHash<int, QByteArray> AccountsModel::roleNames() const
{
    return {{IdRole, "id"},
            {NameRole, "name"},
            {AmountRole, "amount"},
            {AmountPaidRole, "amountPaid"},
            {RemainingRole, "remaining"},
            {DueDateRole, "dueDate"},
            {InfoRole, "info"},
            {StatusRole, "status"},
            {PaidRole, "paid"},
            {DaysUntilRole, "daysUntil"},
            {OverdueRole, "overdue"},
            {DueSoonRole, "dueSoon"},
            {PhoneRole, "phone"},
            {TagsRole, "tags"},
            {TagsTextRole, "tagsText"},
            {EntryCountRole, "entryCount"}};
}

void AccountsModel::setAccounts(const QVector<Account> &accounts)
{
    m_source = accounts;
    rebuild();
}

void AccountsModel::setFilter(const QString &filter)
{
    if (filter == m_filter)
        return;
    m_filter = filter;
    rebuild();
}

void AccountsModel::setTagFilter(const QString &tag)
{
    const QString cleaned = tag.trimmed();
    if (cleaned == m_tagFilter)
        return;
    m_tagFilter = cleaned;
    rebuild();
}

void AccountsModel::setSort(const QString &sort)
{
    if (sort == m_sort)
        return;
    m_sort = sort;
    rebuild();
}

void AccountsModel::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    rebuild();
}

void AccountsModel::setReminderDays(int days)
{
    const int clamped = qBound(1, days, 90);
    if (clamped == m_reminderDays)
        return;
    m_reminderDays = clamped;
    rebuild();
}

int AccountsModel::rowOf(const QString &id) const
{
    if (id.isEmpty())
        return -1;
    for (int row = 0; row < m_accounts.size(); ++row)
        if (m_accounts.at(row).id == id)
            return row;
    return -1;
}

QString AccountsModel::idAt(int row) const
{
    if (row < 0 || row >= m_accounts.size())
        return {};
    return m_accounts.at(row).id;
}

QVariantMap AccountsModel::get(int row) const
{
    if (row < 0 || row >= m_accounts.size())
        return {};
    return m_accounts.at(row).toMap(QDate::currentDate(), m_reminderDays);
}

void AccountsModel::rebuild()
{
    beginResetModel();
    m_accounts.clear();

    const QDate today = QDate::currentDate();
    const QString search = m_search.trimmed().toLower();
    const QString tagNeedle = m_tagFilter.trimmed().toLower();

    for (const auto &account : m_source) {
        const qint64 rem = account.remainingMinor();
        const bool settled = (rem == 0);
        const int days = account.daysUntil(today);

        if (m_filter == QLatin1String("pending") && settled)
            continue;
        if (m_filter == QLatin1String("receive") && (settled || rem <= 0))
            continue;
        if (m_filter == QLatin1String("give") && (settled || rem >= 0))
            continue;
        if (m_filter == QLatin1String("paid") && !settled)
            continue;
        if (m_filter == QLatin1String("overdue") && (settled || days == INT_MAX || days >= 0))
            continue;
        if (m_filter == QLatin1String("due_soon")
            && (settled || days == INT_MAX || days < 0 || days > m_reminderDays)) {
            continue;
        }

        if (!tagNeedle.isEmpty()) {
            bool hasTag = false;
            for (const QString &tag : account.tags) {
                if (tag.toLower() == tagNeedle) {
                    hasTag = true;
                    break;
                }
            }
            if (!hasTag)
                continue;
        }

        if (!search.isEmpty()) {
            QString haystack = account.name + QLatin1Char('\n') + account.phone + QLatin1Char('\n')
                               + account.info + QLatin1Char('\n') + account.dueDate + QLatin1Char('\n')
                               + account.tags.join(QLatin1Char(' ')) + QLatin1Char('\n') + account.id;
            for (const auto &entry : account.entries)
                haystack += QLatin1Char('\n') + entry.desc + QLatin1Char(' ') + entry.type;
            if (!haystack.toLower().contains(search))
                continue;
        }
        m_accounts.append(account);
    }

    if (m_sort == QLatin1String("name")) {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [](const Account &a, const Account &b) {
            return QString::localeAwareCompare(a.name, b.name) < 0;
        });
    } else if (m_sort == QLatin1String("remaining")) {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [](const Account &a, const Account &b) {
            return a.remainingMinor() > b.remainingMinor();
        });
    } else if (m_sort == QLatin1String("newest")) {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [](const Account &a, const Account &b) {
            if (a.createdAt != b.createdAt)
                return a.createdAt > b.createdAt;
            return a.id > b.id;
        });
    } else {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [&today](const Account &a, const Account &b) {
            const int left = a.daysUntil(today), right = b.daysUntil(today);
            if (left != right)
                return left < right;
            return QString::localeAwareCompare(a.name, b.name) < 0;
        });
    }

    endResetModel();
    ++m_revision;
    emit revisionChanged();
    emit countChanged();
}

QVariant AccountsModel::roleValue(const Account &account, int role) const
{
    const QDate today = QDate::currentDate();
    const int days = account.daysUntil(today);
    const bool settled = account.settled();
    switch (role) {
    case IdRole:
        return account.id;
    case NameRole:
        return account.name;
    case AmountRole:
        return minorToDouble(account.totalGaveMinor());
    case AmountPaidRole:
        return minorToDouble(account.totalGotMinor());
    case RemainingRole:
        return minorToDouble(account.remainingMinor());
    case DueDateRole:
        return account.dueDate;
    case InfoRole:
        return account.info;
    case StatusRole:
        return account.status();
    case PaidRole:
        return settled;
    case DaysUntilRole:
        return days;
    case OverdueRole:
        return !settled && days != INT_MAX && days < 0;
    case DueSoonRole:
        return !settled && days != INT_MAX && days >= 0 && days <= m_reminderDays;
    case PhoneRole:
        return account.effectivePhone();
    case TagsRole:
        return account.tags;
    case TagsTextRole:
        return account.tags.join(QStringLiteral(", "));
    case EntryCountRole:
        return account.entries.size();
    default:
        return {};
    }
}
