// Verifies RadioID map.json parsing, radius filtering and nearby-import scan list creation.
#include <QByteArray>
#include <QCoreApplication>
#include <QString>
#include <QXmlStreamWriter>
#include <cstdio>
#include <cmath>

#include "memory/anytone_memory.h"
#include "memory/channel.h"
#include "memory/scanlist.h"
#include "memory/talkgroup.h"
#include "codeplug_validator.h"
#include "nearby_repeaters.h"

namespace {
    bool check(bool condition, const char *message)
    {
        if(!condition) std::fprintf(stderr, "nearby-repeaters-test: FAIL: %s\n", message);
        return condition;
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    const QByteArray data = R"JSON({
      "count": 4,
      "markers": [
        {"callsign":"NEAR","frequency":"440.00000","offset":"+5.000","color_code":1,
         "city":"Kansas City","state":"Missouri","lat":"39.11000","lng":"-94.58000",
         "ts_linked":"TS1 TS2"},
        {"callsign":"MID","frequency":"441.00000","offset":"-5.000","color_code":2,
         "city":"Independence","state":"Missouri","lat":"39.12452","lng":"-94.58000",
         "ts_linked":"TS2"},
        {"callsign":"FAR","frequency":"442.00000","offset":"+5.000","color_code":3,
         "city":"Liberty","state":"Missouri","lat":"39.60000","lng":"-94.58000",
         "ts_linked":"TS1"},
        {"callsign":"NOCOORD","frequency":"443.00000","offset":"+5.000","color_code":1,
         "city":"Nowhere","state":"MO","lat":null,"lng":null,"ts_linked":"TS1"},
        {"callsign":"OOB","frequency":"927.48750","offset":"-5.000","color_code":1,
         "city":"Kansas City","state":"Missouri","lat":"39.10000","lng":"-94.58000",
         "ts_linked":"TS1"}
      ]
    })JSON";

    bool ok = true;
    ok &= check(std::fabs(NearbyRepeaters::distanceMiles(0, 0, 0, 0)) < 0.0001,
                "zero distance");
    ok &= check(std::fabs(NearbyRepeaters::distanceMiles(0, 0, 1, 0) - 69.093) < 0.1,
                "one degree of latitude");

    QString error;
    const auto within25 = NearbyRepeaters::findInData(data, 39.1, -94.58, 25, &error);
    ok &= check(error.isEmpty(), qPrintable(QStringLiteral("25-mile error: %1").arg(error)));
    ok &= check(within25.size() == 2, "two repeaters within 25 miles");
    if(within25.size() == 2){
        ok &= check(within25.at(0).callsign == QStringLiteral("NEAR"),
                    "nearest repeater first");
        ok &= check(std::fabs(within25.at(0).tx_frequency - 445.0) < 0.0001,
                    "RadioID offset translated for radio TX");
        ok &= check(within25.at(0).has_coords, "coordinates parsed from strings");
        ok &= check(within25.at(1).callsign == QStringLiteral("MID"),
                    "second-nearest repeater second");
    }

    error.clear();
    const auto within50 = NearbyRepeaters::findInData(data, 39.1, -94.58, 50, &error);
    ok &= check(error.isEmpty(), qPrintable(QStringLiteral("50-mile error: %1").arg(error)));
    ok &= check(within50.size() == 3, "three repeaters within 50 miles");
    if(within50.size() == 3){
        ok &= check(within50.at(0).callsign != QStringLiteral("OOB") &&
                    within50.at(1).callsign != QStringLiteral("OOB") &&
                    within50.at(2).callsign != QStringLiteral("OOB"),
                    "out-of-band 900 MHz systems are skipped");
    }

    error.clear();
    const auto empty = NearbyRepeaters::findInData(data, 0, 0, 1, &error);
    ok &= check(empty.isEmpty(), "no false positives without coordinates");
    ok &= check(!error.isEmpty(), "empty result has an explanation");

    // The nearby importer must create a scan list mirroring the generated zone.
    Anytone::Memory::init();
    // A real codeplug always has at least one talkgroup for digital channels.
    Anytone::Memory::talkgroups.at(0)->dmr_id = 1;
    Anytone::Memory::talkgroups.at(0)->name = QStringLiteral("Local");
    CatalogImport::Options options;
    options.create_zone = true;
    options.create_scanlist = true;
    options.slot_mode = 0;
    options.zone_name = QStringLiteral("Nearby Repeaters");
    options.scanlist_name = options.zone_name;

    const auto plan = CatalogImport::buildPlan({}, within25, options, &error);
    bool scanlist_planned = false;
    for(const CatalogImport::PlanItem &entry : plan){
        if(entry.type == QStringLiteral("ScanList") &&
           entry.action == QStringLiteral("add") &&
           entry.key == options.scanlist_name){
            scanlist_planned = true;
            break;
        }
    }
    ok &= check(scanlist_planned, "scan list appears in import plan");

    QVector<CatalogImport::PlanItem> applied;
    error.clear();
    ok &= check(CatalogImport::apply({}, within25, options, &applied, &error),
                qPrintable(QStringLiteral("apply: %1").arg(error)));

    Anytone::ScanList *scanlist = nullptr;
    for(Anytone::ScanList *candidate : Anytone::Memory::scanlists){
        if(candidate && candidate->name == options.scanlist_name){
            scanlist = candidate;
            break;
        }
    }
    ok &= check(scanlist != nullptr, "nearby scan list created");
    if(scanlist){
        ok &= check(scanlist->channels.size() == 4,
                    "scan list contains both slots of both nearby repeaters");
        bool all_linked = true;
        for(Anytone::Channel *channel : scanlist->channels){
            if(!channel || channel->scanlist != scanlist ||
               channel->scan_list_idx != scanlist->id){
                all_linked = false;
            }
        }
        ok &= check(all_linked, "channels are assigned to the nearby scan list");

        QByteArray codeplug_xml;
        QXmlStreamWriter stream(&codeplug_xml);
        Anytone::Memory::saveData(stream);
        ok &= check(codeplug_xml.contains(QByteArray("name=\"Nearby Repeaters\"")),
                    "nearby scan list is serialized");
        const CodeplugValidation::Result validation =
            CodeplugValidation::validateXml(codeplug_xml);
        ok &= check(validation.ok() && !validation.hasErrors(),
                    qPrintable(QStringLiteral("scan list validation: %1")
                                   .arg(CodeplugValidation::format(validation))));
    }

    // A 50-mile import can exceed one scan list's 50-channel hardware limit.
    QVector<CatalogImport::RepeaterEntry> many;
    for(int i = 0; i < 30; ++i){
        CatalogImport::RepeaterEntry entry;
        entry.callsign = QStringLiteral("RPT%1").arg(i, 2, 10, QChar('0'));
        entry.rx_frequency = 440.0 + (i * 0.05);
        entry.tx_frequency = entry.rx_frequency + 5.0;
        entry.color_code = 1;
        entry.selected = true;
        many.append(entry);
    }

    Anytone::Memory::init();
    Anytone::Memory::talkgroups.at(0)->dmr_id = 1;
    Anytone::Memory::talkgroups.at(0)->name = QStringLiteral("Local");
    error.clear();
    ok &= check(CatalogImport::apply({}, many, options, nullptr, &error),
                qPrintable(QStringLiteral("large apply: %1").arg(error)));
    int scanlist_total = 0;
    int scanlist_count = 0;
    for(Anytone::ScanList *candidate : Anytone::Memory::scanlists){
        if(!candidate || !candidate->name.startsWith(options.scanlist_name)) continue;
        ++scanlist_count;
        scanlist_total += candidate->channels.size();
        ok &= check(candidate->channels.size() <= 50, "scan list stays within 50 channels");
    }
    ok &= check(scanlist_count == 2, "60 channels create two scan lists");
    ok &= check(scanlist_total == 60, "all channels are present in scan lists");

    // A smaller re-import must remove the stale numbered list.
    error.clear();
    ok &= check(CatalogImport::apply({}, many.mid(0, 2), options, nullptr, &error),
                qPrintable(QStringLiteral("small re-import: %1").arg(error)));
    bool stale_list_cleared = true;
    for(Anytone::ScanList *candidate : Anytone::Memory::scanlists){
        if(candidate && candidate->name == QStringLiteral("Nearby Repeaters 2"))
            stale_list_cleared = false;
    }
    ok &= check(stale_list_cleared, "stale numbered scan list is cleared");

    if(!ok) return 1;
    std::fprintf(stderr, "nearby-repeaters-test: PASS\n");
    return 0;
}
