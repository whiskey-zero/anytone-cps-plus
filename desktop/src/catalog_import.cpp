#include "catalog_import.h"

#include "constants.h"
#include "memory/anytone_memory.h"
#include "memory/channel.h"
#include "memory/digital_contact.h"
#include "memory/scanlist.h"
#include "memory/talkgroup.h"
#include "memory/zone.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

using namespace Anytone;

namespace CatalogImport {

    namespace {
        // D878UV II / D890UV scan-list records hold 50 channel slots.
        constexpr int kMaxScanListChannels = 50;

        QString clean(const QString &value)
        {
            QString result = value.trimmed();
            if(result.startsWith('"') && result.endsWith('"') && result.size() >= 2)
                result = result.mid(1, result.size() - 2);
            if(result.startsWith(QChar(0xfeff))) result.remove(0, 1);
            return result.trimmed();
        }

        QString key(const QString &value)
        {
            return clean(value).toLower();
        }

        QString scanlistName(const Options &options, int chunk = 0)
        {
            const QString base = options.scanlist_name.isEmpty() ? options.zone_name
                                                                 : options.scanlist_name;
            return chunk == 0 ? base : QStringLiteral("%1 %2").arg(base).arg(chunk + 1);
        }

        QVector<QStringList> csvRows(const QByteArray &data, QString *error)
        {
            QVector<QStringList> rows;
            const QString text = QString::fromUtf8(data);
            const int newline = text.indexOf('\n');
            const QString first = newline < 0 ? text : text.left(newline);
            const QChar delimiter = first.count('\t') > first.count(',') ? QChar('\t') : QChar(',');

            QStringList row;
            QString field;
            bool quoted = false;
            for(int i = 0; i < text.size(); ++i){
                const QChar c = text.at(i);
                if(quoted){
                    if(c == '"'){
                        if(i + 1 < text.size() && text.at(i + 1) == '"'){
                            field += '"';
                            ++i;
                        }else{
                            quoted = false;
                        }
                    }else{
                        field += c;
                    }
                    continue;
                }
                if(c == '"' && field.trimmed().isEmpty()){
                    quoted = true;
                }else if(c == delimiter){
                    row.append(field);
                    field.clear();
                }else if(c == '\n' || c == '\r'){
                    if(c == '\r' && i + 1 < text.size() && text.at(i + 1) == '\n') ++i;
                    row.append(field);
                    field.clear();
                    if(!row.isEmpty() && !(row.size() == 1 && row.first().trimmed().isEmpty()))
                        rows.append(row);
                    row.clear();
                }else{
                    field += c;
                }
            }
            if(!field.isEmpty() || !row.isEmpty()){
                row.append(field);
                rows.append(row);
            }
            if(rows.isEmpty() && error) *error = QStringLiteral("CSV file is empty");
            return rows;
        }

        int column(const QStringList &header, const QStringList &candidates)
        {
            for(const QString &candidate : candidates){
                for(int i = 0; i < header.size(); ++i){
                    if(key(header.at(i)) == key(candidate)) return i;
                }
            }
            return -1;
        }

        QString cell(const QStringList &row, int index)
        {
            return index >= 0 && index < row.size() ? clean(row.at(index)) : QString();
        }

        QString field(const QStringList &row, const QStringList &header,
                      const QStringList &candidates)
        {
            return cell(row, column(header, candidates));
        }

        int integer(const QString &value, int fallback = 0)
        {
            bool ok = false;
            const int result = value.toInt(&ok);
            return ok ? result : fallback;
        }

        double number(const QString &value, double fallback = 0)
        {
            QRegularExpression re(QStringLiteral("[-+]?[0-9]*\\.?[0-9]+"));
            const QRegularExpressionMatch match = re.match(value);
            if(!match.hasMatch()) return fallback;
            bool ok = false;
            const double result = match.captured().toDouble(&ok);
            return ok ? result : fallback;
        }

        int ctcssIndex(const QString &value)
        {
            const double hz = number(value, 0);
            if(hz <= 0) return -1;
            const QString text = QString::number(hz, 'f', 1);
            for(int i = 0; i < Constants::CTCSS_CODE.size(); ++i){
                if(Constants::CTCSS_CODE.at(i) == text) return i;
            }
            return -1;
        }

        int callType(const QString &value)
        {
            const int index = Constants::CALL_TYPE.indexOf(value);
            return index < 0 ? 0 : index;
        }

        QVector<TalkgroupEntry> deduplicate(QVector<TalkgroupEntry> entries)
        {
            QSet<int> seen;
            QVector<TalkgroupEntry> result;
            for(const TalkgroupEntry &entry : entries){
                if(entry.dmr_id <= 0 || seen.contains(entry.dmr_id)) continue;
                seen.insert(entry.dmr_id);
                result.append(entry);
            }
            return result;
        }

        // Slots are only ever reserved, never released, so a cursor always finds
        // the lowest free slot without rebuilding the whole slot list per item.
        int takeFreeSlot(int &cursor, int count, QSet<int> &reserved)
        {
            while(cursor < count && reserved.contains(cursor)) ++cursor;
            if(cursor >= count) return -1;
            const int slot = cursor++;
            reserved.insert(slot);
            return slot;
        }

        QVector<int> wantedSlots(const Options &options, int preferred = 1)
        {
            if(options.slot_mode == 1) return {0};
            if(options.slot_mode == 2) return {1};
            return {0, 1};
        }

