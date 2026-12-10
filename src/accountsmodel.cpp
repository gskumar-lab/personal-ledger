#include "accountsmodel.h"

#include <QLocale>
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
            {PaymentCountRole, "paymentCount"}};
}

void AccountsModel::setAccounts(const QJsonArray &accounts)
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
    return m_accounts.at(row).toMap();
}

void AccountsModel::rebuild()
{
    const bool wasEmpty = m_accounts.isEmpty();
    beginResetModel();
    m_accounts.clear();

    QVector<Account> all;
    all.reserve(m_source.size());
    for (const auto &value : m_source)
        all.append(accountFromJson(value.toObject()));

    const QString search = m_search.trimmed().toLower();
    for (const auto &account : all) {
        if (m_filter == QLatin1String("pending") && account.settled())
            continue;
        if (m_filter == QLatin1String("receive") && (account.settled() || account.remaining() <= 0))
            continue;
        if (m_filter == QLatin1String("give") && (account.settled() || account.remaining() > 0))
            continue;
        if (m_filter == QLatin1String("paid") && !account.settled())
            continue;
        if (!search.isEmpty()) {
            QString haystack = account.name + QLatin1Char('\n') + account.info + QLatin1Char('\n')
                               + account.dueDate + QLatin1Char('\n') + account.id;
            for (const auto &payment : account.payments)
                haystack += QLatin1Char('\n') + payment.desc + QLatin1Char(' ') + payment.type;
            if (!haystack.toLower().contains(search))
                continue;
        }
        m_accounts.append(account);
    }

    const QDate today = QDate::currentDate();
    if (m_sort == QLatin1String("name")) {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [](const Account &a, const Account &b) {
            return QString::localeAwareCompare(a.name, b.name) < 0;
        });
    } else if (m_sort == QLatin1String("remaining")) {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [](const Account &a, const Account &b) {
            return a.remaining() > b.remaining();
        });
    } else if (m_sort == QLatin1String("newest")) {
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [](const Account &a, const Account &b) {
            return a.id.toLongLong() > b.id.toLongLong();
        });
    } else {
        // Due date first, records without one last, like sort_by(.due_date).
        std::stable_sort(m_accounts.begin(), m_accounts.end(), [&today](const Account &a, const Account &b) {
            const int left = a.daysUntil(today), right = b.daysUntil(today);
            return left < right;
        });
    }

    endResetModel();
    ++m_revision;
    emit revisionChanged();
    emit countChanged();
    if (wasEmpty && !m_accounts.isEmpty())
        emit countChanged();
}

QVariant AccountsModel::roleValue(const Account &account, int role) const
{
    const QDate today = QDate::currentDate();
    const int days = account.daysUntil(today);
    switch (role) {
    case IdRole:
        return account.id;
    case NameRole:
        return account.name;
    case AmountRole:
        return account.amount;
    case AmountPaidRole:
        return account.amountPaid;
    case RemainingRole:
        return account.remaining();
    case DueDateRole:
        return account.dueDate;
    case InfoRole:
        return account.info;
    case StatusRole:
        return account.status;
    case PaidRole:
        return account.settled();
    case DaysUntilRole:
        return days;
    case OverdueRole:
        return !account.settled() && days != INT_MAX && days < 0;
    case DueSoonRole:
        return !account.settled() && days != INT_MAX && days >= 0 && days <= 7;
    case PhoneRole:
        return account.phone();
    case PaymentCountRole:
        return account.payments.size();
    default:
        return {};
    }
}
