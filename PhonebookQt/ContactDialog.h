#pragma once

#include "Contact.h"
#include <QDialog>
#include <QString>
#include <optional>

class QLineEdit;
class QTableWidget;

// Form used for both adding and editing contacts. All fields are editable.
class ContactDialog : public QDialog {
public:
    explicit ContactDialog(QWidget *parent = nullptr, const Contact *existing = nullptr);
    Contact contact() const;

private:
    QLineEdit *firstNameEdit_;
    QLineEdit *lastNameEdit_;
    QLineEdit *patronymicEdit_;
    QLineEdit *addressEdit_;
    QLineEdit *birthDateEdit_;
    QLineEdit *emailEdit_;
    QTableWidget *phoneTable_;
    std::optional<Contact> result_;

    void insertPhone(const QString &number, PhoneType type);
    void addPhone();
    void editPhone();
    void removePhone();
    void validateAndAccept();
};