        QString expandName(const QString &pattern, const QString &name, int id,
                           int slot, const QString &callsign, const QString &location)
        {
            QString result = pattern;
            result.replace(QStringLiteral("{name}"), name, Qt::CaseInsensitive);
            result.replace(QStringLiteral("{id}"), QString::number(id), Qt::CaseInsensitive);
            result.replace(QStringLiteral("{slot}"), QString::number(slot + 1), Qt::CaseInsensitive);
            result.replace(QStringLiteral("{callsign}"), callsign, Qt::CaseInsensitive);
            result.replace(QStringLiteral("{location}"), location, Qt::CaseInsensitive);
            return result.trimmed();
        }

        PlanItem item(const QString &type, const QString &action,
                      const QString &key_, const QString &detail)
        {
            PlanItem result;
            result.type = type;
            result.action = action;
            result.key = key_;
            result.detail = detail;
            return result;
        }
    }

    // -----------------------------------------------------------------------
    // Parsers
    // -----------------------------------------------------------------------
    QVector<TalkgroupEntry> parseTalkgroupsJson(const QByteArray &data, QString *error)
    {
        QJsonParseError parse_error;
        const QJsonDocument document = QJsonDocument::fromJson(data, &parse_error);
        if(parse_error.error != QJsonParseError::NoError || !document.isObject()){
            if(error) *error = parse_error.errorString();
            return {};
        }
        QJsonObject object = document.object();
        if(object.contains(QStringLiteral("talkgroups")) &&
           object.value(QStringLiteral("talkgroups")).isObject())
            object = object.value(QStringLiteral("talkgroups")).toObject();

        QVector<TalkgroupEntry> result;
        for(QJsonObject::const_iterator it = object.constBegin(); it != object.constEnd(); ++it){
            const int id = it.key().toInt();
            if(id <= 0) continue;
            QString name;
            if(it.value().isString()){
                name = it.value().toString();
            }else if(it.value().isObject()){
                name = it.value().toObject().value(QStringLiteral("name")).toString();
            }
            if(name.isEmpty()) continue;
            TalkgroupEntry entry;
            entry.dmr_id = id;
            entry.name = name;
            entry.source = QStringLiteral("brandmeister");
            result.append(entry);
        }
        return deduplicate(result);
    }

    QVector<TalkgroupEntry> parseTalkgroupsCsv(const QByteArray &data, QString *error)
    {
        const QVector<QStringList> rows = csvRows(data, error);
        if(rows.isEmpty()) return {};
        const QStringList header = rows.first();
        const int id_col = column(header, {QStringLiteral("DMR ID"), QStringLiteral("TG ID"),
                                           QStringLiteral("Talkgroup ID"),
                                           QStringLiteral("Radio ID"),
                                           QStringLiteral("ID"), QStringLiteral("No.")});
        const int name_col = column(header, {QStringLiteral("Name"), QStringLiteral("TG Name"),
                                             QStringLiteral("Talkgroup Name"),
                                             QStringLiteral("Talkgroup"),
                                             QStringLiteral("Description")});
        if(id_col < 0 || name_col < 0){
            if(error) *error = QStringLiteral("CSV must have an ID column and a Name column");
            return {};
        }
        const int call_col = column(header, {QStringLiteral("Call Type")});
        const int callsign_col = column(header, {QStringLiteral("Callsign"),
                                                 QStringLiteral("Call Sign")});
        const int city_col = column(header, {QStringLiteral("City")});
        const int state_col = column(header, {QStringLiteral("State")});
        const int country_col = column(header, {QStringLiteral("Country")});

        QVector<TalkgroupEntry> result;
        for(int i = 1; i < rows.size(); ++i){
            const QStringList &row = rows.at(i);
            TalkgroupEntry entry;
            entry.dmr_id = integer(cell(row, id_col));
            entry.name = cell(row, name_col);
            entry.call_type = callType(cell(row, call_col));
            entry.callsign = cell(row, callsign_col);
            entry.city = cell(row, city_col);
            entry.state = cell(row, state_col);
            entry.country = cell(row, country_col);
            entry.source = QStringLiteral("csv");
            if(entry.dmr_id > 0 && !entry.name.isEmpty()) result.append(entry);
        }
        return deduplicate(result);
    }

