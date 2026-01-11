#ifndef MAINVIEWMODEL_H
#define MAINVIEWMODEL_H

#include <QtQmlIntegration/qqmlintegration.h>
#include <QtCore>
#include "viewmodelbase.h"
#include "tablemodelintervals.h"
#include "tablemodelviolations.h"

class MainViewModel : public ViewModelBase {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(const QVariant& m_table_data READ table_get_data WRITE table_set_data NOTIFY tableDataChanged);
    Q_PROPERTY(bool expanded READ isSidePanelExpanded WRITE setSidePanelExpanded NOTIFY sidePanelExpanded)

signals:
    void sidePanelExpanded();
    void tableDataChanged();

public:
    /**
     * @brief isSidePanelExpanded
     * @details getter for the side panel status
     * @return
     */
    bool isSidePanelExpanded() { return m_expanded; }

    /**
     * @brief expandSidePanel
     * @details setter for the side panel status
     */
    void setSidePanelExpanded(bool expanded);
    /**
     * @brief table_get_data
     * @param i - index of the table
     * @param row - row of data
     * @param col - column of data
     * @return
     */
    const QVariant& table_get_data() { return m_tableData; }

    /**
     * @brief table_set_data
     * @param i - index of table
     * @param row - row of data
     * @param col - column of data
     * @param data to set
     * @return
     */
    bool table_set_data(const QVariant& data) { if(m_tableData  !=  data)  m_tableData  =  data; return true; }

    void showSidePanel();
    void hideSidePanel();

    void sidePanel_burger_clicked();
    void sidePanel_graphs_clicked();
    void sidePanel_journal_clicked();
    void sidePanel_reports_clicked();

    void sidePanel_period_edited();
    void sidePanel_freq_edited();

private:
    TableModelIntervals table_intervals;
    TableModelViolations table_violations;
    QVariant m_tableData;
    bool m_expanded;


};

#endif
