#ifndef NEARBY_REPEATERS_DIALOG_H
#define NEARBY_REPEATERS_DIALOG_H

#include "nearby_repeaters.h"

#include <QDialog>
#include <QVector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTableWidget;

class NearbyRepeatersDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NearbyRepeatersDialog(QWidget *parent = nullptr);

    const NearbyRepeaters::Result &importResult() const { return m_result; }

private slots:
    void detectLocation();
    void findRepeaters();
    void importRepeaters();

private:
    void showLocation(const NearbyRepeaters::Location &location);
    void saveLocation();

    QComboBox *m_radius = nullptr;
    QLabel *m_location_label = nullptr;
    QDoubleSpinBox *m_latitude = nullptr;
    QDoubleSpinBox *m_longitude = nullptr;
    QTableWidget *m_preview = nullptr;
    QLabel *m_summary = nullptr;
    QPushButton *m_import = nullptr;

    QVector<CatalogImport::RepeaterEntry> m_repeaters;
    NearbyRepeaters::Result m_result;
};

#endif
