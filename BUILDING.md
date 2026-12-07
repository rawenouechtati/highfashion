# Building SmartStitch on a teammate's PC

## Qt Serial Port / Arduino support

The main application can be built even if the selected Qt kit does not have the
Qt Serial Port add-on. In that case, `SmartStitch.pro` prints a qmake message and
builds with Arduino communication disabled; the rest of the application remains
available. The Arduino features (access control with the keypad, and the badge reader and door of the Employees module) require Qt Serial Port.

To enable the Arduino feature, install **Qt Serial Port** for the same Qt
version and compiler kit used by the project (for example Qt 6.7.3 MinGW 64-bit):

1. Close Qt Creator and open Qt Maintenance Tool.
2. Choose **Add or remove components** and continue.
3. Expand **Qt**, the Qt version used by the project, then **Additional Libraries**.
4. Select **Qt Serial Port** only; leave other selected components unchanged.
5. Apply the update, reopen Qt Creator, select the matching kit, then run
   **Build > Clean All**, **Build > Run qmake**, and **Build > Build**.

If the add-on is installed after the project was configured, run qmake again so
the project detects it and enables `SMARTSTITCH_WITH_SERIALPORT`.
