#include "DatabaseStorage.h"
#include "ContactManager.h"

#include <QHash>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>
#include <vector>
#include <utility>

namespace {
std::string utf8(const QString &value) {
    return value.toUtf8().toStdString();
}
QString qtText(const std::string &value) {
    return QString::fromUtf8(value.c_str());
}
}

DatabaseStorage::DatabaseStorage()
    : connectionName_(QStringLiteral("oop_phonebook_postgresql")) {}

DatabaseStorage::~DatabaseStorage() { disconnect(); }

void DatabaseStorage::disconnect() {
    if (!database_.isValid()) return;
    database_.close();
    database_ = QSqlDatabase(); // release handle before removing named connection
    QSqlDatabase::removeDatabase(connectionName_);
}

bool DatabaseStorage::isConnected() const {
    return database_.isValid() && database_.isOpen();
}

QString DatabaseStorage::lastError() const { return error_; }

bool DatabaseStorage::connectTo(const PostgresConfig &config) {
    disconnect();
    error_.clear();
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QPSQL"))) {
        error_ = QStringLiteral("QPSQL driver not found. Check the Qt SQL plugin (qsqlpsql) and the libpq library in your Qt installation.");
        return false;
    }
    database_ = QSqlDatabase::addDatabase(QStringLiteral("QPSQL"), connectionName_);
    database_.setHostName(config.host);
    database_.setPort(config.port);
    database_.setDatabaseName(config.database);
    database_.setUserName(config.user);
    database_.setPassword(config.password);
    if (!database_.open()) {
        error_ = database_.lastError().text();
        disconnect();
        return false;
    }
    if (!ensureSchema()) {
        disconnect();
        return false;
    }
    return true;
}

bool DatabaseStorage::ensureSchema() {
    QSqlQuery query(database_);
    const QStringList ddl = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS contacts ("
          "id BIGSERIAL PRIMARY KEY, position INTEGER NOT NULL,"
          "first_name TEXT NOT NULL, last_name TEXT NOT NULL,"
          "patronymic TEXT NOT NULL DEFAULT '', address TEXT NOT NULL DEFAULT '',"
          "birth_date DATE NULL, email TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS contact_phones ("
          "id BIGSERIAL PRIMARY KEY, contact_id BIGINT NOT NULL REFERENCES contacts(id) ON DELETE CASCADE,"
          "position INTEGER NOT NULL, number TEXT NOT NULL,"
          "phone_type INTEGER NOT NULL CHECK (phone_type BETWEEN 1 AND 3))")
    };
    for (const auto &sql : ddl) {
        if (!query.exec(sql)) {
            error_ = query.lastError().text();
            return false;
        }
    }
    return true;
}

