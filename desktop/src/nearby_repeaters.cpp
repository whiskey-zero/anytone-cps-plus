#include "nearby_repeaters.h"

#include "backup_manager.h"
#include "catalog_import.h"
#include "codeplug_validator.h"
#include "memory/anytone_memory.h"
#include "memory/scanlist.h"
#include "user_settings.h"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLocale>
#include <QObject>
#include <QStringList>
#include <QUrl>

namespace NearbyRepeaters {

    namespace {

        struct WaitCursor {
            WaitCursor() { QApplication::setOverrideCursor(Qt::WaitCursor); }
            ~WaitCursor() { QApplication::restoreOverrideCursor(); }
        };

        QJsonObject getJson(const QString &url, QString *error, int timeoutMs = 10000)
        {
            QByteArray data;
            if(!CatalogImport::fetch(QUrl(url), &data, error, timeoutMs)){
                if(error && error->isEmpty())
                    *error = QObject::tr("Could not download %1.").arg(url);
                return {};
            }
            QJsonParseError parse_error;
            const QJsonDocument document = QJsonDocument::fromJson(data, &parse_error);
            if(parse_error.error != QJsonParseError::NoError || !document.isObject()){
                if(error) *error = parse_error.errorString();
                return {};
            }
            return document.object();
        }

    } // namespace

    Location currentLocation(QString *error, bool force)
    {
        CatalogImportSettings &saved = UserSettings::catalog_import;
        Location location;
        location.latitude = saved.location_lat;
        location.longitude = saved.location_lng;
        location.label = saved.location_label;
        if(location.valid() && !force) return location;

        WaitCursor wait;
        if(error) error->clear();
        QString lookup_error;
        QJsonObject object = getJson(QStringLiteral("https://ipapi.co/json/"), &lookup_error);
        const QJsonValue lat = object.value(QStringLiteral("latitude"));
        const QJsonValue lng = object.value(QStringLiteral("longitude"));
        bool found = lat.type() == QJsonValue::Double && lng.type() == QJsonValue::Double;
        if(found){
            location.latitude = lat.toDouble();
            location.longitude = lng.toDouble();
        }else{
            // ipapi.co rate-limits some networks; ipinfo.io is a small fallback.
            lookup_error.clear();
            object = getJson(QStringLiteral("https://ipinfo.io/json"), &lookup_error);
            const QStringList parts = object.value(QStringLiteral("loc"))
                                          .toString().split(QLatin1Char(','));
            bool lat_ok = false;
            bool lng_ok = false;
            if(parts.size() == 2){
                location.latitude = parts.at(0).trimmed().toDouble(&lat_ok);
                location.longitude = parts.at(1).trimmed().toDouble(&lng_ok);
            }
            found = lat_ok && lng_ok;
        }
        if(!found){
            if(error) *error = lookup_error.isEmpty()
                ? QObject::tr("Could not determine your location from the IP lookup.")
                : QObject::tr("Could not determine your location: %1").arg(lookup_error);
            return {};
        }

        const QString city = object.value(QStringLiteral("city")).toString().trimmed();
        const QString region = object.value(QStringLiteral("region")).toString().trimmed();
        location.label = QStringList{city, region}.join(QStringLiteral(", "));

        saved.location_lat = location.latitude;
        saved.location_lng = location.longitude;
        saved.location_label = location.label;
        UserSettings::save();
        return location;
    }

    QString cachePath()
    {
        return UserSettings::getUserDirectory() + QStringLiteral("radioid_map.json");
    }

    QVector<CatalogImport::RepeaterEntry> find(double latitude, double longitude,
                                               double radius_miles, QString *error)
    {
        WaitCursor wait;
        if(error) error->clear();
        QByteArray data;
        if(!CatalogImport::fetch(QUrl(UserSettings::catalog_import.map_url), &data, error)){
            if(error && error->isEmpty())
                *error = QObject::tr("Could not download the RadioID repeater map.");
            return {};
        }
        const QVector<CatalogImport::RepeaterEntry> nearby =
            findInData(data, latitude, longitude, radius_miles, error);

        // Keep the map dump so the advanced dialog can reuse it.
        if(!nearby.isEmpty()){
            QFile cache(cachePath());
            if(cache.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                cache.write(data);
                cache.close();
                UserSettings::catalog_import.repeater_path = cachePath();
                UserSettings::catalog_import.repeater_format = QStringLiteral("json");
                UserSettings::save();
            }
        }
        return nearby;
    }

    Result apply(const QVector<CatalogImport::RepeaterEntry> &repeaters)
    {
        Result result;
        result.found = repeaters.size();
        WaitCursor wait;

        const QByteArray snapshot = Backup::serializeCurrentCodeplug();
        if(snapshot.isEmpty()){
            result.error = QObject::tr("Could not snapshot the current codeplug.");
            return result;
        }

        CatalogImport::Options options;
        options.create_channels = true;
        options.create_zone = true;
        options.create_scanlist = true;
        options.slot_mode = 0;
        options.zone_name = QObject::tr("Nearby Repeaters");
        options.scanlist_name = options.zone_name;

        QVector<CatalogImport::PlanItem> applied;
        if(!CatalogImport::apply({}, repeaters, options, &applied, &result.error)){
            Backup::restoreCodeplug(snapshot);
            if(result.error.isEmpty())
                result.error = QObject::tr("Could not import the nearby repeaters.");
            return result;
        }

        const CodeplugValidation::Result validation =
            CodeplugValidation::validateXml(Backup::serializeCurrentCodeplug());
        if(validation.hasErrors() || !validation.ok()){
            Backup::restoreCodeplug(snapshot);
            result.error = QObject::tr(
                "The repeater import introduced validation errors and was rolled back.\n\n%1")
                               .arg(CodeplugValidation::format(validation));
            return result;
        }

        for(const CatalogImport::PlanItem &item : applied){
            if(item.type != QStringLiteral("Channel")) continue;
            if(item.action == QStringLiteral("add")) ++result.added;
            else if(item.action == QStringLiteral("skip")) ++result.skipped;
        }

        CatalogImportSettings &saved = UserSettings::catalog_import;
        saved.nearby_last_updated = QDateTime::currentDateTime().toString(Qt::ISODate);
        UserSettings::save();

        const QString scan_prefix = options.scanlist_name + QStringLiteral(" ");
        int scanlist_count = 0;
        for(Anytone::ScanList *scanlist : Anytone::Memory::scanlists){
            if(scanlist && (scanlist->name == options.scanlist_name ||
                            scanlist->name.startsWith(scan_prefix))){
                ++scanlist_count;
            }
        }
        result.summary = QObject::tr(
            "Imported %1 nearby repeaters into %2 channels (%3 skipped because they already "
            "exist) in the '%4' zone and %5 scan list%6.")
                             .arg(result.found)
                             .arg(result.added)
                             .arg(result.skipped)
                             .arg(options.zone_name)
                             .arg(scanlist_count)
                             .arg(scanlist_count == 1 ? QString() : QStringLiteral("s"));
        result.ok = true;
        return result;
    }

    QString lastUpdated()
    {
        const QString stamp = UserSettings::catalog_import.nearby_last_updated;
        if(stamp.isEmpty()) return QObject::tr("never");
        const QDateTime when = QDateTime::fromString(stamp, Qt::ISODate);
        return when.isValid() ? QLocale::system().toString(when, QLocale::ShortFormat)
                              : stamp;
    }

} // namespace NearbyRepeaters
