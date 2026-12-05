QT += core gui widgets sql printsupport
CONFIG += c++17
TEMPLATE = app
TARGET = gestion-matieres

INCLUDEPATH += $$PWD/.. $$PWD/../..

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    ../Database.cpp \
    ../Fournisseur.cpp \
    ../MatiereData.cpp \
    ../Pages.cpp \
    ../Stock.cpp \
    ../../connection.cpp

HEADERS += \
    mainwindow.h \
    ../Models.h \
    ../Stock.h \
    ../Database.h \
    ../Fournisseur.h \
    ../Matiere.h \
    ../Pages.h \
    ../../connection.h

FORMS += mainwindow.ui
RESOURCES += ../matieres_res.qrc
