#include "nearby_repeaters.h"

#include "catalog_import.h"

#include <QObject>
#include <QString>

#include <algorithm>
#include <cmath>

namespace NearbyRepeaters {

    namespace {

        constexpr double kMilesPerRadian = 3958.7613; // Earth mean radius in miles
        constexpr double kPi = 3.14159265358979323846;

        // D878UV II / D890UV only tune 136-174 and 400-470 MHz. RadioID also lists
        // 220/900 MHz DMR systems; importing those would fail codeplug validation.
        bool supportedBand(double mhz)
        {
            return (mhz >= 136 && mhz <= 174) || (mhz >= 400 && mhz <= 470);
        }

    } // namespace

    double distanceMiles(double lat1, double lng1, double lat2, double lng2)
    {
        const double phi1 = lat1 * kPi / 180.0;
        const double phi2 = lat2 * kPi / 180.0;
        const double dphi = (lat2 - lat1) * kPi / 180.0;
        const double dlng = (lng2 - lng1) * kPi / 180.0;
        const double raw = std::sin(dphi / 2) * std::sin(dphi / 2) +
                           std::cos(phi1) * std::cos(phi2) *
                           std::sin(dlng / 2) * std::sin(dlng / 2);
        const double a = std::clamp(raw, 0.0, 1.0);
        return kMilesPerRadian * 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
    }

    QVector<CatalogImport::RepeaterEntry> findInData(const QByteArray &data,
                                                     double latitude, double longitude,
                                                     double radius_miles, QString *error)
    {
        QString parse_error;
        QVector<CatalogImport::RepeaterEntry> all =
            CatalogImport::parseRepeatersJson(data, &parse_error);
        if(all.isEmpty() || !parse_error.isEmpty()){
            if(error) *error = parse_error.isEmpty()
                ? QObject::tr("No repeaters were found in the RadioID map.")
                : parse_error;
            return {};
        }

        QVector<CatalogImport::RepeaterEntry> nearby;
        for(CatalogImport::RepeaterEntry &entry : all){
            if(!entry.has_coords) continue;
            if(!supportedBand(entry.rx_frequency) || !supportedBand(entry.tx_frequency)) continue;
            entry.distance_miles = distanceMiles(latitude, longitude,
                                                  entry.lat, entry.lng);
            if(entry.distance_miles <= radius_miles) nearby.append(entry);
        }
        std::sort(nearby.begin(), nearby.end(),
                  [](const CatalogImport::RepeaterEntry &a,
                     const CatalogImport::RepeaterEntry &b){
                      return a.distance_miles < b.distance_miles;
                  });
        if(nearby.isEmpty()){
            if(error) *error = QObject::tr(
                "No repeaters with coordinates were found within %1 miles.")
                                   .arg(radius_miles);
            return {};
        }

        return nearby;
    }

} // namespace NearbyRepeaters
