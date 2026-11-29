#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "ContactDialog.h"

#include <QAbstractItemView>
#include <QByteArray>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>
#include <QStringList>
#include <utility>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <wincrypt.h>
#endif

namespace {
std::string utf8(const QString &value) { return value.toUtf8().toStdString(); }
QString qtext(const std::string &value) { return QString::fromUtf8(value.c_str()); }

// Keep the exact same file location as the original Qt app and the console app.
QString contactFilePath() {
    QDir dir(QCoreApplication::applicationDirPath());
    for (int n = 0; n < 9; ++n) {
        if (QFileInfo::exists(dir.filePath(QStringLiteral("include/Contact.h"))) &&
            QFileInfo::exists(dir.filePath(QStringLiteral("src/Contact.cpp")))) {
            return dir.filePath(QStringLiteral("data/contacts.txt"));
        }
        if (!dir.cdUp()) break;
    }
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(folder);
    return QDir(folder).filePath(QStringLiteral("contacts.txt"));
}
QString settingsFilePath() {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(folder);
    return QDir(folder).filePath(QStringLiteral("phonebook.ini"));
}
QString phoneTypeLabel(PhoneType type) {
    switch (type) {
        case PhoneType::Home:    return QStringLiteral("Home");
        case PhoneType::Work:    return QStringLiteral("Work");
        case PhoneType::Service: return QStringLiteral("Service");
    }
    return {};
}
QString allPhones(const Contact &contact) {
    QStringList lines;
    for (const auto &phone : contact.getPhoneNumbers())
        lines << phoneTypeLabel(phone.getType()) + QStringLiteral(" ") + qtext(phone.getNumber());
    return lines.join(QStringLiteral("; "));
}
QString allFields(const Contact &c) {
    return QStringList({qtext(c.getFirstName()), qtext(c.getLastName()),
        qtext(c.getPatronymic()), qtext(c.getAddress()), qtext(c.getBirthDate()),
        qtext(c.getEmail()), allPhones(c)}).join(QStringLiteral(" "));
}

// On Windows, DPAPI encrypts the DB password for the signed-in Windows user.
// The plaintext password is never written to the configuration or source files.
QString protectPassword(const QString &password) {
#ifdef Q_OS_WIN
    if (password.isEmpty()) return {};
    QByteArray inputBytes = password.toUtf8();
    DATA_BLOB input = {static_cast<DWORD>(inputBytes.size()),
                       reinterpret_cast<BYTE *>(inputBytes.data())};
    DATA_BLOB output = {};
    if (!CryptProtectData(&input, L"PhonebookQt PostgreSQL", nullptr, nullptr,
                          nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) return {};
    QByteArray encrypted(reinterpret_cast<const char *>(output.pbData),
                         static_cast<qsizetype>(output.cbData));
    LocalFree(output.pbData);
    return QString::fromLatin1(encrypted.toBase64());
#else
    Q_UNUSED(password);
    return {};
#endif
}
QString unprotectPassword(const QString &saved) {
#ifdef Q_OS_WIN
    if (saved.isEmpty()) return {};
    QByteArray encrypted = QByteArray::fromBase64(saved.toLatin1());
    if (encrypted.isEmpty()) return {};
    DATA_BLOB input = {static_cast<DWORD>(encrypted.size()),
                       reinterpret_cast<BYTE *>(encrypted.data())};
    DATA_BLOB output = {};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) return {};
    QByteArray plaintext(reinterpret_cast<const char *>(output.pbData),
                         static_cast<qsizetype>(output.cbData));
    LocalFree(output.pbData);
    return QString::fromUtf8(plaintext);
#else
    Q_UNUSED(saved);
    return {};
#endif
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      ui_(new Ui::MainWindow),
      fileStorage_(utf8(contactFilePath())),
      model_(new QStandardItemModel(this)),
      filePath_(contactFilePath()) {
    ui_->setupUi(this);
    model_->setColumnCount(7);
    model_->setHorizontalHeaderLabels({QStringLiteral("First name"), QStringLiteral("Last name"),
        QStringLiteral("Patronymic"), QStringLiteral("Address"),
        QStringLiteral("Date of birth"), QStringLiteral("Email"), QStringLiteral("Phone numbers")});
    ui_->contactsTableView->setModel(model_);
    ui_->contactsTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui_->contactsTableView->setSelectionMode(QAbstractItemView::SingleSelection);
    ui_->contactsTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui_->contactsTableView->setSortingEnabled(true);
    ui_->contactsTableView->horizontalHeader()->setStretchLastSection(true);
    ui_->contactsTableView->verticalHeader()->setVisible(false);

    connect(ui_->addButton, &QPushButton::clicked, this, [this] { addContact(); });
    connect(ui_->editButton, &QPushButton::clicked, this, [this] { editContact(); });
    connect(ui_->deleteButton, &QPushButton::clicked, this, [this] { deleteContact(); });
    connect(ui_->searchButton, &QPushButton::clicked, this, [this] { refreshTable(); });
    connect(ui_->searchLineEdit, &QLineEdit::textChanged, this, [this] { refreshTable(); });
    connect(ui_->contactsTableView, &QTableView::doubleClicked, this, [this] { editContact(); });
    connect(ui_->saveButton, &QPushButton::clicked,
            this, [this] { saveTo(currentSource_); });
    connect(ui_->loadFileButton, &QPushButton::clicked,
            this, [this] { loadFrom(StorageSource::File); });
    connect(ui_->loadPostgresButton, &QPushButton::clicked,
            this, [this] { loadFrom(StorageSource::PostgreSQL); });
    connect(ui_->saveFileButton, &QPushButton::clicked,
            this, [this] { saveTo(StorageSource::File); });
    connect(ui_->savePostgresButton, &QPushButton::clicked,
            this, [this] { saveTo(StorageSource::PostgreSQL); });
    connect(ui_->postgresSettingsButton, &QPushButton::clicked,
            this, [this] { configurePostgres(); });

    // Auto-open the last successfully loaded/saved source on startup.
    // If database login is unavailable, the file version is the safe fallback.
    const QSettings cfg = settings();
    const QString last = cfg.value(QStringLiteral("storage/lastSource"),
                          cfg.value(QStringLiteral("storage/mode"), QStringLiteral("file")))
                             .toString();
    const bool preferDatabase = (last == QStringLiteral("postgresql"));
    bool loaded = false;
    if (preferDatabase) loaded = loadFrom(StorageSource::PostgreSQL, true);
    if (!loaded) loaded = loadFrom(StorageSource::File, true);
    if (!loaded) {
        fileReadFailed_ = true;
        QTimer::singleShot(0, this, [this] {
            QMessageBox::warning(this, QStringLiteral("Could not open saved contacts"),
                QStringLiteral("The contact file could not be read. It will not be overwritten "
                               "unless you explicitly approve saving to File.\n\n") + filePath_);
        });
    }
    if (preferDatabase && currentSource_ != StorageSource::PostgreSQL) {
        QTimer::singleShot(0, this, [this] {
            QMessageBox::information(this, QStringLiteral("PostgreSQL not available"),
                QStringLiteral("The database could not be opened automatically. "
                               "The file version was loaded instead.\n\n"
                               "Use 'Load from PostgreSQL' to sign in and open the database."));
        });
    }
    refreshTable();
}

MainWindow::~MainWindow() { delete ui_; }

QSettings MainWindow::settings() const {
    return QSettings(settingsFilePath(), QSettings::IniFormat);
}

void MainWindow::rememberSource(StorageSource source) {
    QSettings cfg = settings();
    cfg.setValue(QStringLiteral("storage/lastSource"),
                 source == StorageSource::File ? QStringLiteral("file")
                                               : QStringLiteral("postgresql"));
}

void MainWindow::refreshTable() {
    const QString term = ui_->searchLineEdit->text().trimmed();
    const bool wasSorting = ui_->contactsTableView->isSortingEnabled();
    const int sortColumn = ui_->contactsTableView->horizontalHeader()->sortIndicatorSection();
    const Qt::SortOrder sortOrder = ui_->contactsTableView->horizontalHeader()->sortIndicatorOrder();
    ui_->contactsTableView->setSortingEnabled(false);
    model_->removeRows(0, model_->rowCount());
    for (std::size_t i = 0; i < manager_.size(); ++i) {
        const Contact &c = manager_.all()[i];
        if (!term.isEmpty() && !allFields(c).contains(term, Qt::CaseInsensitive)) continue;
        QList<QStandardItem*> row;
        for (const auto &cell : {qtext(c.getFirstName()), qtext(c.getLastName()),
               qtext(c.getPatronymic()), qtext(c.getAddress()), qtext(c.getBirthDate()),
               qtext(c.getEmail()), allPhones(c)}) {
            row.append(new QStandardItem(cell));
        }
        row[0]->setData(static_cast<int>(i), Qt::UserRole);
        model_->appendRow(row);
    }
    ui_->contactsTableView->setSortingEnabled(wasSorting);
    if (wasSorting && sortColumn >= 0 && sortColumn < model_->columnCount())
        ui_->contactsTableView->sortByColumn(sortColumn, sortOrder);
    updateStatus();
}

void MainWindow::updateStatus() {
    // Keep the contact counts and unsaved warning without displaying the
    // current storage type or local file path in the status bar.
    statusBar()->showMessage(QStringLiteral("Contacts: %1 | Matches: %2%3")
        .arg(manager_.size()).arg(model_->rowCount())
        .arg(dirty_ ? QStringLiteral(" | UNSAVED CHANGES") : QString()));
    setWindowModified(dirty_);
}

void MainWindow::markModified() {
    dirty_ = true;
    refreshTable();
}

int MainWindow::selectedContactIndex() const {
    const QModelIndex selection = ui_->contactsTableView->currentIndex();
    if (!selection.isValid()) return -1;
    const QStandardItem *firstCell = model_->item(selection.row(), 0);
    if (!firstCell) return -1;
    const int index = firstCell->data(Qt::UserRole).toInt();
    return (index >= 0 && static_cast<std::size_t>(index) < manager_.size()) ? index : -1;
}

void MainWindow::addContact() {
    ContactDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return;
    manager_.add(dialog.contact());
    markModified();
}

void MainWindow::editContact() {
    const int index = selectedContactIndex();
    if (index < 0) {
        QMessageBox::information(this, QStringLiteral("Contact"),
                                 QStringLiteral("Select a contact in the table first."));
        return;
    }
    ContactDialog dialog(this, &manager_.all().at(static_cast<std::size_t>(index)));
    if (dialog.exec() != QDialog::Accepted) return;
    manager_.at(static_cast<std::size_t>(index)) = dialog.contact();
    markModified();
}

void MainWindow::deleteContact() {
    const int index = selectedContactIndex();
    if (index < 0) {
        QMessageBox::information(this, QStringLiteral("Contact"),
                                 QStringLiteral("Select a contact in the table first."));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Delete contact"),
            QStringLiteral("Remove the selected contact from the current list?\n"
                           "The saved File and PostgreSQL versions will not change until you save."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    manager_.remove(static_cast<std::size_t>(index));
    markModified();
}

bool MainWindow::confirmLeavingChanges() {
    if (!dirty_) return true;
    QMessageBox dialog(QMessageBox::Warning, QStringLiteral("Unsaved changes"),
        QStringLiteral("You have unsaved changes. Save them to the current source before continuing?"),
        QMessageBox::NoButton, this);
    QPushButton *save = dialog.addButton(QStringLiteral("Save Changes"), QMessageBox::AcceptRole);
    QPushButton *discard = dialog.addButton(QStringLiteral("Discard Changes"), QMessageBox::DestructiveRole);
    dialog.addButton(QMessageBox::Cancel);
    dialog.setDefaultButton(save);
    dialog.exec();
    if (dialog.clickedButton() == save) return saveTo(currentSource_);
    return dialog.clickedButton() == discard;
}

bool MainWindow::loadFrom(StorageSource source, bool startup) {
    if (!startup && !confirmLeavingChanges()) return false;
    if (source == StorageSource::PostgreSQL && !openDatabase(!startup)) return false;

    ContactManager loaded;
    const bool ok = source == StorageSource::File
        ? fileStorage_.load(loaded) : databaseStorage_.load(loaded);
    if (!ok) {
        if (!startup) {
            const QString reason = source == StorageSource::File
                ? QStringLiteral("Could not read the saved file:\n") + filePath_
                : databaseStorage_.lastError();
            QMessageBox::warning(this, QStringLiteral("Load failed"), reason);
        }
        if (source == StorageSource::File) fileReadFailed_ = true;
        return false;
    }
    manager_ = std::move(loaded);
    currentSource_ = source;
    dirty_ = false;
    if (source == StorageSource::File) fileReadFailed_ = false;
    rememberSource(source);
    refreshTable();
    return true;
}

bool MainWindow::saveTo(StorageSource destination) {
    if (manager_.size() == 0) {
        if (QMessageBox::question(this, QStringLiteral("Save an empty contact list?"),
              QStringLiteral("This will replace the destination's contacts with an empty list. Continue?"),
              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return false;
    }
    if (destination != currentSource_) {
        const QString target = destination == StorageSource::File
            ? QStringLiteral("the File") : QStringLiteral("PostgreSQL");
        if (QMessageBox::question(this, QStringLiteral("Replace contacts in another storage?"),
              QStringLiteral("This saves the contacts currently on screen to %1.\n"
                             "Existing contacts in that destination will be REPLACED, not merged.\n"
                             "The other storage location will remain unchanged. Continue?").arg(target),
              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return false;
    }
    if (destination == StorageSource::PostgreSQL && !openDatabase(true)) return false;

    bool ok = false;
    if (destination == StorageSource::File) {
        // Keep one local backup whenever replacing an existing contact file.
        const QFileInfo info(filePath_);
        if (info.exists() && (info.size() > 0 || fileReadFailed_)) {
            const QString backup = filePath_ + QStringLiteral(".bak");
            QFile::remove(backup);
            if (!QFile::copy(filePath_, backup)) {
                QMessageBox::warning(this, QStringLiteral("File backup failed"),
                    QStringLiteral("Could not back up the existing contact file. "
                                   "It was not overwritten:\n") + filePath_);
                return false;
            }
        }
        if (fileReadFailed_ &&
            QMessageBox::question(this, QStringLiteral("Unreadable contact file"),
                QStringLiteral("The original file could not be read. A .bak copy was created.\n"
                               "Are you sure you want to replace the original file?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return false;
        ok = fileStorage_.save(manager_);
        if (ok) fileReadFailed_ = false;
    } else {
        ok = databaseStorage_.save(manager_);
    }
    if (!ok) {
        QString reason = destination == StorageSource::File
            ? QStringLiteral("Could not write the file:\n") + filePath_
            : databaseStorage_.lastError();
        QMessageBox::warning(this, QStringLiteral("Save failed"), reason);
        return false;
    }
    currentSource_ = destination;
    dirty_ = false;
    rememberSource(destination);
    refreshTable();
    const QString label = destination == StorageSource::File
        ? QStringLiteral("File") : QStringLiteral("PostgreSQL");
    statusBar()->showMessage(QStringLiteral("Saved %1 contacts to %2 successfully.")
                              .arg(manager_.size()).arg(label), 7000);
    return true;
}

bool MainWindow::openDatabase(bool interactive) {
    if (databaseStorage_.isConnected()) return true;
    const QSettings cfg = settings();
    if (!cfg.value(QStringLiteral("postgres/configured"), false).toBool())
        return interactive && configurePostgres();

    PostgresConfig c;
    c.host = cfg.value(QStringLiteral("postgres/host"), QStringLiteral("localhost")).toString();
    c.port = cfg.value(QStringLiteral("postgres/port"), 5432).toInt();
    c.database = cfg.value(QStringLiteral("postgres/database"), QStringLiteral("phonebook_db")).toString();
    c.user = cfg.value(QStringLiteral("postgres/user"), QStringLiteral("postgres")).toString();
    c.password = unprotectPassword(cfg.value(QStringLiteral("postgres/passwordProtected")).toString());
    if (databaseStorage_.connectTo(c)) return true;
    if (!interactive) return false;
    QMessageBox::warning(this, QStringLiteral("PostgreSQL connection failed"),
        databaseStorage_.lastError() + QStringLiteral("\n\nPlease check the connection settings."));
    return configurePostgres();
}

bool MainWindow::configurePostgres() {
    QSettings cfg = settings();
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("PostgreSQL connection"));
    dialog.setMinimumWidth(440);
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;
    QLineEdit host(cfg.value(QStringLiteral("postgres/host"), QStringLiteral("localhost")).toString(), &dialog);
    QSpinBox port(&dialog);
    port.setRange(1, 65535);
    port.setValue(cfg.value(QStringLiteral("postgres/port"), 5432).toInt());
    QLineEdit db(cfg.value(QStringLiteral("postgres/database"), QStringLiteral("phonebook_db")).toString(), &dialog);
    QLineEdit user(cfg.value(QStringLiteral("postgres/user"), QStringLiteral("postgres")).toString(), &dialog);
    QLineEdit password(&dialog);
    password.setEchoMode(QLineEdit::Password);
    password.setText(unprotectPassword(cfg.value(QStringLiteral("postgres/passwordProtected")).toString()));
    form->addRow(QStringLiteral("Host:"), &host);
    form->addRow(QStringLiteral("Port:"), &port);
    form->addRow(QStringLiteral("Database:"), &db);
    form->addRow(QStringLiteral("Username:"), &user);
    form->addRow(QStringLiteral("Password:"), &password);
    layout->addLayout(form);

#ifdef Q_OS_WIN
    QCheckBox remember(QStringLiteral("Remember password securely on this Windows account"), &dialog);
    remember.setChecked(true);
    layout->addWidget(&remember);
    layout->addWidget(new QLabel(QStringLiteral(
        "Password is encrypted using Windows DPAPI, not stored as plain text.\n"
        "You can turn off remembering it at any time."), &dialog));
#else
    layout->addWidget(new QLabel(QStringLiteral(
        "Password is not saved by this app. Configure libpq's .pgpass file\n"
        "if you want password-free startup."), &dialog));
#endif

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;

    PostgresConfig c;
    c.host = host.text().trimmed();
    c.port = port.value();
    c.database = db.text().trimmed();
    c.user = user.text().trimmed();
    c.password = password.text();
    if (!databaseStorage_.connectTo(c)) {
        QMessageBox::warning(this, QStringLiteral("PostgreSQL connection failed"), databaseStorage_.lastError());
        return false;
    }

    cfg.setValue(QStringLiteral("postgres/configured"), true);
    cfg.setValue(QStringLiteral("postgres/host"), c.host);
    cfg.setValue(QStringLiteral("postgres/port"), c.port);
    cfg.setValue(QStringLiteral("postgres/database"), c.database);
    cfg.setValue(QStringLiteral("postgres/user"), c.user);
#ifdef Q_OS_WIN
    if (remember.isChecked() && !c.password.isEmpty()) {
        const QString protectedText = protectPassword(c.password);
        if (protectedText.isEmpty()) {
            cfg.remove(QStringLiteral("postgres/passwordProtected"));
            QMessageBox::warning(this, QStringLiteral("Password not remembered"),
                QStringLiteral("The connection succeeded, but Windows could not securely save the password. "
                               "You may be asked for it on the next launch."));
        } else {
            cfg.setValue(QStringLiteral("postgres/passwordProtected"), protectedText);
        }
    } else {
        cfg.remove(QStringLiteral("postgres/passwordProtected"));
    }
#else
    cfg.remove(QStringLiteral("postgres/passwordProtected"));
#endif
    updateStatus();
    QMessageBox::information(this, QStringLiteral("PostgreSQL connected"),
        QStringLiteral("Connected to database '%1'.\n\n"
                       "Click 'Load from PostgreSQL' to display its contacts, "
                       "or 'Save to PostgreSQL' to store the current list there.").arg(c.database));
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (confirmLeavingChanges()) event->accept();
    else event->ignore();
}
