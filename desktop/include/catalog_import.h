#ifndef CATALOG_IMPORT_H
#define CATALOG_IMPORT_H

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <QVector>

namespace CatalogImport {

    // One talkgroup/contact candidate. `dmr_id` is the stable identity used for
    // insert-vs-update decisions; repeat imports update in place.
    struct TalkgroupEntry {
        int dmr_id = 0;
        QString name;
        QString callsign;
        QString city;
        QString state;
        QString country;
        int call_type = 0; // 0 = group, 1 = private, 2 = all
        QString source;
        bool selected = true;
    };

    // Frequencies are always in MHz and already translated to the *radio*
    // perspective when the entry is parsed.
    struct RepeaterEntry {
        double rx_frequency = 0; // repeater output / radio RX
        double tx_frequency = 0; // repeater input  / radio TX
        int color_code = 1;
        int ctcss_hz = 0;
        int slot = 0; // preferred slot, 0-based
        QString callsign;
        QString location;
        QString source;
        bool selected = true;
        // Populated when the source carries coordinates (RadioID map.json).
        double lat = 0;
        double lng = 0;
        bool has_coords = false;
        double distance_miles = 0;
    };

    struct Options {
        // Tokens: {name}, {id}, {slot}, {callsign}, {location}
        QString channel_name_template = QStringLiteral("{name} S{slot}");
        int slot_mode = 0; // 0 = both slots, 1 = slot 1 only, 2 = slot 2 only
        int color_code = 1;
        double rx_frequency = 0; // used for TG channels without repeater data
        double tx_frequency = 0; // 0 = simplex
        QString zone_name = QStringLiteral("Imported TGs");
        bool create_channels = true;
        bool create_zone = true;
        // Optional scan list mirroring the generated zone members. Off for advanced
        // imports so existing behaviour is unchanged.
        bool create_scanlist = false;
        QString scanlist_name;
        bool update_existing = true;
        bool import_contacts = false;
        bool swap_repeater_tx_rx = true;
        int max_entries = 50000;
    };

    struct PlanItem {
        QString type;   // Talkgroup, Channel, Zone, ScanList, Contact
        QString action; // add, update, skip
        QString key;
        QString detail;
    };

    // Parsers ---------------------------------------------------------------
    QVector<TalkgroupEntry> parseTalkgroupsJson(const QByteArray &data,
                                                QString *error = nullptr);
    QVector<TalkgroupEntry> parseTalkgroupsCsv(const QByteArray &data,
                                               QString *error = nullptr);
    QVector<TalkgroupEntry> parseRadioIdUsers(const QByteArray &data,
                                              QString *error = nullptr,
                                              int limit = 50000);
    QVector<RepeaterEntry> parseRepeatersJson(const QByteArray &data,
                                              QString *error = nullptr);
    QVector<RepeaterEntry> parseRepeatersCsv(const QByteArray &data,
                                             bool swapTxRx,
                                             QString *error = nullptr);

    // Blocking HTTP GET with redirects and a timeout. Safe to call from a
    // worker thread; the GUI caller shows a wait cursor around it.
    bool fetch(const QUrl &url, QByteArray *out, QString *error = nullptr,
               int timeoutMs = 30000);

    // Preview / apply -------------------------------------------------------
    // Both functions operate on the global Anytone::Memory model, which must
    // already have been loaded from a .atd. `buildPlan` never mutates it.
    QVector<PlanItem> buildPlan(const QVector<TalkgroupEntry> &talkgroups,
                                const QVector<RepeaterEntry> &repeaters,
                                const Options &options,
                                QString *error = nullptr);
    bool apply(const QVector<TalkgroupEntry> &talkgroups,
               const QVector<RepeaterEntry> &repeaters,
               const Options &options,
               QVector<PlanItem> *applied = nullptr,
               QString *error = nullptr);

    bool selfTest(QString *failure = nullptr);

} // namespace CatalogImport

#endif // CATALOG_IMPORT_H
