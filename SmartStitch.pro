QT       += core gui widgets sql charts printsupport network

qtHaveModule(serialport) {
    QT += serialport
    DEFINES += SMARTSTITCH_WITH_SERIALPORT
} else {
    message("Qt Serial Port is missing: Arduino access control is disabled; install the Qt Serial Port add-on to enable it.")
}
greaterThan(QT_MAJOR_VERSION, 5) {
    CONFIG += c++17
} else {
    CONFIG += c++11
}
TARGET    = SmartStitch
TEMPLATE  = app

INCLUDEPATH += $$PWD

SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$files($$PWD/*.h)
FORMS   += $$files($$PWD/*.ui)

RESOURCES += resources.qrc

# === MODULE SERVICE ===
INCLUDEPATH += $$PWD/Services $$PWD/Service
SOURCES += $$files($$PWD/Services/*.cpp) $$files($$PWD/Service/*.cpp)
HEADERS += $$files($$PWD/Services/*.h)   $$files($$PWD/Service/*.h)
!exists($$PWD/service.h):!exists($$PWD/Services/service.h):!exists($$PWD/Service/service.h) {
    SERVICE_H = $$files($$PWD/service.h, true)
    isEmpty(SERVICE_H) {
        error("service.h introuvable dans $$PWD : recuperez le module Service (git pull / git checkout main -- service.h service.cpp)")
    }
    SERVICE_DIR = $$dirname($$first(SERVICE_H))
    INCLUDEPATH += $$SERVICE_DIR
    SOURCES += $$files($$SERVICE_DIR/*.cpp)
    HEADERS += $$files($$SERVICE_DIR/*.h)
}

# === MODULE EMPLOYE ===
INCLUDEPATH += $$PWD/Employes
SOURCES += $$files($$PWD/Employes/*.cpp)
HEADERS += $$files($$PWD/Employes/*.h)
RESOURCES += Employes/ressources.qrc

# === MODULE CLIENT ===
INCLUDEPATH += $$PWD/Clients
SOURCES += $$files($$PWD/Clients/*.cpp)
HEADERS += $$files($$PWD/Clients/*.h)
RESOURCES += Clients/ressources_clients.qrc
FORMS += $$files($$PWD/Clients/*.ui)

# === MODULE EVENEMENT ===
   INCLUDEPATH += $$PWD/Evenements
   SOURCES += $$files($$PWD/Evenements/*.cpp)
   HEADERS += $$files($$PWD/Evenements/*.h)
   RESOURCES += Evenements/ressources_evenements.qrc

# === MODULE ARTICLE ===
INCLUDEPATH += $$PWD/Articles
SOURCES += $$files($$PWD/Articles/*.cpp)
HEADERS += $$files($$PWD/Articles/*.h)

# === MODULE MATIERE PREMIERE ===
INCLUDEPATH += $$PWD/Matieres
SOURCES += $$PWD/Matieres/modulematieres.cpp
HEADERS += $$PWD/Matieres/modulematieres.h

INCLUDEPATH += $$PWD/MatieresPremieres
SOURCES += $$files($$PWD/MatieresPremieres/*.cpp)
HEADERS += $$files($$PWD/MatieresPremieres/*.h)
RESOURCES += MatieresPremieres/matieres_res.qrc
SOURCES += $$PWD/MatieresPremieres/Standalone/materialsstandalonewindow.cpp
HEADERS += $$PWD/MatieresPremieres/Standalone/materialsstandalonewindow.h
FORMS += $$PWD/MatieresPremieres/Standalone/materialsstandalonewindow.ui
