#include "codeplug_validator.h"

#include <QFile>
#include <QHash>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QXmlStreamReader>

namespace CodeplugValidation {

    namespace {
        struct Entry {
            QString element;
            QMap<QString, QString> attributes;
            int index = 0;
            QString path() const {
                return QString("Codeplug/%1List/%2[%3]").arg(element, element).arg(index);
            }
        };

        int attrInt(const Entry &entry, const QString &name, int fallback = 0)
        {
            if(!entry.attributes.contains(name)) return fallback;
            bool ok = false;
            const int value = entry.attributes.value(name).toInt(&ok);
            return ok ? value : fallback;
        }

        QString attrString(const Entry &entry, const QString &name)
        {
            return entry.attributes.value(name);
        }

        bool isPlaceholder(int value)
        {
            return value == 65535 || value == 255 || value < 0;
        }

        QVector<int> parseIntList(const QString &text)
        {
            QVector<int> values;
            if(text.isEmpty()) return values;
            const QStringList parts = text.split('|', Qt::KeepEmptyParts);
            for(const QString &part : parts){
                bool ok = false;
                const int value = part.trimmed().toInt(&ok);
                if(ok) values.append(value);
            }
            return values;
        }

        QString severityText(Severity severity)
        {
            switch(severity){
                case Severity::Error: return QString("ERROR");
                case Severity::Warning: return QString("WARN");
                case Severity::Info: return QString("INFO");
            }
            return QString("INFO");
        }

        void addIssue(Result &result, Severity severity, const QString &code,
                      const QString &message, const QString &path)
        {
            result.issues.append({severity, code, message, path});
        }
    }

    int Result::errors() const
    {
        int count = 0;
        for(const Issue &issue : issues) if(issue.severity == Severity::Error) ++count;
        return count;
    }

    int Result::warnings() const
    {
        int count = 0;
        for(const Issue &issue : issues) if(issue.severity == Severity::Warning) ++count;
        return count;
    }

