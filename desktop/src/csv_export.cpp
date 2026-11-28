#include "csv_export.h"

#include "constants.h"
#include "memory/anytone_memory.h"
#include "memory/channel.h"
#include "memory/digital_contact.h"
#include "memory/radioid.h"
#include "memory/receive_group_call_list.h"
#include "memory/roaming_channel.h"
#include "memory/scanlist.h"
#include "memory/talkgroup.h"
#include "memory/zone.h"

#include <QDir>
#include <QFile>
#include <QTextStream>

namespace CsvExport {

    namespace {
        QString quoted(const QString &value)
        {
            QString escaped = value;
            escaped.replace('"', QStringLiteral("\"\""));
            return '"' + escaped + '"';
        }

        QString row(const QStringList &fields)
        {
            QStringList result;
            result.reserve(fields.size());
            for(const QString &field : fields) result.append(quoted(field));
            return result.join(',');
        }

        QString enumText(const QStringList &list, int index)
        {
            return Constants::safeAt(list, index);
        }

        QString offOn(int value)
        {
            return enumText(Constants::OFF_ON, value);
        }

        QString frequency(int value)
        {
            return QString::number(double(value) / 100000.0, 'f', 5);
        }

        QString numberOrOff(int value)
        {
            return value == 0 || value == 255 ? QStringLiteral("1")
                                              : QString::number(value + 1);
        }

        QString joinedFrequencies(const QVector<Anytone::Channel *> &channels, bool tx)
        {
            QStringList values;
            for(Anytone::Channel *channel : channels){
                if(!channel) continue;
                values.append(frequency(tx ? channel->getTxFrequency() : channel->rx_frequency));
            }
            return values.join('|');
        }

        QString joinedNames(const QVector<Anytone::Channel *> &channels)
        {
            QStringList values;
            for(Anytone::Channel *channel : channels){
                if(channel) values.append(channel->name);
            }
            return values.join('|');
        }

        QString toneText(int mode, int index)
        {
            if(mode == 1) return enumText(Constants::CTCSS_CODE, index);
            if(mode == 2) return enumText(Constants::DCS_CODE, index);
            return QStringLiteral("Off");
        }