    QVector<TalkgroupEntry> parseRadioIdUsers(const QByteArray &data, QString *error, int limit)
    {
        const QVector<QStringList> rows = csvRows(data, error);
        if(rows.isEmpty()) return {};
        const QStringList header = rows.first();
        const bool has_header = key(header.value(0)).contains(QStringLiteral("radio"));
        const int id_col = has_header ? column(header, {QStringLiteral("RADIO_ID"),
                                                        QStringLiteral("Radio ID"),
                                                        QStringLiteral("DMR ID")}) : 0;
        const int call_col = has_header ? column(header, {QStringLiteral("CALLSIGN"),
                                                          QStringLiteral("Callsign")}) : 1;
        const int first_col = has_header ? column(header, {QStringLiteral("FIRST_NAME"),
                                                           QStringLiteral("First Name")}) : 2;
        const int last_col = has_header ? column(header, {QStringLiteral("LAST_NAME"),
                                                          QStringLiteral("Last Name")}) : 3;
        const int city_col = has_header ? column(header, {QStringLiteral("CITY"),
                                                          QStringLiteral("City")}) : 4;
        const int state_col = has_header ? column(header, {QStringLiteral("STATE"),
                                                           QStringLiteral("State")}) : 5;
        const int country_col = has_header ? column(header, {QStringLiteral("COUNTRY"),
                                                             QStringLiteral("Country")}) : 6;
        if(id_col < 0 || call_col < 0){
            if(error) *error = QStringLiteral("unrecognised RadioID user CSV header");
            return {};
        }

        QVector<TalkgroupEntry> result;
        for(int i = has_header ? 1 : 0; i < rows.size(); ++i){
            const QStringList &row = rows.at(i);
            TalkgroupEntry entry;
            entry.dmr_id = integer(cell(row, id_col));
            entry.callsign = cell(row, call_col);
            const QString first = cell(row, first_col);
            const QString last = cell(row, last_col);
            entry.name = (entry.callsign + QStringLiteral(" ") + first).trimmed();
            if(entry.name.isEmpty()) entry.name = last;
            entry.city = cell(row, city_col);
            entry.state = cell(row, state_col);
            entry.country = cell(row, country_col);
            entry.source = QStringLiteral("radioid");
            if(entry.dmr_id > 0 && !entry.name.isEmpty()) result.append(entry);
            if(limit > 0 && result.size() >= limit) break;
        }
        return deduplicate(result);
    }

    QVector<RepeaterEntry> parseRepeatersJson(const QByteArray &data, QString *error)
    {
        QJsonParseError parse_error;
        const QJsonDocument document = QJsonDocument::fromJson(data, &parse_error);
        if(parse_error.error != QJsonParseError::NoError || !document.isObject()){
            if(error) *error = parse_error.errorString();
            return {};
        }
        // rptrs.json is the plain dump; map.json is the same data with
        // coordinates (needed for radius searches).
        QJsonValue list = document.object().value(QStringLiteral("rptrs"));
        if(!list.isArray()) list = document.object().value(QStringLiteral("markers"));
        if(!list.isArray()){
            if(error) *error = QStringLiteral("missing 'rptrs' or 'markers' array");
            return {};
        }
        QVector<RepeaterEntry> result;
        for(const QJsonValue &value : list.toArray()){
            const QJsonObject object = value.toObject();
            RepeaterEntry entry;
            entry.callsign = object.value(QStringLiteral("callsign")).toString();
            entry.rx_frequency = object.value(QStringLiteral("frequency")).toString().toDouble();
            const QString offset = object.value(QStringLiteral("offset")).toString();
            const double shift = number(offset, 0);
            entry.tx_frequency = entry.rx_frequency > 0 ? entry.rx_frequency + shift : 0;
            entry.color_code = object.value(QStringLiteral("color_code")).toInt();
            if(entry.color_code <= 0 || entry.color_code > 15) entry.color_code = 1;
            const QString location = QStringList{object.value(QStringLiteral("city")).toString(),
                                                 object.value(QStringLiteral("state")).toString()}
                                         .join(QStringLiteral(", ")).trimmed();
            entry.location = location;
            const QString linked = object.value(QStringLiteral("ts_linked")).toString();
            if(!linked.contains(QStringLiteral("TS1"), Qt::CaseInsensitive) &&
               linked.contains(QStringLiteral("TS2"), Qt::CaseInsensitive))
                entry.slot = 1;
            const QJsonValue lat = object.value(QStringLiteral("lat"));
            const QJsonValue lng = object.value(QStringLiteral("lng"));
            if((lat.isString() || lat.isDouble()) && (lng.isString() || lng.isDouble())){
                entry.lat = number(lat.toString(), 0);
                entry.lng = number(lng.toString(), 0);
                entry.has_coords = entry.lat >= -90 && entry.lat <= 90 &&
                                   entry.lng >= -180 && entry.lng <= 180;
            }
            entry.source = QStringLiteral("radioid");
            if(entry.rx_frequency > 0) result.append(entry);
        }
        return result;
    }

    QVector<RepeaterEntry> parseRepeatersCsv(const QByteArray &data, bool swapTxRx, QString *error)
    {
        const QVector<QStringList> rows = csvRows(data, error);
        if(rows.isEmpty()) return {};
        const QStringList header = rows.first();
        const int call_col = column(header, {QStringLiteral("Callsign"), QStringLiteral("Call Sign")});
        const int rx_col = column(header, {QStringLiteral("RX Frequency"),
                                           QStringLiteral("Receive Frequency"),
                                           QStringLiteral("Frequency")});
        const int tx_col = column(header, {QStringLiteral("TX Frequency"),
                                           QStringLiteral("Transmit Frequency")});
        const int offset_col = column(header, {QStringLiteral("Offset")});
        const int cc_col = column(header, {QStringLiteral("Color Code"),
                                           QStringLiteral("RX Color Code")});
        const int tone_col = column(header, {QStringLiteral("CTCSS"), QStringLiteral("RX CTCSS"),
                                             QStringLiteral("Tone"), QStringLiteral("PL")});
        const int city_col = column(header, {QStringLiteral("City")});
        const int state_col = column(header, {QStringLiteral("State")});
        if(rx_col < 0 && (tx_col < 0 || offset_col < 0)){
            if(error) *error = QStringLiteral("repeater CSV needs RX/TX frequencies or RX + offset");
            return {};
        }

        QVector<RepeaterEntry> result;
        for(int i = 1; i < rows.size(); ++i){
            const QStringList &row = rows.at(i);
            RepeaterEntry entry;
            const double source_rx = number(cell(row, rx_col));
            double source_tx = number(cell(row, tx_col));
            if(source_tx == 0 && offset_col >= 0)
                source_tx = source_rx + number(cell(row, offset_col));
            // Source lists normally describe the repeater: TX is its output
            // (what the radio receives). Translate unless the user says the
            // frequencies are already radio-centric.
            entry.rx_frequency = swapTxRx ? source_tx : source_rx;
            entry.tx_frequency = swapTxRx ? source_rx : source_tx;
            entry.callsign = cell(row, call_col);
            entry.location = QStringList{cell(row, city_col), cell(row, state_col)}
                                 .join(QStringLiteral(", ")).trimmed();
            entry.color_code = integer(cell(row, cc_col), 1);
            if(entry.color_code <= 0 || entry.color_code > 15) entry.color_code = 1;
            entry.ctcss_hz = static_cast<int>(number(cell(row, tone_col)));
            entry.source = QStringLiteral("csv");
            if(entry.rx_frequency > 0) result.append(entry);
        }
        return result;
    }

