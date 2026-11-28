#ifndef CODEPLUG_JSON_H
#define CODEPLUG_JSON_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace CodeplugJson {

    // JSON document keys: schema, model, firmware, channels, zones,
    // talkgroups, scanlists, roaming_channels. Each array element is an
    // object whose keys are the .atd attribute names and whose values are
    // numbers when the attribute is an integer, strings otherwise.
    QJsonObject exportXml(const QByteArray &xml, QString *error = nullptr);

    // Replace the supported sections in `baseXml` with the entries in `data`.
    // Sections not present in `data` are left untouched. Items are matched by
    // their `id` attribute: existing ids are updated, new ids are appended.
    QByteArray importXml(const QByteArray &baseXml,
                         const QJsonObject &data,
                         QString *error = nullptr);

    QByteArray serialize(const QJsonObject &data);
    bool parse(const QByteArray &json, QJsonObject *data, QString *error = nullptr);

    bool selfTest(QString *failure = nullptr);

} // namespace CodeplugJson

#endif // CODEPLUG_JSON_H
