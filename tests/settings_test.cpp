// Verifies that dialog options survive a save/load cycle. The real settings.ini
// is backed up in memory and restored before the process exits, so running this
// test never changes the user's configuration.
#include <QCoreApplication>
#include <QFile>
#include <cstdio>

#include "user_settings.h"

namespace {
    bool check(bool condition, const char *message)
    {
        if(!condition) std::fprintf(stderr, "settings-test: FAIL: %s\n", message);
        return condition;
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    const QString path = UserSettings::getUserDirectory() + QStringLiteral("/settings.ini");
    QFile settings_file(path);
    const bool existed = settings_file.exists();
    QByteArray original;
    if(existed){
        if(!settings_file.open(QIODevice::ReadOnly)){
            std::fprintf(stderr, "settings-test: cannot back up %s\n", qPrintable(path));
            return 1;
        }
        original = settings_file.readAll();
        settings_file.close();
    }

    BulkEditSettings bulk;
    bulk.object_type = 3;
    bulk.operation = 2;
    bulk.name_filter = QStringLiteral("Repeater");
    bulk.value = QStringLiteral("old");
    bulk.replacement = QStringLiteral("new");

    CatalogImportSettings catalog;
    catalog.tg_path = QStringLiteral("C:/tmp/talkgroups.json");
    catalog.tg_url = QStringLiteral("https://example.invalid/tg");
    catalog.tg_format = QStringLiteral("bm");
    catalog.users_path = QStringLiteral("C:/tmp/users.csv");
    catalog.users_url = QStringLiteral("https://example.invalid/users");
    catalog.import_contacts = true;
    catalog.contacts_last_updated = QStringLiteral("2026-11-22T12:34:56");
    catalog.repeater_path = QStringLiteral("C:/tmp/rptrs.json");
    catalog.repeater_url = QStringLiteral("https://example.invalid/rptrs");
    catalog.repeater_format = QStringLiteral("csv");
    catalog.swap_repeater = false;
    catalog.channel_name_template = QStringLiteral("{callsign}-{slot}");
    catalog.slot_mode = 2;
    catalog.color_code = QStringLiteral("7");
    catalog.rx_frequency = QStringLiteral("440.5875");
    catalog.tx_frequency = QStringLiteral("445.5875");
    catalog.zone_name = QStringLiteral("Test Zone");
    catalog.create_channels = false;
    catalog.create_zone = false;
    catalog.location_lat = 39.09973;
    catalog.location_lng = -94.57857;
    catalog.location_label = QStringLiteral("Kansas City, Missouri");
    catalog.nearby_radius_miles = 50;
    catalog.map_url = QStringLiteral("https://example.invalid/map.json");
    catalog.nearby_last_updated = QStringLiteral("2026-11-23T09:00:00");

    UserSettings::bulk_edit = bulk;
    UserSettings::catalog_import = catalog;
    UserSettings::verify_after_write = true;
    UserSettings::save();

    UserSettings::bulk_edit = BulkEditSettings();
    UserSettings::catalog_import = CatalogImportSettings();
    UserSettings::verify_after_write = false;
    UserSettings::load();

    bool ok = true;
    const BulkEditSettings &b = UserSettings::bulk_edit;
    ok &= check(b.object_type == bulk.object_type, "bulk object_type");
    ok &= check(b.operation == bulk.operation, "bulk operation");
    ok &= check(b.name_filter == bulk.name_filter, "bulk name_filter");
    ok &= check(b.value == bulk.value, "bulk value");
    ok &= check(b.replacement == bulk.replacement, "bulk replacement");

    const CatalogImportSettings &c = UserSettings::catalog_import;
    ok &= check(c.tg_path == catalog.tg_path, "catalog tg_path");
    ok &= check(c.tg_url == catalog.tg_url, "catalog tg_url");
    ok &= check(c.tg_format == catalog.tg_format, "catalog tg_format");
    ok &= check(c.users_path == catalog.users_path, "catalog users_path");
    ok &= check(c.users_url == catalog.users_url, "catalog users_url");
    ok &= check(c.import_contacts == catalog.import_contacts, "catalog import_contacts");
    ok &= check(c.contacts_last_updated == catalog.contacts_last_updated,
                "catalog contacts_last_updated");
    ok &= check(c.repeater_path == catalog.repeater_path, "catalog repeater_path");
    ok &= check(c.repeater_url == catalog.repeater_url, "catalog repeater_url");
    ok &= check(c.repeater_format == catalog.repeater_format, "catalog repeater_format");
    ok &= check(c.swap_repeater == catalog.swap_repeater, "catalog swap_repeater");
    ok &= check(c.channel_name_template == catalog.channel_name_template,
                "catalog channel_name_template");
    ok &= check(c.slot_mode == catalog.slot_mode, "catalog slot_mode");
    ok &= check(c.color_code == catalog.color_code, "catalog color_code");
    ok &= check(c.rx_frequency == catalog.rx_frequency, "catalog rx_frequency");
    ok &= check(c.tx_frequency == catalog.tx_frequency, "catalog tx_frequency");
    ok &= check(c.zone_name == catalog.zone_name, "catalog zone_name");
    ok &= check(c.create_channels == catalog.create_channels, "catalog create_channels");
    ok &= check(c.create_zone == catalog.create_zone, "catalog create_zone");
    ok &= check(c.location_lat == catalog.location_lat, "catalog location_lat");
    ok &= check(c.location_lng == catalog.location_lng, "catalog location_lng");
    ok &= check(c.location_label == catalog.location_label, "catalog location_label");
    ok &= check(c.nearby_radius_miles == catalog.nearby_radius_miles,
                "catalog nearby_radius_miles");
    ok &= check(c.map_url == catalog.map_url, "catalog map_url");
    ok &= check(c.nearby_last_updated == catalog.nearby_last_updated,
                "catalog nearby_last_updated");
    ok &= check(UserSettings::verify_after_write, "verify_after_write");

    // Restore the user's original configuration (or remove a file we created).
    if(existed){
        QFile restore(path);
        if(!restore.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
           restore.write(original) != original.size()){
            std::fprintf(stderr, "settings-test: WARNING: could not restore %s\n", qPrintable(path));
        }
    }else{
        QFile::remove(path);
    }

    if(!ok) return 1;
    std::fprintf(stderr, "self-test: PASS\n");
    return 0;
}
