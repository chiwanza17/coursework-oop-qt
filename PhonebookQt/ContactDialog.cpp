#include "ContactDialog.h"
#include "ContactValidator.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <utility>

namespace {
std::string utf8(const QString &value) {
    return value.toUtf8().toStdString();
}

QString qtext(const std::string &value) {
    return QString::fromUtf8(value.c_str());
}

QString phoneTypeLabel(PhoneType type) {
    switch (type) {
        case PhoneType::Home:    return QStringLiteral("Home");
        case PhoneType::Work:    return QStringLiteral("Work");
        case PhoneType::Service: return QStringLiteral("Service");
    }
    return QStringLiteral("Other");
}

// Return true only after a valid number and its type are entered.
bool requestPhone(QWidget *parent, QString &number, PhoneType &type) {
    QDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("Phone number"));
    dialog.setMinimumWidth(430);

    // Layouts must stay alive until the dialog closes. Qt owns these heap objects.
    auto *vertical = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    auto *numberEdit = new QLineEdit(number, &dialog);
    numberEdit->setPlaceholderText(QStringLiteral("+7(812)123-45-67"));
    auto *typeBox = new QComboBox(&dialog);
    typeBox->addItem(QStringLiteral("Home"), static_cast<int>(PhoneType::Home));
    typeBox->addItem(QStringLiteral("Work"), static_cast<int>(PhoneType::Work));
    typeBox->addItem(QStringLiteral("Service"), static_cast<int>(PhoneType::Service));
    typeBox->setCurrentIndex(typeBox->findData(static_cast<int>(type)));

    form->addRow(QStringLiteral("Number:"), numberEdit);
    form->addRow(QStringLiteral("Type:"), typeBox);
    vertical->addLayout(form);
    vertical->addWidget(new QLabel(
        QStringLiteral("Accepted formats: +78121234567, 88121234567,\n"
                       "+7(812)1234567, 8(812)1234567,\n"
                       "+7(812)123-45-67, 8(812)123-45-67"), &dialog));

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected,
                     &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const QString cleaned = numberEdit->text().trimmed();
        if (!ContactValidator::validPhone(utf8(cleaned))) {
            QMessageBox::warning(&dialog, QStringLiteral("Invalid phone number"),
                QStringLiteral("The phone number must match one of the six accepted formats."));
            return;
        }
        number = cleaned;
        type = static_cast<PhoneType>(typeBox->currentData().toInt());
        dialog.accept();
    });
    vertical->addWidget(buttons);
    numberEdit->setFocus();
    return dialog.exec() == QDialog::Accepted;
}
} // namespace

ContactDialog::ContactDialog(QWidget *parent, const Contact *existing)
    : QDialog(parent),
      firstNameEdit_(new QLineEdit(this)),
      lastNameEdit_(new QLineEdit(this)),
      patronymicEdit_(new QLineEdit(this)),
      addressEdit_(new QLineEdit(this)),
      birthDateEdit_(new QLineEdit(this)),
      emailEdit_(new QLineEdit(this)),
      phoneTable_(new QTableWidget(this)) {
    setWindowTitle(existing ? QStringLiteral("Edit contact")
                            : QStringLiteral("New contact"));
    setMinimumSize(620, 530);
    resize(720, 630);

    auto *vertical = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    birthDateEdit_->setPlaceholderText(QStringLiteral("YYYY-MM-DD (optional)"));
    emailEdit_->setPlaceholderText(QStringLiteral("anna@gmail.com"));
    form->addRow(QStringLiteral("First name *:"), firstNameEdit_);
    form->addRow(QStringLiteral("Last name *:"), lastNameEdit_);
    form->addRow(QStringLiteral("Patronymic:"), patronymicEdit_);
    form->addRow(QStringLiteral("Address:"), addressEdit_);
    form->addRow(QStringLiteral("Date of birth:"), birthDateEdit_);
    form->addRow(QStringLiteral("Email *:"), emailEdit_);
    vertical->addLayout(form);

    vertical->addWidget(new QLabel(
        QStringLiteral("Phone numbers (at least one required):"), this));
    phoneTable_->setColumnCount(2);
    phoneTable_->setHorizontalHeaderLabels(
        {QStringLiteral("Type"), QStringLiteral("Number")});
    phoneTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    phoneTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    phoneTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    phoneTable_->horizontalHeader()->setStretchLastSection(true);
    phoneTable_->setMinimumHeight(140);
    vertical->addWidget(phoneTable_, 1);

    auto *phoneButtons = new QHBoxLayout;
    auto *add = new QPushButton(QStringLiteral("Add number"), this);
    auto *edit = new QPushButton(QStringLiteral("Edit number"), this);
    auto *remove = new QPushButton(QStringLiteral("Remove number"), this);
    phoneButtons->addWidget(add);
    phoneButtons->addWidget(edit);
    phoneButtons->addWidget(remove);
    vertical->addLayout(phoneButtons);
    connect(add, &QPushButton::clicked, this, [this] { addPhone(); });
    connect(edit, &QPushButton::clicked, this, [this] { editPhone(); });
    connect(remove, &QPushButton::clicked, this, [this] { removePhone(); });

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted,
            this, [this] { validateAndAccept(); });
    connect(buttons, &QDialogButtonBox::rejected,
            this, &QDialog::reject);
    vertical->addWidget(buttons);

    if (existing) {
        firstNameEdit_->setText(qtext(existing->getFirstName()));
        lastNameEdit_->setText(qtext(existing->getLastName()));
        patronymicEdit_->setText(qtext(existing->getPatronymic()));
        addressEdit_->setText(qtext(existing->getAddress()));
        birthDateEdit_->setText(qtext(existing->getBirthDate()));
        emailEdit_->setText(qtext(existing->getEmail()));
        for (const auto &phone : existing->getPhoneNumbers())
            insertPhone(qtext(phone.getNumber()), phone.getType());
    }
}

