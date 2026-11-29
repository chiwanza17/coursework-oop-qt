cmake_minimum_required(VERSION 3.16)
project(PhonebookQt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Sql)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Sql)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../include/Contact.h")
    message(FATAL_ERROR "Task 1 files are missing: put the PhonebookQt folder directly inside coursework-oop-qt, next to include/ and src/.")
endif()

add_executable(PhonebookQt WIN32
    main.cpp
    mainwindow.h
    mainwindow.cpp
    mainwindow.ui
    ContactDialog.h
    ContactDialog.cpp
    DatabaseStorage.h
    DatabaseStorage.cpp
    ../src/Contact.cpp
    ../src/PhoneNumber.cpp
    ../src/ContactManager.cpp
    ../src/ContactValidator.cpp
    ../src/FileStorage.cpp
    ../include/Contact.h
    ../include/PhoneNumber.h
    ../include/ContactManager.h
    ../include/ContactValidator.h
    ../include/IContactStorage.h
    ../include/FileStorage.h
)

target_include_directories(PhonebookQt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(PhonebookQt PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Sql)

# Securely remember the PostgreSQL password for the signed-in Windows user.
# Windows DPAPI stores only encrypted credentials in the user's app settings.
if(WIN32)
    target_link_libraries(PhonebookQt PRIVATE crypt32)
endif()

if(MSVC)
    target_compile_options(PhonebookQt PRIVATE /W4)
else()
    target_compile_options(PhonebookQt PRIVATE -Wall -Wextra)
endif()