    Result validateXml(const QByteArray &xml)
    {
        Result result;
        QXmlStreamReader reader(xml);
        QHash<QString, int> counters;
        QVector<Entry> channels;
        QVector<Entry> zones;
        QVector<Entry> scanlists;
        QVector<Entry> talkgroups;
        QVector<Entry> roaming;

        while(!reader.atEnd() && !reader.hasError()){
            if(reader.readNext() != QXmlStreamReader::StartElement) continue;
            const QString name = reader.name().toString();
            if(name != QString("Channel") && name != QString("Zone") &&
               name != QString("ScanList") && name != QString("Talkgroup") &&
               name != QString("RoamingChannel")){
                continue;
            }
            Entry entry;
            entry.element = name;
            const QXmlStreamAttributes attrs = reader.attributes();
            for(const QXmlStreamAttribute &attr : attrs){
                entry.attributes.insert(attr.name().toString(), attr.value().toString());
            }
            entry.index = counters.value(name, 0);
            counters.insert(name, entry.index + 1);
            if(name == QString("Channel")) channels.append(entry);
            else if(name == QString("Zone")) zones.append(entry);
            else if(name == QString("ScanList")) scanlists.append(entry);
            else if(name == QString("Talkgroup")) talkgroups.append(entry);
            else roaming.append(entry);
        }
        if(reader.hasError()){
            result.error = reader.errorString();
            return result;
        }

        // Channels
        QMap<QString, int> channelNames;
        QSet<int> channelIds;
        for(const Entry &channel : channels){
            const int id = attrInt(channel, "id", -1);
            const QString name = attrString(channel, "name");
            if(id < 0){
                addIssue(result, Severity::Error, "CHANNEL_NO_ID",
                         "Channel has no valid id", channel.path());
            }else if(channelIds.contains(id)){
                addIssue(result, Severity::Error, "CHANNEL_DUPLICATE_ID",
                         QString("Duplicate channel id %1").arg(id), channel.path());
            }else{
                channelIds.insert(id);
            }
            if(name.trimmed().isEmpty()){
                addIssue(result, Severity::Error, "CHANNEL_EMPTY_NAME",
                         "Channel name is empty", channel.path());
            }else{
                const QString key = name.trimmed().toLower();
                if(channelNames.contains(key)){
                    addIssue(result, Severity::Info, "CHANNEL_DUPLICATE_NAME",
                             QString("Duplicate channel name '%1' (first at id %2)")
                                 .arg(name).arg(channelNames.value(key)), channel.path());
                }else{
                    channelNames.insert(key, id);
                }
            }
            const int rx = attrInt(channel, "rx_frequency", 0);
            const bool vhf = rx >= 13600000 && rx <= 17400000;
            const bool uhf = rx >= 40000000 && rx <= 47000000;
            if(rx > 0 && !vhf && !uhf){
                addIssue(result, Severity::Error, "CHANNEL_FREQUENCY_RANGE",
                         QString("RX frequency %1 is outside 136-174 / 400-470 MHz")
                             .arg(rx), channel.path());
            }
            // offset_direction: 0 = simplex (offset ignored), 1 = plus, 2 = minus.
            const int offset = attrInt(channel, "offset", 0);
            const int direction = attrInt(channel, "offset_direction", 0);
            const int tx = direction == 1 ? rx + offset
                         : direction == 2 ? rx - offset : rx;
            if(tx <= 0 || tx < 13600000 || tx > 47000000){
                addIssue(result, Severity::Error, "CHANNEL_OFFSET_RANGE",
                         QString("Calculated TX frequency %1 is outside 136-470 MHz")
                             .arg(tx), channel.path());
            }
            if(attrInt(channel, "channel_type") == 1){
                const int contact = attrInt(channel, "contact_idx", -1);
                if(contact < 0 || contact >= talkgroups.size()){
                    addIssue(result, Severity::Error, "CHANNEL_TALKGROUP_REF",
                             QString("Digital channel references missing talkgroup %1")
                                 .arg(contact), channel.path());
                }
                const int slot = attrInt(channel, "time_slot");
                // The UI stores the combo-box index: 0 = slot 1, 1 = slot 2.
                if(slot < 0 || slot > 2){
                    addIssue(result, Severity::Warning, "CHANNEL_TIMESLOT",
                             QString("DMR timeslot %1 is not 1 or 2").arg(slot),
                             channel.path());
                }
            }
        }

        // Zones and scan lists reference channel indices.
        auto validateChannelList = [&](const Entry &entry, const QString &field){
            for(int index : parseIntList(attrString(entry, field))){
                if(isPlaceholder(index)) continue;
                if(index < 0 || index >= channels.size()){
                    addIssue(result, Severity::Error, "DANGLING_CHANNEL_REF",
                             QString("%1 references missing channel %2")
                                 .arg(field).arg(index), entry.path());
                }
            }
        };
        QSet<QString> zoneNames;
        for(const Entry &zone : zones){
            const QString key = attrString(zone, "name").trimmed().toLower();
            if(key.isEmpty()){
                addIssue(result, Severity::Error, "ZONE_EMPTY_NAME",
                         "Zone name is empty", zone.path());
            }else if(zoneNames.contains(key)){
                addIssue(result, Severity::Info, "ZONE_DUPLICATE_NAME",
                         QString("Duplicate zone name '%1'").arg(attrString(zone, "name")),
                         zone.path());
            }else{
                zoneNames.insert(key);
            }
            validateChannelList(zone, "channel_list");
        }
        for(const Entry &scanlist : scanlists){
            if(attrString(scanlist, "name").trimmed().isEmpty()){
                addIssue(result, Severity::Warning, "SCANLIST_EMPTY_NAME",
                         "Scan list name is empty", scanlist.path());
            }
            validateChannelList(scanlist, "channel_list");
        }

        // Talk groups
        QMap<int, int> dmrIds;
        QSet<QString> talkgroupNames;
        for(const Entry &tg : talkgroups){
            const QString name = attrString(tg, "name");
            if(name.trimmed().isEmpty()){
                addIssue(result, Severity::Error, "TALKGROUP_EMPTY_NAME",
                         "Talkgroup name is empty", tg.path());
            }else if(talkgroupNames.contains(name.trimmed().toLower())){
                addIssue(result, Severity::Info, "TALKGROUP_DUPLICATE_NAME",
                         QString("Duplicate talkgroup name '%1'").arg(name), tg.path());
            }else{
                talkgroupNames.insert(name.trimmed().toLower());
            }
            const int dmrId = attrInt(tg, "dmr_id", -1);
            if(dmrId < 1 || dmrId > 16777215){
                addIssue(result, Severity::Error, "TALKGROUP_INVALID_ID",
                         QString("Talkgroup DMR id %1 is out of range").arg(dmrId), tg.path());
            }else if(dmrIds.contains(dmrId)){
                // Repeated DMR ids are common: e.g. a long name plus a short
                // "LCL" alias for the same talkgroup. Report, do not block.
                addIssue(result, Severity::Info, "TALKGROUP_DUPLICATE_ID",
                         QString("Duplicate talkgroup DMR id %1").arg(dmrId), tg.path());
            }else{
                dmrIds.insert(dmrId, attrInt(tg, "id", -1));
            }
        }

        // Roaming channels
        for(const Entry &roam : roaming){
            const int rx = attrInt(roam, "rx_frequency", 0);
            const int tx = attrInt(roam, "tx_frequency", 0);
            if((rx > 0 && (rx < 13600000 || rx > 47000000)) ||
               (tx > 0 && (tx < 13600000 || tx > 47000000))){
                addIssue(result, Severity::Warning, "ROAMING_FREQUENCY_RANGE",
                         "Roaming channel frequency is outside the supported bands",
                         roam.path());
            }
        }

        // Capacity limits (conservative, intended to catch accidental expansion).
        struct Limit { const char *code; int count; int max; const char *label; };
        const Limit limits[] = {
            {"CAPACITY_CHANNELS", static_cast<int>(channels.size()), 4000, "channels"},
            {"CAPACITY_ZONES", static_cast<int>(zones.size()), 250, "zones"},
            {"CAPACITY_SCANLISTS", static_cast<int>(scanlists.size()), 64, "scan lists"},
            {"CAPACITY_TALKGROUPS", static_cast<int>(talkgroups.size()), 10000, "talkgroups"},
        };
        for(const Limit &limit : limits){
            if(limit.count > limit.max){
                addIssue(result, Severity::Error, QString::fromLatin1(limit.code),
                         QString("%1 %2 exceeds limit %3")
                             .arg(limit.count).arg(QString::fromLatin1(limit.label))
                             .arg(limit.max),
                         QString("Codeplug/%1").arg(QString::fromLatin1(limit.label)));
            }
        }

        return result;
    }

