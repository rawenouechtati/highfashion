QT += core gui widgets sql printsupport
CONFIG += c++17
TEMPLATE = app
TARGET = gestion-matieres

INCLUDEPATH += $$PWD/.. $$PWD/../.. $$PWD/../../Evenements

SOURCES += \
    main.cpp \
    materialsstandalonewindow.cpp \
    ../Database.cpp \
    ../Fournisseur.cpp \
    ../MatiereData.cpp \
    ../Pages.cpp \
    ../Stock.cpp \
    ../../connection.cpp \
    ../../themeglobal.cpp \
    ../../Evenements/themeswitch.cpp

HEADERS += \
    materialsstandalonewindow.h \
    ../Models.h \
    ../Stock.h \
    ../Database.h \
    ../Fournisseur.h \
    ../Matiere.h \
    ../Pages.h \
    ../../connection.h \
    ../../themeglobal.h \
    ../../Evenements/themeswitch.h

FORMS += materialsstandalonewindow.ui
RESOURCES += ../matieres_res.qrc
