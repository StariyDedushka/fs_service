#ifndef NAVIGATIONCONTROLLER_H
#define NAVIGATIONCONTROLLER_H

#include <QObject>
#include <QtQmlIntegration/qqmlintegration.h>
#include "viewmodels/deviceviewmodel.h"
#include "viewmodels/journalviewmodel.h"
#include "viewmodels/mainviewmodel.h"

class NavigationController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int currentTab READ currentTab WRITE setTab NOTIFY currentTabChanged)

signals:
    void currentTabChanged(int newTab);

public:
    void setTab(int i);
    int currentTab();
    void showTab(int tab, bool show);

private:
    int m_currentTab;
    std::unique_ptr<MainViewModel> m_mainView;
    // std::unique_ptr<JournalViewModel> journalView;
    // std::unique_ptr<MainViewModel> mainView;
};

#endif
