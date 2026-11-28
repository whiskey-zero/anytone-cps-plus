#include "codeplug_json.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace CodeplugJson {

    namespace {
        struct Section {
            const char *listElement;
            const char *itemElement;
            const char *jsonKey;
        };
        const Section sections[] = {
            {"ChannelList", "Channel", "channels"},
            {"ZoneList", "Zone", "zones"},
            {"TalkgroupList", "Talkgroup", "talkgroups"},
            {"ScanlistList", "ScanList", "scanlists"},
            {"RoamingChannelList", "RoamingChannel", "roaming_channels"},
        };

        const Section *sectionForList(const QString &name)
        {
            for(const Section &section : sections){
                if(name == QString::fromLatin1(section.listElement)) return &section;
            }
            return nullptr;
        }

        QJsonValue attributeValue(const QString &text)
        {
            static const QRegularExpression integer(QStringLiteral("^-?[0-9]+$"));
            if(integer.match(text).hasMatch()){
                bool ok = false;
                const qlonglong value = text.toLongLong(&ok);
                if(ok) return QJsonValue(value);
            }
            return QJsonValue(text);
        }

        QJsonObject objectFromAttributes(const QXmlStreamAttributes &attrs)
        {
            QJsonObject object;
            for(const QXmlStreamAttribute &attr : attrs){
                object.insert(attr.name().toString(), attributeValue(attr.value().toString()));
            }
            return object;
        }

        void writeItem(QXmlStreamWriter &writer, const QJsonObject &item)
        {
            writer.writeStartElement(item.value(QStringLiteral("__element")).toString());
            for(QJsonObject::const_iterator it = item.constBegin(); it != item.constEnd(); ++it){
                if(it.key() == QStringLiteral("__element")) continue;
                writer.writeAttribute(it.key(), it.value().toVariant().toString());
            }
            writer.writeEndElement();
        }

        QByteArray serializeSection(const QJsonArray &items, const QString &itemName)
        {
            QByteArray out;
            QXmlStreamWriter writer(&out);
            for(const QJsonValue &value : items){
                QJsonObject item = value.toObject();
                item.insert(QStringLiteral("__element"), itemName);
                writeItem(writer, item);
            }
            return out;
        }
    }

    QJsonObject exportXml(const QByteArray &xml, QString *error)
    {
        QJsonObject result;
        result.insert(QStringLiteral("schema"), QStringLiteral("anytone-cps-plus/1"));
        result.insert(QStringLiteral("model"), QStringLiteral("ID878UV2"));
        result.insert(QStringLiteral("firmware"), QStringLiteral("V101"));
        for(const Section &section : sections){
            result.insert(QString::fromLatin1(section.jsonKey), QJsonArray());
        }

        QXmlStreamReader reader(xml);
        while(!reader.atEnd() && !reader.hasError()){
            if(reader.readNext() != QXmlStreamReader::StartElement) continue;
            const Section *section = nullptr;
            for(const Section &candidate : sections){
                if(reader.name().toString() == QString::fromLatin1(candidate.itemElement)){
                    section = &candidate;
                    break;
                }
            }
            if(!section) continue;
            const QString key = QString::fromLatin1(section->jsonKey);
            QJsonArray array = result.value(key).toArray();
            array.append(objectFromAttributes(reader.attributes()));
            result.insert(key, array);
        }
        if(reader.hasError()){
            if(error) *error = reader.errorString();
            return QJsonObject();
        }
        return result;
    }

    QByteArray importXml(const QByteArray &baseXml, const QJsonObject &data, QString *error)
    {
        if(!data.contains(QStringLiteral("schema"))){
            if(error) *error = QStringLiteral("missing JSON schema marker");
            return QByteArray();
        }
        for(const Section &section : sections){
            if(data.contains(QString::fromLatin1(section.jsonKey)) &&
               !data.value(QString::fromLatin1(section.jsonKey)).isArray()){
                if(error) *error = QString("JSON key '%1' must be an array")
                                       .arg(QString::fromLatin1(section.jsonKey));
                return QByteArray();
            }
        }

        QXmlStreamReader reader(baseXml);
        QByteArray output;
        QXmlStreamWriter writer(&output);
        writer.setAutoFormatting(false);

        while(!reader.atEnd() && !reader.hasError()){
            const QXmlStreamReader::TokenType token = reader.readNext();
            if(token == QXmlStreamReader::StartElement){
                writer.writeStartElement(reader.name().toString());
                for(const QXmlStreamAttribute &attr : reader.attributes()){
                    writer.writeAttribute(attr.name().toString(), attr.value().toString());
                }

                if(const Section *section = sectionForList(reader.name().toString())){
                    const QString key = QString::fromLatin1(section->jsonKey);
                    const QJsonArray incoming = data.value(key).toArray();

                    QHash<int, QJsonObject> incomingById;
                    for(const QJsonValue &value : incoming){
                        const QJsonObject object = value.toObject();
                        incomingById.insert(object.value(QStringLiteral("id")).toInt(), object);
                    }

                    QVector<QJsonObject> existing;
                    int depth = 1;
                    while(depth > 0 && !reader.atEnd() && !reader.hasError()){
                        reader.readNext();
                        if(reader.isStartElement()){
                            if(depth == 1 && reader.name().toString() == QString::fromLatin1(section->itemElement)){
                                existing.append(objectFromAttributes(reader.attributes()));
                            }
                            ++depth;
                        }else if(reader.isEndElement()){
                            --depth;
                        }
                    }

                    QSet<int> written;
                    for(const QJsonObject &item : existing){
                        const int id = item.value(QStringLiteral("id")).toInt();
                        QJsonObject chosen = item;
                        if(incomingById.contains(id)){
                            chosen = incomingById.value(id);
                            written.insert(id);
                        }
                        chosen.insert(QStringLiteral("__element"),
                                      QString::fromLatin1(section->itemElement));
                        writeItem(writer, chosen);
                    }
                    for(QHash<int, QJsonObject>::const_iterator it = incomingById.constBegin();
                        it != incomingById.constEnd(); ++it){
                        if(written.contains(it.key())) continue;
                        QJsonObject item = it.value();
                        item.insert(QStringLiteral("__element"),
                                    QString::fromLatin1(section->itemElement));
                        writeItem(writer, item);
                    }
                    writer.writeEndElement();
                }
            }else if(token == QXmlStreamReader::EndElement){
                writer.writeEndElement();
            }else if(token == QXmlStreamReader::Characters){
                writer.writeCharacters(reader.text().toString());
            }else if(token == QXmlStreamReader::Comment){
                writer.writeComment(reader.text().toString());
            }
        }
        if(reader.hasError()){
            if(error) *error = reader.errorString();
            return QByteArray();
        }
        return output;
    }

    QByteArray serialize(const QJsonObject &data)
    {
        return QJsonDocument(data).toJson(QJsonDocument::Indented);
    }

    bool parse(const QByteArray &json, QJsonObject *data, QString *error)
    {
        QJsonParseError parse_error;
        const QJsonDocument document = QJsonDocument::fromJson(json, &parse_error);
        if(parse_error.error != QJsonParseError::NoError || !document.isObject()){
            if(error) *error = parse_error.errorString();
            return false;
        }
        if(data) *data = document.object();
        return true;
    }

    bool selfTest(QString *failure)
    {
        const QByteArray base =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<Codeplug>\n"
            "  <ChannelList>\n"
            "    <Channel id=\"0\" name=\"A\" rx_frequency=\"14652000\"/>\n"
            "    <Channel id=\"1\" name=\"B\" rx_frequency=\"44600000\"/>\n"
            "  </ChannelList>\n"
            "  <ZoneList>\n"
            "    <Zone id=\"0\" name=\"Z1\" channel_list=\"0|1\"/>\n"
            "  </ZoneList>\n"
            "  <Unrelated value=\"keep\"/>\n"
            "</Codeplug>\n";

        QString error;
        const QJsonObject exported = exportXml(base, &error);
        if(exported.isEmpty()){
            if(failure) *failure = QStringLiteral("export failed: ") + error;
            return false;
        }
        if(exported.value(QStringLiteral("channels")).toArray().size() != 2 ||
           exported.value(QStringLiteral("zones")).toArray().size() != 1){
            if(failure) *failure = QStringLiteral("unexpected export counts");
            return false;
        }

        QJsonObject changed = exported;
        QJsonArray channels = changed.value(QStringLiteral("channels")).toArray();
        QJsonObject channel = channels.at(0).toObject();
        channel.insert(QStringLiteral("name"), QStringLiteral("A renamed"));
        channels.replace(0, channel);
        QJsonObject added;
        added.insert(QStringLiteral("id"), 2);
        added.insert(QStringLiteral("name"), QStringLiteral("C"));
        channels.append(added);
        changed.insert(QStringLiteral("channels"), channels);

        const QByteArray imported = importXml(base, changed, &error);
        if(imported.isEmpty()){
            if(failure) *failure = QStringLiteral("import failed: ") + error;
            return false;
        }
        if(!imported.contains("A renamed") || !imported.contains("<Channel id=\"2\"") ||
           !imported.contains("Unrelated value=\"keep\"") ||
           !imported.contains("<Channel id=\"1\"")){
            if(failure) *failure = QStringLiteral("import did not merge as expected");
            return false;
        }

        const QJsonObject reexported = exportXml(imported, &error);
        QJsonArray result_channels = reexported.value(QStringLiteral("channels")).toArray();
        if(result_channels.size() != 3 ||
           result_channels.at(0).toObject().value(QStringLiteral("name")).toString() != QStringLiteral("A renamed")){
            if(failure) *failure = QStringLiteral("re-export mismatch");
            return false;
        }

        QJsonObject parsed;
        if(!parse(serialize(changed), &parsed, &error) || parsed != changed){
            if(failure) *failure = QStringLiteral("JSON parse round-trip failed");
            return false;
        }
        return true;
    }

} // namespace CodeplugJson