bool DatabaseStorage::save(const ContactManager &manager) const {
    error_.clear();
    if (!isConnected()) {
        error_ = QStringLiteral("Not connected to PostgreSQL.");
        return false;
    }
    if (!database_.transaction()) {
        error_ = database_.lastError().text();
        return false;
    }
    auto rollback = [this]() { database_.rollback(); return false; };
    QSqlQuery cleanup(database_);
    if (!cleanup.exec(QStringLiteral("DELETE FROM contacts"))) {
        error_ = cleanup.lastError().text();
        return rollback();
    }
    QSqlQuery contactInsert(database_);
    if (!contactInsert.prepare(QStringLiteral(
         "INSERT INTO contacts (position, first_name, last_name, patronymic, address, birth_date, email) "
         "VALUES (:position, :first_name, :last_name, :patronymic, :address, :birth_date, :email) "
         "RETURNING id"))) {
        error_ = contactInsert.lastError().text();
        return rollback();
    }
    QSqlQuery phoneInsert(database_);
    if (!phoneInsert.prepare(QStringLiteral(
        "INSERT INTO contact_phones (contact_id, position, number, phone_type) "
        "VALUES (:contact_id, :position, :number, :phone_type)"))) {
        error_ = phoneInsert.lastError().text();
        return rollback();
    }
    for (std::size_t i = 0; i < manager.size(); ++i) {
        const Contact &c = manager.all()[i];
        contactInsert.bindValue(QStringLiteral(":position"), static_cast<int>(i));
        contactInsert.bindValue(QStringLiteral(":first_name"), qtText(c.getFirstName()));
        contactInsert.bindValue(QStringLiteral(":last_name"), qtText(c.getLastName()));
        contactInsert.bindValue(QStringLiteral(":patronymic"), qtText(c.getPatronymic()));
        contactInsert.bindValue(QStringLiteral(":address"), qtText(c.getAddress()));
        if (c.getBirthDate().empty())
            contactInsert.bindValue(QStringLiteral(":birth_date"), QVariant());
        else
            contactInsert.bindValue(QStringLiteral(":birth_date"), qtText(c.getBirthDate()));
        contactInsert.bindValue(QStringLiteral(":email"), qtText(c.getEmail()));
        if (!contactInsert.exec() || !contactInsert.next()) {
            error_ = contactInsert.lastError().text();
            return rollback();
        }
        const qint64 id = contactInsert.value(0).toLongLong();
        contactInsert.finish();
        for (std::size_t j = 0; j < c.getPhoneNumbers().size(); ++j) {
            const PhoneNumber &p = c.getPhoneNumbers()[j];
            phoneInsert.bindValue(QStringLiteral(":contact_id"), id);
            phoneInsert.bindValue(QStringLiteral(":position"), static_cast<int>(j));
            phoneInsert.bindValue(QStringLiteral(":number"), qtText(p.getNumber()));
            phoneInsert.bindValue(QStringLiteral(":phone_type"), static_cast<int>(p.getType()));
            if (!phoneInsert.exec()) {
                error_ = phoneInsert.lastError().text();
                return rollback();
            }
        }
    }
    if (!database_.commit()) {
        error_ = database_.lastError().text();
        return rollback();
    }
    return true;
}

bool DatabaseStorage::load(ContactManager &manager) const {
    error_.clear();
    if (!isConnected()) {
        error_ = QStringLiteral("Not connected to PostgreSQL.");
        return false;
    }
    QHash<qint64, std::vector<PhoneNumber>> phones;
    {
        QSqlQuery q(database_);
        if (!q.exec(QStringLiteral("SELECT contact_id, number, phone_type "
                    "FROM contact_phones ORDER BY contact_id, position, id"))) {
            error_ = q.lastError().text();
            return false;
        }
        while (q.next()) {
            const int type = q.value(2).toInt();
            if (type < 1 || type > 3) {
                error_ = QStringLiteral("An invalid phone type was found in the database.");
                return false;
            }
            phones[q.value(0).toLongLong()].emplace_back(
                utf8(q.value(1).toString()), static_cast<PhoneType>(type));
        }
    }
    QSqlQuery q(database_);
    if (!q.exec(QStringLiteral("SELECT id, first_name, last_name, patronymic, address, "
           "COALESCE(TO_CHAR(birth_date, 'YYYY-MM-DD'), ''), email "
           "FROM contacts ORDER BY position, id"))) {
        error_ = q.lastError().text();
        return false;
    }
    std::vector<Contact> loaded;
    while (q.next()) {
        const qint64 id = q.value(0).toLongLong();
        const auto phoneList = phones.value(id);
        if (phoneList.empty()) {
            error_ = QStringLiteral("A contact in the database is missing its required phone number.");
            return false;
        }
        Contact c(utf8(q.value(1).toString()), utf8(q.value(2).toString()),
                  utf8(q.value(6).toString()), phoneList.front());
        c.setPatronymic(utf8(q.value(3).toString()));
        c.setAddress(utf8(q.value(4).toString()));
        c.setBirthDate(utf8(q.value(5).toString()));
        for (std::size_t i = 1; i < phoneList.size(); ++i)
            c.addPhoneNumber(phoneList[i]);
        loaded.push_back(std::move(c));
    }
    manager.replaceAll(std::move(loaded)); // only replace after a complete read
    return true;
}
