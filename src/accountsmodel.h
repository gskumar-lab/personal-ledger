#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVector>

#include "account.h"

// The filtered, sorted view of the ledger that the window lists.
class AccountsModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        NameRole,
        AmountRole,
        AmountPaidRole,
        RemainingRole,
        DueDateRole,
        InfoRole,
        StatusRole,
        PaidRole,
        DaysUntilRole,
        OverdueRole,
        DueSoonRole,
        PhoneRole,
        TagsRole,
        TagsTextRole,
        EntryCountRole
    };
    Q_ENUM(Role)

    explicit AccountsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setAccounts(const QVector<Account> &accounts);
    void setFilter(const QString &filter);
    void setTagFilter(const QString &tag);
    void setSort(const QString &sort);
    void setSearch(const QString &search);
    void setReminderDays(int days);

    QString filter() const { return m_filter; }
    QString tagFilter() const { return m_tagFilter; }
    QString sortMode() const { return m_sort; }
    QString search() const { return m_search; }
    int reminderDays() const { return m_reminderDays; }

    int revision() const { return m_revision; }

    Q_INVOKABLE int rowOf(const QString &id) const;
    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void countChanged();
    void revisionChanged();

private:
    void rebuild();
    QVariant roleValue(const Account &account, int role) const;

    QVector<Account> m_source;
    QVector<Account> m_accounts;
    QString m_filter = QStringLiteral("all");
    QString m_tagFilter;
    QString m_sort = QStringLiteral("due");
    QString m_search;
    int m_reminderDays = 7;
    int m_revision = 0;
};
