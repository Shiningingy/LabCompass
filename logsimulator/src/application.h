#ifndef APPLICATION_H
#define APPLICATION_H

#include "loglocale.h"
#include "settings.h"
#include "widget.h"

class Application : public QApplication {
    Q_OBJECT

    std::unique_ptr<Widget> widget;
    std::unique_ptr<Settings> settings;

public:
    Application(int& argc, char** argv);

private slots:
    void onLabStarted();
    void onIzaroBattleStarted();
    void onSectionFinished();
    void onLabFinished();
    void onRoomChanged(const QString& roomName);
    void onNonLabZoneEntered();

private:
    void addLogLine(const QString& s);
    //! The language currently selected in the widget; falls back to "en".
    const LogLocale::Language* lang() const;
};

#endif // APPLICATION_H
