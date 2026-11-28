#include "contact_download.h"

#include "backup_manager.h"
#include "catalog_import.h"
#include "codeplug_validator.h"
#include "memory/anytone_memory.h"
#include "memory/digital_contact.h"
#include "user_settings.h"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QLocale>
#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

namespace ContactDownload {

    namespace {

        struct WaitCursor {
            WaitCursor() { QApplication::setOverrideCursor(Qt::WaitCursor); }
            ~WaitCursor() { QApplication::restoreOverrideCursor(); }
        };

        QString cachePath()
        {
            return UserSettings::getUserDirectory() +
                   QStringLiteral("radioid_users.csv");
        }

        // Optional, hand-maintained list of DMR IDs or callsigns (one per line).
        // Lines starting with '#' are comments. This lets the user name people
        // they talk to before those IDs exist in the codeplug.
        QString idListPath()
        {
            return UserSettings::getUserDirectory() +
                   QStringLiteral("contact_ids.txt");
        }

        struct Wanted {
            QSet<int> ids;
            QSet<QString> callsigns;
            bool empty() const { return ids.isEmpty() && callsigns.isEmpty(); }
        };

        Wanted readWanted(const QSet<int> &existing_ids)
        {
            Wanted wanted;
            wanted.ids = existing_ids;
            QFile file(idListPath());
            if(!file.open(QIODevice::ReadOnly | QIODevice::Text)){
                // Leave a template so the user knows where to list people.
                QFile create(idListPath());
                if(create.open(QIODevice::WriteOnly | QIODevice::Append)){
                    create.write("# DMR IDs or callsigns to refresh, one per line.\n");
                    create.close();
                }
                return wanted;
            }
            const QStringList lines = QString::fromUtf8(file.readAll())
                                          .split(QRegularExpression(QStringLiteral("[\r\n]+")));
            for(const QString &line : lines){
                const QString value = line.section(QChar('#'), 0, 0).trimmed();
                if(value.isEmpty()) continue;
                bool ok = false;
                const int id = value.toInt(&ok);
                if(ok && id > 0) wanted.ids.insert(id);
                else wanted.callsigns.insert(value.toLower());
            }
            return wanted;
        }

        QSet<int> existingRadioIds()
        {
            QSet<int> ids;
            for(const Anytone::DigitalContact *contact : Anytone::Memory::digital_contacts){
                if(contact && contact->radio_id != 0)
                    ids.insert(static_cast<int>(contact->radio_id));
            }
            return ids;
        }

        int contactCount()
        {
            int count = 0;
            for(const Anytone::DigitalContact *contact : Anytone::Memory::digital_contacts){
                if(contact && contact->radio_id != 0) ++count;
            }
            return count;
        }

    } // namespace

    Result update()
    {
        Result result;
        WaitCursor wait;

        QByteArray data;
        if(!CatalogImport::fetch(QUrl(UserSettings::catalog_import.users_url),
                                 &data, &result.error)){
            if(result.error.isEmpty())
                result.error = QObject::tr("Could not download the contact list.");
            return result;
        }

        QString parse_error;
        const QVector<CatalogImport::TalkgroupEntry> entries =
            CatalogImport::parseRadioIdUsers(data, &parse_error);
        if(entries.isEmpty() || !parse_error.isEmpty()){
            result.error = parse_error.isEmpty()
                ? QObject::tr("No contacts were found in the downloaded file.")
                : parse_error;
            return result;
        }

        const QSet<int> known_ids = existingRadioIds();
        const Wanted wanted = readWanted(known_ids);
        if(wanted.empty()){
            result.error = QObject::tr(
                "There are no digital contacts to refresh. Add the DMR IDs you talk to in the "
                "Digital Contact List, or put them in %1 (one ID or callsign per line).")
                               .arg(idListPath());
            return result;
        }

        QVector<CatalogImport::TalkgroupEntry> selected;
        for(const CatalogImport::TalkgroupEntry &entry : entries){
            if(wanted.ids.contains(entry.dmr_id) ||
               wanted.callsigns.contains(entry.callsign.toLower())){
                selected.append(entry);
            }
        }
        result.ignored = entries.size() - selected.size();
        if(selected.isEmpty()){
            result.error = QObject::tr(
                "None of your DMR IDs matched the RadioID database (%1 names checked). "
                "Check %2 for typos.")
                               .arg(entries.size())
                               .arg(idListPath());
            return result;
        }

        for(const CatalogImport::TalkgroupEntry &entry : selected){
            if(known_ids.contains(entry.dmr_id)) ++result.updated;
            else ++result.added;
        }

        const QByteArray snapshot = Backup::serializeCurrentCodeplug();
        if(snapshot.isEmpty()){
            result.error = QObject::tr("Could not snapshot the current codeplug.");
            return result;
        }

        CatalogImport::Options options;
        options.import_contacts = true;
        options.update_existing = true;
        options.create_channels = false;
        options.create_zone = false;

        if(!CatalogImport::apply(selected, {}, options, nullptr, &result.error)){
            Backup::restoreCodeplug(snapshot);
            if(result.error.isEmpty())
                result.error = QObject::tr("Could not import the digital contacts.");
            return result;
        }

        const CodeplugValidation::Result validation =
            CodeplugValidation::validateXml(Backup::serializeCurrentCodeplug());
        if(validation.hasErrors() || !validation.ok()){
            Backup::restoreCodeplug(snapshot);
            result.error = QObject::tr(
                "The contact update introduced validation errors and was rolled back.\n\n%1")
                               .arg(CodeplugValidation::format(validation));
            return result;
        }

        // Keep the downloaded file so the advanced import dialog can reuse it,
        // but never prompt for a location: a failed cache write is not fatal.
        QFile cache(cachePath());
        if(cache.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            cache.write(data);
            cache.close();
            UserSettings::catalog_import.users_path = cachePath();
        }
        UserSettings::catalog_import.import_contacts = true;
        UserSettings::catalog_import.contacts_last_updated =
            QDateTime::currentDateTime().toString(Qt::ISODate);
        UserSettings::save();

        result.total = contactCount();
        result.summary = QObject::tr(
            "Refreshed %1 contact names (%2 added, %3 updated). "
            "%4 other RadioID users were ignored. %5 contacts in the codeplug.")
                             .arg(result.added + result.updated)
                             .arg(result.added)
                             .arg(result.updated)
                             .arg(result.ignored)
                             .arg(result.total);
        result.ok = true;
        return result;
    }

    QString lastUpdated()
    {
        const QString stamp = UserSettings::catalog_import.contacts_last_updated;
        if(stamp.isEmpty()) return QObject::tr("never");
        const QDateTime when = QDateTime::fromString(stamp, Qt::ISODate);
        return when.isValid() ? QLocale::system().toString(when, QLocale::ShortFormat)
                              : stamp;
    }

} // namespace ContactDownload
