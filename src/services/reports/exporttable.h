#ifndef ExportTable_H
#define ExportTable_H

#include <QUrl>
#include <QFile>
#include <QDate>
#include <QDebug>
#include <QLocale>
#include <QTextStream>
#include <QDesktopServices>
#include "logging.h"
#include "iinfostorage.h"
#include <QDateTime>


class ExportTable: public QObject
{
    Q_OBJECT

public:
    ExportTable(IInfoStorage *storage = nullptr, QObject *parent = nullptr);


public slots:
    Q_INVOKABLE void generateTable();
    void onStorageChanged(IInfoStorage *storage);


private:
    bool createFile();
    QString padText(const QString& text, int minLength);
    QString m_defaultPath = "si3k_table.xlsx";
    IInfoStorage *m_storage;
    std::unique_ptr<QTextStream> m_out;
    QFile m_file;

};

#endif // ExportTable_H
