#pragma once

#include "IContactStorage.h"
#include <QSqlDatabase>
#include <QString>

struct PostgresConfig {
    QString host = QStringLiteral("localhost");
    int port = 5432;
    QString database = QStringLiteral("phonebook_db");
    QString user = QStringLiteral("postgres");
    QString password;
};

// PostgreSQL implementation of the same storage interface as FileStorage.
class DatabaseStorage : public IContactStorage {
public:
    DatabaseStorage();
    ~DatabaseStorage() override;

    bool connectTo(const PostgresConfig &config);
    void disconnect();
    bool isConnected() const;
    QString lastError() const;
    bool save(const ContactManager &manager) const override;
    bool load(ContactManager &manager) const override;

private:
    bool ensureSchema();
    mutable QSqlDatabase database_;
    QString connectionName_;
    mutable QString error_;
};