    Result validateFile(const QString &path)
    {
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){
            Result result;
            result.error = QString("cannot open %1: %2").arg(path, file.errorString());
            return result;
        }
        const QByteArray xml = file.readAll();
        file.close();
        return validateXml(xml);
    }

    QString format(const Result &result)
    {
        if(!result.ok()) return QString("validation error: %1").arg(result.error);
        if(result.issues.isEmpty()) return QString("no issues (%1 errors, 0 warnings)")
                                         .arg(result.errors());
        QStringList lines;
        lines << QString("%1 error(s), %2 warning(s)")
                     .arg(result.errors()).arg(result.warnings());
        for(const Issue &issue : result.issues){
            lines << QString("[%1] %2 %3 — %4")
                         .arg(severityText(issue.severity), issue.code, issue.path,
                              issue.message);
        }
        return lines.join('\n');
    }

    bool selfTest(QString *failure)
    {
        const QByteArray xml =
            "<?xml version=\"1.0\"?><Codeplug>"
            "<ChannelList>"
            "<Channel id=\"0\" name=\"Dup\" rx_frequency=\"14652000\" offset=\"14652000\" channel_type=\"0\"/>"
            "<Channel id=\"0\" name=\"dup\" rx_frequency=\"99999999\" offset=\"99999999\" channel_type=\"1\" contact_idx=\"99\" time_slot=\"7\"/>"
            "</ChannelList>"
            "<ZoneList><Zone id=\"0\" name=\"Z1\" channel_list=\"0|77\"/></ZoneList>"
            "<ScanlistList><ScanList id=\"0\" name=\"S1\" channel_list=\"88\"/></ScanlistList>"
            "<TalkgroupList>"
            "<Talkgroup id=\"0\" name=\"TG\" dmr_id=\"1\"/>"
            "<Talkgroup id=\"1\" name=\"TG\" dmr_id=\"1\"/>"
            "</TalkgroupList>"
            "</Codeplug>";
        const Result result = validateXml(xml);
        auto has = [&](const QString &code){
            for(const Issue &issue : result.issues) if(issue.code == code) return true;
            return false;
        };
        const QStringList required = {
            QString("CHANNEL_DUPLICATE_ID"), QString("CHANNEL_DUPLICATE_NAME"),
            QString("CHANNEL_FREQUENCY_RANGE"), QString("CHANNEL_TALKGROUP_REF"),
            QString("CHANNEL_TIMESLOT"), QString("DANGLING_CHANNEL_REF"),
            QString("TALKGROUP_DUPLICATE_NAME"), QString("TALKGROUP_DUPLICATE_ID")
        };
        for(const QString &code : required){
            if(!has(code)){
                if(failure) *failure = QString("self-test missing issue: %1").arg(code);
                return false;
            }
        }
        if(result.errors() < 5){
            if(failure) *failure = QString("self-test expected >=5 errors, got %1")
                                       .arg(result.errors());
            return false;
        }
        const Result clean = validateXml("<?xml version=\"1.0\"?><Codeplug/>");
        if(!clean.ok() || !clean.issues.isEmpty()){
            if(failure) *failure = QString("self-test empty codeplug was not clean");
            return false;
        }
        return true;
    }

} // namespace CodeplugValidation
