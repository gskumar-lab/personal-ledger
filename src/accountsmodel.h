#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QString>
#include <QVector>

#include "account.h"

// The filtered, sorted view of the ledger that the window lists. The model
// owns no data of its own: Ledger rebuilds it from the JSON document, so the
// file stays the single source of truth.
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
        PaymentCountRole
    };
    Q_ENUM(Role)

    explicit AccountsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setAccounts(const QJsonArray &accounts);
    void setFilter(const QString &filter);
    void setSort(const QString &sort);
    void setSearch(const QString &search);

    QString filter() const { return m_filter; }
    QString sortMode() const { return m_sort; }
    QString search() const { return m_search; }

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

    QJsonArray m_source;
    QVector<Account> m_accounts;
    QString m_filter = QStringLiteral("pending");
    QString m_sort = QStringLiteral("due");
    QString m_search;
    int m_revision = 0;
};