        bool writeCsv(const QString &path, const QString &header, const QStringList &rows,
                      QString *error)
        {
            QFile file(path);
            if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                if(error) *error = QString("cannot write %1: %2").arg(path, file.errorString());
                return false;
            }
            QTextStream stream(&file);
            stream.setEncoding(QStringConverter::Utf8);
            stream << header << '\n';
            for(const QString &line : rows) stream << line << '\n';
            file.close();
            return true;
        }
    }

    bool exportAll(const QString &dir, QString *error)
    {
        QDir directory(dir);
        if(!directory.exists() && !directory.mkpath(QStringLiteral("."))){
            if(error) *error = QString("cannot create directory %1").arg(dir);
            return false;
        }

        // Channels -----------------------------------------------------------
        const QString channel_header =
            QStringLiteral("\"No.\",\"Channel Name\",\"Receive Frequency\",\"Transmit Frequency\","
            "\"Channel Type\",\"Transmit Power\",\"Band Width\",\"CTCSS/DCS Decode\","
            "\"CTCSS/DCS Encode\",\"Contact\",\"Contact Call Type\",\"Contact TG/DMR ID\","
            "\"Radio ID\",\"Busy Lock/TX Permit\",\"Squelch Mode\",\"Optional Signal\","
            "\"DTMF ID\",\"2Tone ID\",\"5Tone ID\",\"PTT ID\",\"RX Color Code\",\"Slot\","
            "\"Scan List\",\"Receive Group List\",\"PTT Prohibit\",\"Reverse\",\"Slot Suit\","
            "\"AES Digital Encryption\",\"Digital Encryption\",\"Call Confirmation\","
            "\"Talk Around(Simplex)\",\"Work Alone\",\"Custom CTCSS\",\"2TONE Decode\","
            "\"Ranging\",\"Through Mode\",\"APRS RX\",\"Analog APRS PTT Mode\","
            "\"Digital APRS PTT Mode\",\"APRS Report Type\",\"Digital APRS Report Channel\","
            "\"Correct Frequency[Hz]\",\"SMS Confirmation\",\"Exclude channel from roaming\","
            "\"DMR MODE\",\"DataACK Disable\",\"R5toneBot\",\"R5ToneEot\",\"Auto Scan\","
            "\"Ana Aprs Mute\",\"Send Talker Alias\",\"AnaAprsTxPath\",\"ARC4\",\"ex_emg_kind\",\"TxCC\"");
        QStringList channel_rows;
        for(int i = 0; i < Anytone::Memory::channels.size(); ++i){
            Anytone::Channel *ch = Anytone::Memory::channels.at(i);
            if(!ch || ch->rx_frequency == 0) continue;
            const Anytone::Talkgroup *contact = ch->contact;
            const QStringList fields = {
                QString::number(i + 1), ch->name, frequency(ch->rx_frequency),
                frequency(ch->getTxFrequency()),
                enumText(Constants::CHANNEL_TYPE, ch->channel_type),
                enumText(Constants::TX_POWER, ch->tx_power),
                enumText(Constants::BAND_WIDTH, ch->band_width),
                toneText(ch->ctcss_dcs_decode, ch->ctcss_decode_tone),
                toneText(ch->ctcss_dcs_encode, ch->ctcss_encode_tone),
                contact ? contact->name : QString(),
                contact ? enumText(Constants::CALL_TYPE, contact->call_type) : QString(),
                contact ? QString::number(contact->dmr_id) : QStringLiteral("0"),
                ch->radioid ? ch->radioid->name : QString(),
                enumText(Constants::BUSY_LOCK, ch->busy_lock),
                enumText(Constants::SQL_MODE, ch->squelch_mode),
                enumText(Constants::OPTIONAL_SIGNAL, ch->optional_signal),
                numberOrOff(ch->dtmf_id_idx), numberOrOff(ch->tone2_id_idx),
                numberOrOff(ch->tone5_id_idx),
                enumText(Constants::PTT_ID, ch->ptt_id),
                QString::number(ch->rx_color_code_idx), QString::number(ch->time_slot + 1),
                ch->scanlist ? ch->scanlist->name : QString(),
                ch->receive_group_list ? ch->receive_group_list->name : QString(),
                offOn(ch->ptt_prohibit), offOn(ch->reverse), offOn(ch->slot_suit),
                QStringLiteral("Normal Encryption"),
                ch->digital_encryption == 0 ? QStringLiteral("Off")
                    : enumText(Constants::ENCRYPTION_TYPE, ch->digital_encryption),
                offOn(ch->call_confirmation), offOn(ch->talkaround), offOn(ch->work_alone),
                ch->custom_ctcss > 0
                    ? QString::number(double(ch->custom_ctcss) / 10.0, 'f', 1)
                    : QStringLiteral("Off"),
                QStringLiteral("100"),
                offOn(ch->ranging), QStringLiteral("Off"), offOn(ch->aprs_rx),
                enumText(Constants::ANALOG_APRS_PTT_MODE, ch->analog_aprs_ptt_mode),
                enumText(Constants::ANALOG_APRS_PTT_MODE, ch->digital_aprs_ptt_mode),
                enumText(Constants::APRS_REPORT_TYPE, ch->aprs_report_type),
                QString::number(ch->digital_aprs_report_channel),
                QStringLiteral("0"), offOn(ch->sms_confirmation),
                offOn(ch->exclude_channel_roaming), QString::number(ch->dmr_mode),
                QStringLiteral("Off"),
                QString::number(ch->r5tone_bot), QString::number(ch->r5tone_eot),
                offOn(ch->auto_scan), offOn(ch->analog_aprs_mute),
                offOn(ch->send_talker_alias), QStringLiteral(""),
                QString::number(ch->arc4_encryption_key_idx), QStringLiteral("0"),
                QString::number(ch->tx_color_code_idx)
            };
            channel_rows.append(row(fields));
        }
        if(!writeCsv(directory.filePath(QStringLiteral("Channel.CSV")),
                     channel_header, channel_rows, error)) return false;

        // Zones --------------------------------------------------------------
        const QString zone_header =
            QStringLiteral("\"No.\",\"Zone Name\",\"Zone Channel Member\","
            "\"Zone Channel Member RX Frequency\",\"Zone Channel Member TX Frequency\","
            "\"A Channel\",\"A Channel RX Frequency\",\"A Channel TX Frequency\","
            "\"B Channel\",\"B Channel RX Frequency\",\"B Channel TX Frequency\",\"Zone Hide \"");
        QStringList zone_rows;
        for(int i = 0; i < Anytone::Memory::zones.size(); ++i){
            Anytone::Zone *zone = Anytone::Memory::zones.at(i);
            if(!zone || zone->name.isEmpty()) continue;
            const QStringList fields = {
                QString::number(i + 1), zone->name, joinedNames(zone->channels),
                joinedFrequencies(zone->channels, false),
                joinedFrequencies(zone->channels, true),
                zone->a_channel ? zone->a_channel->name : QString(),
                zone->a_channel ? frequency(zone->a_channel->rx_frequency) : QString(),
                zone->a_channel ? frequency(zone->a_channel->getTxFrequency()) : QString(),
                zone->b_channel ? zone->b_channel->name : QString(),
                zone->b_channel ? frequency(zone->b_channel->rx_frequency) : QString(),
                zone->b_channel ? frequency(zone->b_channel->getTxFrequency()) : QString(),
                QString::number(zone->hide ? 1 : 0)
            };
            zone_rows.append(row(fields));
        }
        if(!writeCsv(directory.filePath(QStringLiteral("Zone.CSV")),
                     zone_header, zone_rows, error)) return false;

        // Scan lists ---------------------------------------------------------
        const QString scan_header =
            QStringLiteral("\"No.\",\"Scan List Name\",\"Scan Channel Member\","
            "\"Scan Channel Member RX Frequency\",\"Scan Channel Member TX Frequency\","
            "\"Scan Mode\",\"Priority Channel Select\",\"Priority Channel 1\","
            "\"Priority Channel 1 RX Frequency\",\"Priority Channel 1 TX Frequency\","
            "\"Priority Channel 2\",\"Priority Channel 2 RX Frequency\","
            "\"Priority Channel 2 TX Frequency\",\"Revert Channel\",\"Look Back Time A[s]\","
            "\"Look Back Time B[s]\",\"Dropout Delay Time[s]\",\"Dwell Time[s]\"");
        QStringList scan_rows;
        for(int i = 0; i < Anytone::Memory::scanlists.size(); ++i){
            Anytone::ScanList *list = Anytone::Memory::scanlists.at(i);
            if(!list || list->name.isEmpty()) continue;
            const QStringList fields = {
                QString::number(i + 1), list->name, joinedNames(list->channels),
                joinedFrequencies(list->channels, false),
                joinedFrequencies(list->channels, true),
                QString::number(list->scan_mode),
                enumText(Constants::SCAN_LIST_PRIORITY_CHANNEL_SELECT,
                         list->priority_channel_select),
                QString::number(list->priority_channel_1), QString(), QString(),
                QString::number(list->priority_channel_2), QString(), QString(),
                QString::number(list->revert_channel),
                QString::number(list->lookback_time_a), QString::number(list->lookback_time_b),
                QString::number(list->dropout_delay_time), QString::number(list->dwell_time)
            };
            scan_rows.append(row(fields));
        }
        if(!writeCsv(directory.filePath(QStringLiteral("ScanList.CSV")),
                     scan_header, scan_rows, error)) return false;

        // Talk groups --------------------------------------------------------
        const QString tg_header =
            QStringLiteral("\"No.\",\"Radio ID\",\"Name\",\"Call Type\",\"Call Alert\"");
        QStringList tg_rows;
        for(int i = 0; i < Anytone::Memory::talkgroups.size(); ++i){
            Anytone::Talkgroup *tg = Anytone::Memory::talkgroups.at(i);
            if(!tg || tg->dmr_id == 0) continue;
            tg_rows.append(row({QString::number(i + 1), QString::number(tg->dmr_id),
                                tg->name, enumText(Constants::CALL_TYPE, tg->call_type),
                                enumText(Constants::CALL_ALERT, tg->call_alert)}));
        }
        if(!writeCsv(directory.filePath(QStringLiteral("TalkGroups.CSV")),
                     tg_header, tg_rows, error)) return false;

        // Digital contacts ---------------------------------------------------
        const QString contact_header =
            QStringLiteral("\"No.\",\"Radio ID\",\"Callsign\",\"Name\",\"City\",\"State\","
            "\"Country\",\"Remarks\",\"Call Type\",\"Call Alert\"");
        QStringList contact_rows;
        if(Anytone::Memory::digital_contacts.size() > 0){
            for(int i = 0; i < Anytone::Memory::digital_contacts.size(); ++i){
                Anytone::DigitalContact *contact = Anytone::Memory::digital_contacts.at(i);
                if(!contact || contact->radio_id == 0) continue;
                contact_rows.append(row({
                    QString::number(i + 1), QString::number(contact->radio_id),
                    contact->callsign, contact->name, contact->city, contact->state,
                    contact->country, contact->remarks,
                    enumText(Constants::CALL_TYPE, contact->call_type),
                    enumText(Constants::CALL_ALERT, contact->call_alert)}));
            }
        }
        if(!writeCsv(directory.filePath(QStringLiteral("DigitalContactList.CSV")),
                     contact_header, contact_rows, error)) return false;

        // Radio IDs ----------------------------------------------------------
        const QString radio_header = QStringLiteral("\"No.\",\"Radio ID\",\"Name\"");
        QStringList radio_rows;
        for(int i = 0; i < Anytone::Memory::radioids.size(); ++i){
            Anytone::RadioId *radio = Anytone::Memory::radioids.at(i);
            if(!radio || radio->name.isEmpty()) continue;
            radio_rows.append(row({QString::number(i + 1), QString::number(radio->id),
                                   radio->name}));
        }
        if(!writeCsv(directory.filePath(QStringLiteral("RadioIDList.CSV")),
                     radio_header, radio_rows, error)) return false;

        // Roaming channels ---------------------------------------------------
        const QString roaming_header =
            QStringLiteral("\"No.\",\"Receive Frequency\",\"Transmit Frequency\","
            "\"Color Code\",\"Slot\",\"Name\"");
        QStringList roaming_rows;
        for(int i = 0; i < Anytone::Memory::roaming_channels.size(); ++i){
            Anytone::RoamingChannel *channel = Anytone::Memory::roaming_channels.at(i);
            if(!channel || channel->rx_frequency == 0) continue;
            roaming_rows.append(row({
                QString::number(i + 1), frequency(channel->rx_frequency),
                frequency(channel->tx_frequency), QString::number(channel->color_code),
                QString::number(channel->slot + 1), channel->name}));
        }
        if(!writeCsv(directory.filePath(QStringLiteral("RoamingChannel.CSV")),
                     roaming_header, roaming_rows, error)) return false;

        // Index file ---------------------------------------------------------
        QFile list_file(directory.filePath(QStringLiteral("anytone-cps-plus.LST")));
        if(!list_file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            if(error) *error = QString("cannot write LST index: %1").arg(list_file.errorString());
            return false;
        }
        QTextStream list_stream(&list_file);
        list_stream.setEncoding(QStringConverter::Utf8);
        list_stream << "7\n";
        list_stream << "0,\"Channel.CSV\"\n";
        list_stream << "1,\"RadioIDList.CSV\"\n";
        list_stream << "2,\"Zone.CSV\"\n";
        list_stream << "3,\"ScanList.CSV\"\n";
        list_stream << "5,\"TalkGroups.CSV\"\n";
        list_stream << "15,\"DigitalContactList.CSV\"\n";
        list_stream << "17,\"RoamingChannel.CSV\"\n";
        list_file.close();
        return true;
    }

} // namespace CsvExport
