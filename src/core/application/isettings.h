#pragma once
#include <QObject>
#include <QVariant>

class ISettings : public QObject
{
    Q_OBJECT
public:
    explicit ISettings(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~ISettings() = default;

    Q_INVOKABLE virtual QVariant value(const QString &key, const QVariant &defaultValue = {}) const = 0;
    Q_INVOKABLE virtual void setValue(const QString &key, const QVariant &value) = 0;
    virtual bool contains(const QString &key) const = 0;
    virtual void sync() = 0;

signals:
    void settingChanged(const QString &key, const QVariant &value);
};