void ContactDialog::insertPhone(const QString &number, PhoneType type) {
    const int row = phoneTable_->rowCount();
    phoneTable_->insertRow(row);
    auto *typeItem = new QTableWidgetItem(phoneTypeLabel(type));
    typeItem->setData(Qt::UserRole, static_cast<int>(type));
    phoneTable_->setItem(row, 0, typeItem);
    phoneTable_->setItem(row, 1, new QTableWidgetItem(number));
    phoneTable_->selectRow(row);
}

void ContactDialog::addPhone() {
    QString number;
    PhoneType type = PhoneType::Home;
    if (requestPhone(this, number, type)) insertPhone(number, type);
}

void ContactDialog::editPhone() {
    const int row = phoneTable_->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("Selection"),
                                 QStringLiteral("Select a phone number to edit."));
        return;
    }
    QString number = phoneTable_->item(row, 1)->text();
    PhoneType type = static_cast<PhoneType>(
        phoneTable_->item(row, 0)->data(Qt::UserRole).toInt());
    if (requestPhone(this, number, type)) {
        phoneTable_->item(row, 0)->setText(phoneTypeLabel(type));
        phoneTable_->item(row, 0)->setData(Qt::UserRole, static_cast<int>(type));
        phoneTable_->item(row, 1)->setText(number);
    }
}

void ContactDialog::removePhone() {
    const int row = phoneTable_->currentRow();
    if (row < 0) return;
    if (phoneTable_->rowCount() <= 1) {
        QMessageBox::warning(this, QStringLiteral("Phone number required"),
                             QStringLiteral("A contact must have at least one phone number."));
        return;
    }
    phoneTable_->removeRow(row);
}

void ContactDialog::validateAndAccept() {
    const QString first = firstNameEdit_->text().trimmed();
    const QString last = lastNameEdit_->text().trimmed();
    const QString patronymic = patronymicEdit_->text().trimmed();
    const QString address = addressEdit_->text().trimmed();
    const QString birthday = birthDateEdit_->text().trimmed();
    const QString email = QString::fromStdString(
        ContactValidator::normalizeEmail(utf8(emailEdit_->text())));

    if (!ContactValidator::validName(utf8(first)) ||
        !ContactValidator::validName(utf8(last)) ||
        (!patronymic.isEmpty() && !ContactValidator::validName(utf8(patronymic)))) {
        QMessageBox::warning(this, QStringLiteral("Name validation"),
            QStringLiteral("First name, last name, and patronymic must start with a letter; "
                           "letters, digits, spaces, and hyphens are allowed, but names cannot end with a hyphen."));
        return;
    }
    if (!ContactValidator::validEmail(utf8(email))) {
        QMessageBox::warning(this, QStringLiteral("Email"),
                             QStringLiteral("Enter a valid email address, for example anna@gmail.com."));
        return;
    }
    if (!ContactValidator::validBirthDate(utf8(birthday))) {
        QMessageBox::warning(this, QStringLiteral("Date of birth"),
                             QStringLiteral("Enter a real date that is earlier than today."));
        return;
    }
    if (phoneTable_->rowCount() == 0) {
        QMessageBox::warning(this, QStringLiteral("Phone number"),
                             QStringLiteral("Add at least one phone number."));
        return;
    }

    const auto firstPhone = PhoneNumber(
        utf8(phoneTable_->item(0, 1)->text()),
        static_cast<PhoneType>(phoneTable_->item(0, 0)->data(Qt::UserRole).toInt()));
    Contact contact(utf8(first), utf8(last), utf8(email), firstPhone);
    contact.setPatronymic(utf8(patronymic));
    contact.setAddress(utf8(address));
    contact.setBirthDate(utf8(birthday));
    for (int row = 1; row < phoneTable_->rowCount(); ++row) {
        contact.addPhoneNumber(PhoneNumber(
            utf8(phoneTable_->item(row, 1)->text()),
            static_cast<PhoneType>(phoneTable_->item(row, 0)->data(Qt::UserRole).toInt())));
    }
    result_ = std::move(contact);
    accept();
}

Contact ContactDialog::contact() const { return result_.value(); }
