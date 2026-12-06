QT       += core gui widgets sql charts printsupport network

# Qt Serial Port (Arduino) : module optionnel. S'il n'est pas installe dans le kit Qt, le projet
# compile quand meme (classe Arduino desactivee) au lieu de l'erreur "Unknown module(s) in QT: serialport".
qtHaveModule(serialport) {
    QT += serialport
} else {
    DEFINES += SANS_SERIALPORT
    message("Module Qt Serial Port absent : Arduino desactive. Installez-le avec Qt Maintenance Tool pour l'activer.")
}
# Standard C++ : C++11 avec Qt 5. Qt 6 EXIGE au minimum C++17 (ses en-tetes ne compilent pas en C++11),
# donc on passe a c++17 seulement si Qt 6 est utilise. Le code du projet, lui, reste ecrit en C++11.
greaterThan(QT_MAJOR_VERSION, 5) {
    CONFIG += c++17
} else {
    CONFIG += c++11
}
TARGET    = SmartStitch
TEMPLATE  = app

INCLUDEPATH += $$PWD

# Fichiers à la racine : main.cpp, mainwindow.*, connection.*, service.*...
SOURCES += $$files($$PWD/*.cpp)
HEADERS += $$files($$PWD/*.h)
FORMS   += $$files($$PWD/*.ui)

RESOURCES += resources.qrc

# === MODULE SERVICE ===
# Corrige "service.h: No such file or directory" : service.h/.cpp peuvent etre a la racine
# OU dans un sous-dossier (Services/, Service/...). Si absent de la racine, on le cherche partout.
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

# Derniere version du module de gestion des matieres premieres.
INCLUDEPATH += $$PWD/MatieresPremieres
SOURCES += $$files($$PWD/MatieresPremieres/*.cpp)
HEADERS += $$files($$PWD/MatieresPremieres/*.h)
RESOURCES += MatieresPremieres/matieres_res.qrc
SOURCES += $$PWD/MatieresPremieres/Standalone/materialsstandalonewindow.cpp
HEADERS += $$PWD/MatieresPremieres/Standalone/materialsstandalonewindow.h
FORMS += $$PWD/MatieresPremieres/Standalone/materialsstandalonewindow.ui
