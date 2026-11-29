#pragma once

#include "ContactManager.h"
#include "DatabaseStorage.h"
#include "FileStorage.h"

#include <QMainWindow>
#include <QSettings>
#include <QString>

class QCloseEvent;
class QStandardItemModel;
namespace Ui { class MainWindow; }

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    enum class StorageSource { File, PostgreSQL };

    Ui::MainWindow *ui_;
    ContactManager manager_;
    FileStorage fileStorage_;
    DatabaseStorage databaseStorage_;
    QStandardItemModel *model_;
    QString filePath_;
    StorageSource currentSource_ = StorageSource::File;
    bool dirty_ = false;
    bool fileReadFailed_ = false;

    QSettings settings() const;
    void refreshTable();
    void updateStatus();
    void markModified();
    int selectedContactIndex() const;
    void addContact();
    void editContact();
    void deleteContact();

    bool confirmLeavingChanges();
    bool loadFrom(StorageSource source, bool startup = false);
    bool saveTo(StorageSource destination);
    bool openDatabase(bool interactive);
    bool configurePostgres();
    void rememberSource(StorageSource source);
};
