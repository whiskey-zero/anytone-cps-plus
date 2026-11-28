#include "nearby_repeaters_dialog.h"

#include "user_settings.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QStringList>
#include <QVBoxLayout>

NearbyRepeatersDialog::NearbyRepeatersDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Download nearby repeaters"));
    resize(700, 520);
    setMinimumSize(560, 400);

    const CatalogImportSettings &saved = UserSettings::catalog_import;

    m_radius = new QComboBox(this);
    m_radius->addItem(tr("25 miles"), 25);
    m_radius->addItem(tr("50 miles"), 50);
    m_radius->setCurrentIndex(saved.nearby_radius_miles == 50 ? 1 : 0);

    m_location_label = new QLabel(this);
    m_location_label->setWordWrap(true);

    m_latitude = new QDoubleSpinBox(this);
    m_latitude->setRange(-90, 90);
    m_latitude->setDecimals(5);
    m_latitude->setSuffix(QStringLiteral("°"));
    m_longitude = new QDoubleSpinBox(this);
    m_longitude->setRange(-180, 180);
    m_longitude->setDecimals(5);
    m_longitude->setSuffix(QStringLiteral("°"));

    auto *coords = new QHBoxLayout();
    coords->addWidget(m_latitude, 1);
    coords->addWidget(m_longitude, 1);

    auto *find_button = new QPushButton(tr("Find repeaters"), this);
    auto *detect_button = new QPushButton(tr("Detect my location"), this);
    auto *actions = new QHBoxLayout();
    actions->addWidget(find_button);
    actions->addWidget(detect_button);
    actions->addStretch(1);

    m_preview = new QTableWidget(this);
    m_preview->setColumnCount(5);
    m_preview->setHorizontalHeaderLabels(
        QStringList{tr("Callsign"), tr("Frequency"), tr("Location"),
                    tr("Distance"), tr("CC")});
    m_preview->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_preview->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_preview->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_preview->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_preview->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_preview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_preview->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_preview->setAlternatingRowColors(true);

    m_summary = new QLabel(tr(
        "Uses your approximate IP location; edit the coordinates if needed. "
        "RadioID's public map is searched locally, so 25 and 50 miles both work without a paid API key. "
        "Only supported VHF/UHF repeaters are listed."), this);
    m_summary->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_import = buttons->addButton(tr("Import into codeplug"), QDialogButtonBox::AcceptRole);
    m_import->setEnabled(false);

    auto *form = new QFormLayout();
    form->addRow(tr("Radius"), m_radius);
    form->addRow(tr("Location"), m_location_label);
    form->addRow(tr("Coordinates"), coords);
    form->addRow(actions);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_preview, 1);
    layout->addWidget(m_summary);
    layout->addWidget(buttons);

    connect(detect_button, &QPushButton::clicked, this,
            &NearbyRepeatersDialog::detectLocation);
    connect(find_button, &QPushButton::clicked, this,
            &NearbyRepeatersDialog::findRepeaters);
    connect(m_import, &QPushButton::clicked, this,
            &NearbyRepeatersDialog::importRepeaters);

    QString error;
    const NearbyRepeaters::Location location = NearbyRepeaters::currentLocation(&error);
    showLocation(location);
    if(!location.valid() && !error.isEmpty())
        m_summary->setText(error);
}

void NearbyRepeatersDialog::showLocation(const NearbyRepeaters::Location &location)
{
    m_latitude->setValue(location.latitude);
    m_longitude->setValue(location.longitude);
    if(location.label.isEmpty())
        m_location_label->setText(tr("Coordinates: %1, %2")
                                      .arg(location.latitude, 0, 'f', 4)
                                      .arg(location.longitude, 0, 'f', 4));
    else
        m_location_label->setText(tr("%1 (%2, %3)")
                                      .arg(location.label)
                                      .arg(location.latitude, 0, 'f', 4)
                                      .arg(location.longitude, 0, 'f', 4));
}

void NearbyRepeatersDialog::saveLocation()
{
    CatalogImportSettings &saved = UserSettings::catalog_import;
    if(saved.location_lat != m_latitude->value() ||
       saved.location_lng != m_longitude->value()){
        saved.location_label.clear(); // manual coordinates are no longer the IP city
    }
    saved.location_lat = m_latitude->value();
    saved.location_lng = m_longitude->value();
    const NearbyRepeaters::Location location{saved.location_lat, saved.location_lng,
                                             saved.location_label};
    showLocation(location);
    UserSettings::save();
}

void NearbyRepeatersDialog::detectLocation()
{
    QString error;
    const NearbyRepeaters::Location location =
        NearbyRepeaters::currentLocation(&error, true);
    if(!location.valid()){
        QMessageBox::warning(this, tr("Location"), error.isEmpty()
                                 ? tr("Could not determine your location.")
                                 : error);
        return;
    }
    showLocation(location);
    m_summary->setText(tr("Location found. Choose a radius and find repeaters."));
}

void NearbyRepeatersDialog::findRepeaters()
{
    const NearbyRepeaters::Location current{m_latitude->value(), m_longitude->value(), {}};
    if(!current.valid()){
        QMessageBox::warning(this, tr("Location"),
                             tr("Detect your location or enter latitude/longitude first."));
        return;
    }
    saveLocation();
    const int radius = m_radius->currentData().toInt();
    QString error;
    m_repeaters = NearbyRepeaters::find(m_latitude->value(), m_longitude->value(),
                                        radius, &error);
    m_preview->setRowCount(0);
    m_import->setEnabled(false);
    if(m_repeaters.isEmpty()){
        m_summary->setText(error.isEmpty() ? tr("No repeaters found.") : error);
        return;
    }

    m_preview->setRowCount(m_repeaters.size());
    for(int row = 0; row < m_repeaters.size(); ++row){
        const CatalogImport::RepeaterEntry &entry = m_repeaters.at(row);
        m_preview->setItem(row, 0, new QTableWidgetItem(entry.callsign));
        m_preview->setItem(row, 1, new QTableWidgetItem(
            QStringLiteral("%1 MHz").arg(entry.rx_frequency, 0, 'f', 5)));
        m_preview->setItem(row, 2, new QTableWidgetItem(entry.location));
        m_preview->setItem(row, 3, new QTableWidgetItem(
            QStringLiteral("%1 mi").arg(entry.distance_miles, 0, 'f', 1)));
        m_preview->setItem(row, 4, new QTableWidgetItem(QString::number(entry.color_code)));
    }
    m_preview->resizeRowsToContents();

    UserSettings::catalog_import.nearby_radius_miles = radius;
    UserSettings::save();
    m_import->setEnabled(true);
    m_summary->setText(tr("%1 repeaters found within %2 miles. Import adds digital channels, "
                          "a 'Nearby Repeaters' zone and matching scan lists.")
                           .arg(m_repeaters.size())
                           .arg(radius));
}

void NearbyRepeatersDialog::importRepeaters()
{
    m_result = NearbyRepeaters::apply(m_repeaters);
    if(!m_result.ok){
        QMessageBox::warning(this, tr("Import failed"), m_result.error);
        return;
    }
    accept();
}
