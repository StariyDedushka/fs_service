#ifndef VIEWMODELBASE_H
#define VIEWMODELBASE_H

#include <QtCore>
#include <QtQmlIntegration/qqmlintegration.h>

class ViewModelBase : public QObject {
    Q_OBJECT
    QML_ELEMENT

public:
    void hide();
    void show();
};

#endif
