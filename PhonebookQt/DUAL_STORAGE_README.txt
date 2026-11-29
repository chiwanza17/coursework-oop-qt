OOP Task 2 - Dual-storage Telephone Directory
================================================

What changed
------------
* Load from File / Load from PostgreSQL are separate actions.
* Save to File / Save to PostgreSQL are separate actions.
* Save Changes writes to the currently active source, shown in the status bar.
* The File and PostgreSQL datasets stay independent. Saving to the other source
  asks for confirmation because it REPLACES that destination's contacts.
* Add, Edit and Delete affect only the in-memory list until an explicit Save.
  Closing or loading a new list asks you to save/discard unsaved changes.
* On startup, the app attempts to load from the last successfully used source.
  If PostgreSQL cannot be reached, it loads File instead and tells you.
* A file backup (contacts.txt.bak) is kept before overwriting an existing
  contacts.txt file. Both files remain outside the committed project source.

PostgreSQL for this project
---------------------------
Host: localhost
Port: 5432
Database: phonebook_db
User: postgres
Password: use your existing local PostgreSQL password; never share it.

First use with PostgreSQL
-------------------------
1. Build and run in Qt Creator.
2. Click Configure PostgreSQL... (or Load from PostgreSQL).
3. Enter the database settings shown above and your own password.
4. On Windows, leave "Remember password securely on this Windows account"
   checked if you want the database to load automatically next launch.
   The password is encrypted with Windows DPAPI, NOT stored in plain text.
5. Click Load from PostgreSQL to see the database list (initially empty).
6. To COPY your existing file contacts to the database: click Load from File,
   then Save to PostgreSQL, and confirm the replacement warning.
7. Close and reopen. The last successfully used source will load automatically.

Safety
------
- File and database are not automatically synchronized or merged.
- A Save replaces the selected destination's full contact list. Confirm
  before copying from one source to the other.
- An empty database is normal until you save a contact list to it.
- Your original file contacts remain unchanged when loading/saving PostgreSQL.
- DatabaseStorage still uses a SQL transaction to protect against partial
  saves; its existing schema matches the pre-created contacts/phones tables.
- No plaintext database password is stored in the repository.

Build
-----
Use Qt 6.12 MinGW (with Widgets + Sql) in Qt Creator, open:
    coursework-oop-qt/PhonebookQt/CMakeLists.txt
Then Build > Rebuild and Ctrl+R to run.

If the database says "QPSQL driver not found", the Qt installation lacks
its PostgreSQL SQL driver/plugin or matching libpq runtime. That is a Qt setup
issue, not an error in your database tables.

Only 5 working files are overwritten by the update ZIP:
  PhonebookQt/mainwindow.h
  PhonebookQt/mainwindow.cpp
  PhonebookQt/mainwindow.ui
  PhonebookQt/DatabaseStorage.h
  PhonebookQt/CMakeLists.txt
The extra README is optional. Your C++ core, contacts file, PostgreSQL tables
and personal Git repository are NOT modified by extracting the update.
