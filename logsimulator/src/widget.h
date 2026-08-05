#ifndef WIDGET_H
#define WIDGET_H

#include "settings.h"

namespace Ui {
class Widget;
}

class Widget : public QWidget {
    Q_OBJECT

    Ui::Widget* ui;
    Settings* settings;

public:
    Widget(Settings* settings, QWidget* parent = 0);
    ~Widget();
    QString getClientPath() const;
    QString getClientId() const;
    //! Which client language to write log lines as ("en", "ch", ...).
    QString getLanguage() const;

signals:
    void labStarted();
    void izaroBattleStarted();
    void sectionFinished();
    void labFinished();
    //! Canonical ENGLISH room name; Application translates it for the chosen language.
    void roomChanged(const QString& room);
    //! A zone that is not a labyrinth room at all — should produce labExit().
    void nonLabZoneEntered();

private:
    void loadMapFile(const QString& fileName);
    void populateLanguages();
};

#endif // WIDGET_H
