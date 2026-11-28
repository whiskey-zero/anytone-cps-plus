#ifndef NEARBY_REPEATERS_H
#define NEARBY_REPEATERS_H

#include "catalog_import.h"

#include <QString>
#include <QVector>

namespace NearbyRepeaters {

    // Approximate location from the public IP address. Verified coordinates
    // saved in settings are returned first, so the dialog is editable/offline.
    struct Location {
        double latitude = 0;
        double longitude = 0;
        QString label;
        bool valid() const { return latitude != 0.0 || longitude != 0.0; }
    };

    Location currentLocation(QString *error = nullptr, bool force = false);

    // Great-circle distance in miles. Exposed for the headless test.
    double distanceMiles(double lat1, double lng1, double lat2, double lng2);

    // Filter a RadioID map.json payload in memory. Exposed so the parser and
    // distance math can be tested without network access.
    QVector<CatalogImport::RepeaterEntry> findInData(const QByteArray &data,
                                                     double latitude, double longitude,
                                                     double radius_miles,
                                                     QString *error = nullptr);

    // Download RadioID's coordinate-bearing repeater dump, keep repeaters
    // inside radius_miles, and sort nearest first. Uses the same cached file
    // the advanced dialog can reuse.
    QVector<CatalogImport::RepeaterEntry> find(double latitude, double longitude,
                                               double radius_miles,
                                               QString *error = nullptr);

    struct Result {
        bool ok = false;
        QString error;
        QString summary;
        int found = 0;
        int added = 0;
        int skipped = 0;
    };

    // Add the selected repeaters to the current codeplug with validation and
    // automatic rollback on error.
    Result apply(const QVector<CatalogImport::RepeaterEntry> &repeaters);

    QString cachePath();
    QString lastUpdated();

} // namespace NearbyRepeaters

#endif
