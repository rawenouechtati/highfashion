QT += core gui widgets printsupport sql network serialport
CONFIG += c++17

SOURCES += \
    arduino.cpp \
    chatbot.cpp \
    client.cpp \
    clientsmainwindow.cpp \
    connection.cpp \
    demo3d.cpp \
    main2.cpp

HEADERS += \
    arduino.h \
    chatbot.h \
    client.h \
    clientsmainwindow.h \
    connection.h \
    demo3d.h

FORMS += \
    clientsmainwindow.ui

RESOURCES += \
    LOGO.qrc