    bool fetch(const QUrl &url, QByteArray *out, QString *error, int timeoutMs)
    {
        if(!url.isValid()){
            if(error) *error = QStringLiteral("invalid URL");
            return false;
        }
        QNetworkAccessManager manager;
        QNetworkRequest request(url);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             QNetworkRequest::NoLessSafeRedirectPolicy);
        request.setHeader(QNetworkRequest::UserAgentHeader,
                          QStringLiteral("anytone-cps-plus/1.0"));
        QNetworkReply *reply = manager.get(request);
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(timeoutMs);
        loop.exec();
        if(!reply->isFinished()){
            reply->abort();
            if(error) *error = QStringLiteral("network request timed out");
            reply->deleteLater();
            return false;
        }
        if(reply->error() != QNetworkReply::NoError){
            if(error) *error = reply->errorString();
            reply->deleteLater();
            return false;
        }
        if(out) *out = reply->readAll();
        reply->deleteLater();
        return true;
    }

    // -----------------------------------------------------------------------
    // Preview
    // -----------------------------------------------------------------------
    QVector<PlanItem> buildPlan(const QVector<TalkgroupEntry> &talkgroups,
                                const QVector<RepeaterEntry> &repeaters,
                                const Options &options, QString *error)
    {
        Q_UNUSED(error);
        QVector<PlanItem> plan;
        QSet<int> dmr_ids;
        QHash<int, int> tg_slot_by_dmr;
        QSet<int> reserved_tg_slots;
        for(Talkgroup *tg : Memory::talkgroups){
            if(!tg || tg->dmr_id == 0) continue;
            dmr_ids.insert(static_cast<int>(tg->dmr_id));
            tg_slot_by_dmr.insert(static_cast<int>(tg->dmr_id), tg->id);
            reserved_tg_slots.insert(tg->id);
        }
        int next_tg_slot = 0;
        while(reserved_tg_slots.contains(next_tg_slot)) ++next_tg_slot;
        QSet<QString> channel_keys;
        for(Channel *ch : Memory::channels){
            if(ch && ch->rx_frequency > 0)
                channel_keys.insert(ch->name + QStringLiteral("|") +
                                    QString::number(ch->rx_frequency) + QStringLiteral("|") +
                                    QString::number(ch->contact_idx));
        }
        QSet<QString> zone_names;
        for(Zone *zone : Memory::zones){
            if(zone && !zone->name.isEmpty()) zone_names.insert(zone->name);
        }
        QSet<QString> scanlist_names;
        for(ScanList *scanlist : Memory::scanlists){
            if(scanlist && !scanlist->name.isEmpty()) scanlist_names.insert(scanlist->name);
        }

        int tg_added = 0;
        int tg_updated = 0;
        int channel_added = 0;
        int channel_skipped = 0;
        for(const TalkgroupEntry &entry : talkgroups){
            if(!entry.selected || entry.dmr_id <= 0) continue;
            if(options.import_contacts && entry.source == QStringLiteral("radioid")) continue;
            const bool exists = dmr_ids.contains(entry.dmr_id);
            if(exists && options.update_existing) ++tg_updated;
            else if(!exists) ++tg_added;
            const int tg_slot = exists ? tg_slot_by_dmr.value(entry.dmr_id, -1)
                                       : next_tg_slot++;
            dmr_ids.insert(entry.dmr_id);

            if(!options.create_channels || options.rx_frequency <= 0) continue;
            for(int slot : wantedSlots(options)){
                const QString name = expandName(options.channel_name_template, entry.name,
                                                entry.dmr_id, slot, entry.callsign, QString());
                const QString channel_key = name + QStringLiteral("|") +
                    QString::number(qRound(options.rx_frequency * 100000)) + QStringLiteral("|") +
                    QString::number(tg_slot);
                if(channel_keys.contains(channel_key)) ++channel_skipped;
                else ++channel_added;
            }
        }
        if(tg_added) plan.append(item(QStringLiteral("Talkgroup"), QStringLiteral("add"),
                                      QString::number(tg_added),
                                      QStringLiteral("new talkgroup DMR IDs")));
        if(tg_updated) plan.append(item(QStringLiteral("Talkgroup"), QStringLiteral("update"),
                                        QString::number(tg_updated),
                                        QStringLiteral("existing talkgroups updated in place")));
        if(channel_added) plan.append(item(QStringLiteral("Channel"), QStringLiteral("add"),
                                           QString::number(channel_added),
                                           QStringLiteral("new digital channels")));
        if(channel_skipped) plan.append(item(QStringLiteral("Channel"), QStringLiteral("skip"),
                                             QString::number(channel_skipped),
                                             QStringLiteral("existing channels left unchanged")));

        int repeater_added = 0;
        for(const RepeaterEntry &entry : repeaters){
            if(!entry.selected || entry.rx_frequency <= 0) continue;
            const int slot_count = options.slot_mode == 0 ? 2 : 1;
            repeater_added += slot_count;
        }
        if(repeater_added) plan.append(item(QStringLiteral("Channel"), QStringLiteral("add"),
                                            QString::number(repeater_added),
                                            QStringLiteral("repeater channels")));
        if(options.create_zone && (tg_added || channel_added || repeater_added || tg_updated)){
            plan.append(item(QStringLiteral("Zone"),
                             zone_names.contains(options.zone_name) ? QStringLiteral("update")
                                                                    : QStringLiteral("add"),
                             options.zone_name, QStringLiteral("zone members")));
        }
        const int scanlist_channel_count = channel_added + channel_skipped + repeater_added;
        if(options.create_scanlist && scanlist_channel_count > 0){
            const int chunks = (scanlist_channel_count + kMaxScanListChannels - 1) /
                               kMaxScanListChannels;
            for(int chunk = 0; chunk < chunks; ++chunk){
                const QString name = scanlistName(options, chunk);
                plan.append(item(QStringLiteral("ScanList"),
                                 scanlist_names.contains(name) ? QStringLiteral("update")
                                                               : QStringLiteral("add"),
                                 name, QStringLiteral("scan list members")));
            }
        }
        if(options.import_contacts){
            int contacts = 0;
            for(const TalkgroupEntry &entry : talkgroups){
                if(entry.selected && entry.source == QStringLiteral("radioid")) ++contacts;
            }
            if(contacts) plan.append(item(QStringLiteral("Contact"), QStringLiteral("add"),
                                          QString::number(contacts),
                                          QStringLiteral("digital contacts")));
        }
        return plan;
    }

    // -----------------------------------------------------------------------
    // Apply
    // -----------------------------------------------------------------------
    bool apply(const QVector<TalkgroupEntry> &talkgroups,
               const QVector<RepeaterEntry> &repeaters,
               const Options &options,
               QVector<PlanItem> *applied, QString *error)
    {
        auto record = [applied](const QString &type, const QString &action,
                                const QString &key_, const QString &detail){
            if(applied) applied->append(item(type, action, key_, detail));
        };
        auto fail = [error](const QString &message){
            if(error) *error = message;
            return false;
        };

        QHash<int, Talkgroup *> tg_by_dmr;
        QSet<int> used_tg_slots;
        int next_tg_slot = 0;
        for(Talkgroup *tg : Memory::talkgroups){
            if(!tg || tg->dmr_id == 0) continue;
            tg_by_dmr.insert(static_cast<int>(tg->dmr_id), tg);
            used_tg_slots.insert(tg->id);
        }

        QHash<int, DigitalContact *> contact_by_id;
        QSet<int> used_contact_slots;
        int next_contact_slot = 0;
        if(options.import_contacts){
            for(DigitalContact *contact : Memory::digital_contacts){
                if(!contact || contact->radio_id == 0) continue;
                contact_by_id.insert(static_cast<int>(contact->radio_id), contact);
                used_contact_slots.insert(static_cast<int>(contact->id));
            }
        }

        QHash<QString, Channel *> channel_by_key;
        QSet<int> used_channel_slots;
        int next_channel_slot = 0;
        for(Channel *ch : Memory::channels){
            if(!ch || ch->rx_frequency == 0) continue;
            const QString k = ch->name + QStringLiteral("|") +
                QString::number(ch->rx_frequency) + QStringLiteral("|") +
                QString::number(ch->contact_idx);
            channel_by_key.insert(k, ch);
            used_channel_slots.insert(ch->id);
        }

        QHash<QString, Zone *> zone_by_name;
        QSet<int> used_zone_slots;
        int next_zone_slot = 0;
        for(Zone *zone : Memory::zones){
            if(!zone) continue;
            if(!zone->name.isEmpty()) zone_by_name.insert(zone->name, zone);
            if(!zone->name.isEmpty() || !zone->channels.isEmpty())
                used_zone_slots.insert(zone->id);
        }

        QHash<QString, ScanList *> scanlist_by_name;
        QSet<int> used_scanlist_slots;
        int next_scanlist_slot = 0;
        for(ScanList *scanlist : Memory::scanlists){
            if(!scanlist) continue;
            if(!scanlist->name.isEmpty()) scanlist_by_name.insert(scanlist->name, scanlist);
            if(!scanlist->name.isEmpty() || !scanlist->channels.isEmpty())
                used_scanlist_slots.insert(scanlist->id);
        }

        QVector<Channel *> generated_channels;

        // Talkgroups and their channels ------------------------------------
        for(const TalkgroupEntry &entry : talkgroups){
            if(!entry.selected || entry.dmr_id <= 0) continue;

            // RadioID user records are contacts only. Importing thousands of
            // them as talkgroups/channels would flood the codeplug.
            if(options.import_contacts && entry.source == QStringLiteral("radioid")){
                DigitalContact *contact = contact_by_id.value(entry.dmr_id, nullptr);
                if(!contact){
                    const int slot = takeFreeSlot(next_contact_slot,
                                                  Memory::digital_contacts.size(),
                                                  used_contact_slots);
                    if(slot < 0) return fail(QStringLiteral("digital contact capacity exhausted"));
                    contact = Memory::digital_contacts.at(slot);
                    contact_by_id.insert(entry.dmr_id, contact);
                    contact->radio_id = static_cast<uint32_t>(entry.dmr_id);
                    record(QStringLiteral("Contact"), QStringLiteral("add"),
                           QString::number(entry.dmr_id), entry.name);
                }
                contact->callsign = entry.callsign;
                contact->name = entry.name;
                contact->city = entry.city;
                contact->state = entry.state;
                contact->country = entry.country;
                contact->call_type = static_cast<uint8_t>(entry.call_type);
                continue;
            }

            Talkgroup *tg = tg_by_dmr.value(entry.dmr_id, nullptr);
            if(tg){
                if(!options.update_existing){
                    record(QStringLiteral("Talkgroup"), QStringLiteral("skip"),
                           QString::number(entry.dmr_id), QStringLiteral("already present"));
                    continue;
                }
                bool changed = false;
                if(tg->name != entry.name){ tg->name = entry.name; changed = true; }
                if(entry.call_type >= 0 && tg->call_type != entry.call_type){
                    tg->call_type = static_cast<uint8_t>(entry.call_type);
                    changed = true;
                }
                record(QStringLiteral("Talkgroup"), changed ? QStringLiteral("update") : QStringLiteral("skip"),
                       QString::number(entry.dmr_id), entry.name);
            }else{
                const int slot = takeFreeSlot(next_tg_slot, Memory::talkgroups.size(),
                                              used_tg_slots);
                if(slot < 0) return fail(QStringLiteral("talkgroup capacity exhausted"));
                tg = Memory::talkgroups.at(slot);
                tg->dmr_id = static_cast<uint32_t>(entry.dmr_id);
                tg->name = entry.name;
                tg->call_type = static_cast<uint8_t>(entry.call_type);
                tg->call_alert = 0;
                tg_by_dmr.insert(entry.dmr_id, tg);
                record(QStringLiteral("Talkgroup"), QStringLiteral("add"),
                       QString::number(entry.dmr_id), entry.name);
            }

            if(!options.create_channels || options.rx_frequency <= 0) continue;
            const int rx = qRound(options.rx_frequency * 100000);
            const int tx = options.tx_frequency > 0 ? qRound(options.tx_frequency * 100000) : rx;
            for(int slot : wantedSlots(options)){
                const QString name = expandName(options.channel_name_template, entry.name,
                                                entry.dmr_id, slot, entry.callsign, QString());
                const QString k = name + QStringLiteral("|") + QString::number(rx) +
                    QStringLiteral("|") + QString::number(tg->id);
                Channel *ch = channel_by_key.value(k, nullptr);
                if(ch){
                    record(QStringLiteral("Channel"), QStringLiteral("skip"), name,
                           QStringLiteral("already present"));
                    generated_channels.append(ch);
                    continue;
                }
                const int channel_slot = takeFreeSlot(next_channel_slot, Memory::channels.size(),
                                                      used_channel_slots);
                if(channel_slot < 0) return fail(QStringLiteral("channel capacity exhausted"));
                ch = Memory::channels.at(channel_slot);
                channel_by_key.insert(k, ch);
                ch->name = name;
                ch->setFrequency(rx, tx);
                ch->channel_type = 1; // D-Digital
                ch->time_slot = static_cast<uint8_t>(slot);
                ch->rx_color_code_idx = static_cast<uint8_t>(options.color_code);
                ch->tx_color_code_idx = static_cast<uint8_t>(options.color_code);
                ch->contact_idx = tg->id;
                ch->band_width = 1;
                ch->tx_power = 2;
                generated_channels.append(ch);
                record(QStringLiteral("Channel"), QStringLiteral("add"), name,
                       QStringLiteral("slot %1, CC %2").arg(slot + 1).arg(options.color_code));
            }
        }

        // Repeater channels -------------------------------------------------
        for(const RepeaterEntry &entry : repeaters){
            if(!entry.selected || entry.rx_frequency <= 0) continue;
            QVector<int> slot_ids;
            if(options.slot_mode == 0) slot_ids = {0, 1};
            else if(entry.slot == (options.slot_mode == 1 ? 0 : 1)) slot_ids = {entry.slot};
            else slot_ids = {options.slot_mode == 1 ? 0 : 1};
            for(int slot : slot_ids){
                const QString name = expandName(options.channel_name_template, entry.callsign,
                                                0, slot, entry.callsign, entry.location);
                const int rx = qRound(entry.rx_frequency * 100000);
                const int tx = qRound((entry.tx_frequency > 0 ? entry.tx_frequency
                                                              : entry.rx_frequency) * 100000);
                const QString k = name + QStringLiteral("|") + QString::number(rx) +
                    QStringLiteral("|0");
                Channel *ch = channel_by_key.value(k, nullptr);
                if(ch){
                    record(QStringLiteral("Channel"), QStringLiteral("skip"), name,
                           QStringLiteral("already present"));
                    generated_channels.append(ch);
                    continue;
                }
                const int channel_slot = takeFreeSlot(next_channel_slot, Memory::channels.size(),
                                                      used_channel_slots);
                if(channel_slot < 0) return fail(QStringLiteral("channel capacity exhausted"));
                ch = Memory::channels.at(channel_slot);
                channel_by_key.insert(k, ch);
                ch->name = name;
                ch->setFrequency(rx, tx);
                ch->channel_type = 1;
                ch->time_slot = static_cast<uint8_t>(slot);
                ch->rx_color_code_idx = static_cast<uint8_t>(entry.color_code);
                ch->tx_color_code_idx = static_cast<uint8_t>(entry.color_code);
                ch->band_width = 1;
                ch->tx_power = 2;
                const int tone = ctcssIndex(QString::number(entry.ctcss_hz));
                if(tone >= 0){
                    ch->ctcss_dcs_decode = 1;
                    ch->ctcss_decode_tone = static_cast<uint8_t>(tone);
                }
                generated_channels.append(ch);
                record(QStringLiteral("Channel"), QStringLiteral("add"), name,
                       QStringLiteral("slot %1, CC %2%3")
                           .arg(slot + 1).arg(entry.color_code)
                           .arg(entry.ctcss_hz > 0 ? QStringLiteral(", CTCSS %1 Hz").arg(entry.ctcss_hz)
                                                   : QString()));
            }
        }

        // Zone --------------------------------------------------------------
        if(options.create_zone && !generated_channels.isEmpty()){
            Zone *zone = zone_by_name.value(options.zone_name, nullptr);
            if(!zone){
                const int slot = takeFreeSlot(next_zone_slot, Memory::zones.size(),
                                              used_zone_slots);
                if(slot < 0) return fail(QStringLiteral("zone capacity exhausted"));
                zone = Memory::zones.at(slot);
                zone->name = options.zone_name;
                record(QStringLiteral("Zone"), QStringLiteral("add"), options.zone_name,
                       QStringLiteral("%1 channels").arg(generated_channels.size()));
            }else{
                record(QStringLiteral("Zone"), QStringLiteral("update"), options.zone_name,
                       QStringLiteral("%1 channels").arg(generated_channels.size()));
            }
            zone->temp_member_channel_idxs.clear();
            for(Channel *ch : generated_channels)
                zone->temp_member_channel_idxs.append(static_cast<uint16_t>(ch->id));
            zone->a_channel_idx = 0;
            zone->b_channel_idx = generated_channels.size() > 1 ? 1 : 0;
            zone->hide = false;
            Memory::linkZoneRef();
            Memory::linkChannelRef();
        }

        // Scan lists --------------------------------------------------------
        // Mirror the zone so the nearby import can be scanned immediately. A
        // scan-list record holds 50 channels, so larger zones span several
        // numbered lists instead of silently dropping channels.
        if(options.create_scanlist && !generated_channels.isEmpty()){
            const QString base_name = scanlistName(options);
            QStringList created_names;
            for(int start = 0, chunk = 0; start < generated_channels.size();
                start += kMaxScanListChannels, ++chunk){
                const QVector<Channel *> members =
                    generated_channels.mid(start, kMaxScanListChannels);
                const QString name = scanlistName(options, chunk);
                created_names.append(name);
                ScanList *scanlist = scanlist_by_name.value(name, nullptr);
                if(!scanlist){
                    // The validator allows at most 64 scan lists even though the
                    // codeplug model reserves more slots.
                    const int slot = takeFreeSlot(next_scanlist_slot,
                                                  qMin(Memory::scanlists.size(), 64),
                                                  used_scanlist_slots);
                    if(slot < 0) return fail(QStringLiteral("scan list capacity exhausted"));
                    scanlist = Memory::scanlists.at(slot);
                    scanlist->name = name;
                    scanlist->scan_mode = 0;
                    scanlist->priority_channel_select = 0;
                    scanlist->priority_channel_1 = 0xffff;
                    scanlist->priority_channel_2 = 0xffff;
                    scanlist->revert_channel = 0;
                    scanlist->lookback_time_a = 0;
                    scanlist->lookback_time_b = 0;
                    scanlist->dropout_delay_time = 0;
                    scanlist->dwell_time = 0;
                    scanlist_by_name.insert(name, scanlist);
                    record(QStringLiteral("ScanList"), QStringLiteral("add"), name,
                           QStringLiteral("%1 channels").arg(members.size()));
                }else{
                    record(QStringLiteral("ScanList"), QStringLiteral("update"), name,
                           QStringLiteral("%1 channels").arg(members.size()));
                }

                scanlist->channels = members;
                scanlist->channel_member_idxs.clear();
                for(Channel *ch : members){
                    scanlist->channel_member_idxs.append(static_cast<uint16_t>(ch->id));
                    ch->scan_list_idx = static_cast<uint8_t>(scanlist->id);
                    ch->scanlist = scanlist;
                }
            }

            // A smaller re-import must not leave stale numbered lists behind.
            const QRegularExpression numbered(
                QStringLiteral("^%1 ([2-9][0-9]*)$")
                    .arg(QRegularExpression::escape(base_name)));
            for(ScanList *scanlist : Memory::scanlists){
                if(!scanlist || created_names.contains(scanlist->name)) continue;
                if(numbered.match(scanlist->name).hasMatch()){
                    scanlist->name.clear();
                    scanlist->channels.clear();
                    scanlist->channel_member_idxs.clear();
                }
            }

            Memory::linkScanListRef();
            Memory::linkChannelRef();
        }
        return true;
    }

    // -----------------------------------------------------------------------
    // Self test
    // -----------------------------------------------------------------------
    bool selfTest(QString *failure)
    {
        auto check = [failure](bool condition, const char *message){
            if(!condition && failure) *failure = QString::fromLatin1(message);
            return condition;
        };

        const QByteArray bm = R"({"1":"Local","2":"Cluster","9":"Local"})";
        const QVector<TalkgroupEntry> tgs = parseTalkgroupsJson(bm);
        if(!check(tgs.size() == 3, "BrandMeister JSON parsing")) return false;
        if(!check(tgs.first().dmr_id == 1 && tgs.first().name == QStringLiteral("Local"),
                  "BrandMeister entry fields")) return false;

        const QByteArray csv =
            "DMR ID,Name,Callsign,Call Type\n"
            "12345,Test TG,K1ABC,Group Call\n"
            "12346,Second TG,,Private Call\n";
        const QVector<TalkgroupEntry> from_csv = parseTalkgroupsCsv(csv);
        if(!check(from_csv.size() == 2, "talkgroup CSV parsing")) return false;
        if(!check(from_csv.first().call_type == 1 && from_csv.last().call_type == 0,
                  "talkgroup CSV call type")) return false;

        const QByteArray users =
            "RADIO_ID,CALLSIGN,FIRST_NAME,LAST_NAME,CITY,STATE,COUNTRY\n"
            "3228679,WYATT,Wyatt,Smith,Denver,Colorado,United States\n";
        const QVector<TalkgroupEntry> from_users = parseRadioIdUsers(users);
        if(!check(from_users.size() == 1 &&
                  from_users.first().name == QStringLiteral("WYATT Wyatt"),
                  "RadioID user parsing")) return false;

        const QByteArray rptrs =
            "{\"rptrs\":[{\"callsign\":\"W1ABC\",\"frequency\":\"440.58750\","
            "\"offset\":\"+5.000\",\"color_code\":2,\"city\":\"Boston\","
            "\"state\":\"MA\",\"ts_linked\":\"TS1\"}]}";
        const QVector<RepeaterEntry> repeaters = parseRepeatersJson(rptrs);
        if(!check(repeaters.size() == 1, "repeater JSON parsing")) return false;
        if(!check(qAbs(repeaters.first().tx_frequency - 445.5875) < 0.0001,
                  "repeater offset translation")) return false;

        const QByteArray repeater_csv =
            "Callsign,RX Frequency,TX Frequency,Color Code,CTCSS,City,State\n"
            "W2XYZ,447.00000,442.00000,1,100.0,Austin,TX\n";
        const QVector<RepeaterEntry> from_repeater_csv = parseRepeatersCsv(repeater_csv, true);
        if(!check(from_repeater_csv.size() == 1 &&
                  qAbs(from_repeater_csv.first().rx_frequency - 442.0) < 0.0001 &&
                  qAbs(from_repeater_csv.first().tx_frequency - 447.0) < 0.0001,
                  "repeater CSV perspective translation")) return false;

        Options options;
        options.rx_frequency = 440.0;
        options.slot_mode = 1;
        options.zone_name = QStringLiteral("Self Test TG");
        QVector<PlanItem> plan = buildPlan(from_csv, {}, options);
        if(!check(!plan.isEmpty(), "buildPlan")) return false;

        Memory::init();
        QVector<PlanItem> applied;
        QString apply_error;
        if(!apply(from_csv, from_repeater_csv, options, &applied, &apply_error)){
            if(failure) *failure = QStringLiteral("apply to memory: ") + apply_error;
            return false;
        }
        bool has_tg = false;
        for(Talkgroup *tg : Memory::talkgroups){
            if(tg && tg->dmr_id == 12345){ has_tg = true; break; }
        }
        if(!check(has_tg, "talkgroup created")) return false;
        int channels = 0;
        for(Channel *ch : Memory::channels){
            if(ch && ch->rx_frequency > 0 && ch->name.contains(QStringLiteral("Test TG"))) ++channels;
        }
        if(!check(channels == 1, "generated channel count")) return false;
        bool zone_ok = false;
        for(Zone *zone : Memory::zones){
            if(zone && zone->name == options.zone_name && !zone->channels.isEmpty()) zone_ok = true;
        }
        if(!check(zone_ok, "zone membership")) return false;

        // A second, identical import must not create duplicates.
        const int before_channels = channels;
        QVector<PlanItem> second;
        if(!check(apply(from_csv, {}, options, &second), "second apply")) return false;
        int after_channels = 0;
        for(Channel *ch : Memory::channels){
            if(ch && ch->rx_frequency > 0 && ch->name.contains(QStringLiteral("Test TG")))
                ++after_channels;
        }
        if(!check(after_channels == before_channels, "second import must update in place"))
            return false;
        return true;
    }

} // namespace CatalogImport
