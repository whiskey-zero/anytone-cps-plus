#include "codeplug_diff.h"

#include <algorithm>

#include <QByteArray>
#include <QFile>
#include <QMap>
#include <QStringList>
#include <QXmlStreamAttribute>
#include <QXmlStreamAttributes>
#include <QXmlStreamReader>

namespace CodeplugDiff {
namespace {

    struct XmlNode {
        QString name;
        QMap<QString, QString> attributes;
        QString text;
        QVector<XmlNode> children;
    };

    XmlNode parseElement(QXmlStreamReader &xml)
    {
        XmlNode node;
        node.name = xml.name().toString();

        const QXmlStreamAttributes attributes = xml.attributes();
        for (qsizetype i = 0; i < attributes.size(); ++i) {
            const QXmlStreamAttribute &attribute = attributes.at(i);
            node.attributes.insert(attribute.name().toString(), attribute.value().toString());
        }

        while (!xml.atEnd() && !xml.hasError()) {
            const QXmlStreamReader::TokenType token = xml.readNext();
            if (token == QXmlStreamReader::StartElement) {
                node.children.append(parseElement(xml));
            } else if (token == QXmlStreamReader::Characters) {
                if (!xml.isWhitespace()) {
                    node.text += xml.text().toString();
                }
            } else if (token == QXmlStreamReader::EndElement) {
                break;
            }
        }

        node.text = node.text.trimmed();
        return node;
    }

    bool parseDocument(const QByteArray &data, XmlNode &root, QString *error)
    {
        QXmlStreamReader xml(data);
        while (!xml.atEnd() && !xml.hasError()) {
            if (xml.readNext() == QXmlStreamReader::StartElement) {
                root = parseElement(xml);
                if (!xml.hasError()) {
                    return true;
                }
                break;
            }
        }
        if (error) {
            *error = xml.errorString();
        }
        return false;
    }

    QString canonical(const XmlNode &node)
    {
        QStringList parts;
        parts << node.name;
        for (auto it = node.attributes.cbegin(); it != node.attributes.cend(); ++it) {
            parts << it.key() + QStringLiteral("=") + it.value();
        }
        if (!node.text.isEmpty()) {
            parts << QStringLiteral("text=") + node.text;
        }
        for (const XmlNode &child : node.children) {
            parts << canonical(child);
        }
        return parts.join(QStringLiteral("|"));
    }

    QString segment(const XmlNode &node)
    {
        QString identity;
        if (node.attributes.contains(QStringLiteral("id"))) {
            identity = node.attributes.value(QStringLiteral("id"));
        } else if (node.attributes.contains(QStringLiteral("name"))) {
            identity = node.attributes.value(QStringLiteral("name"));
        }
        if (identity.isEmpty()) {
            return node.name;
        }
        return node.name + QStringLiteral("[") + identity + QStringLiteral("]");
    }

    QString childKey(const XmlNode &node, qsizetype ordinal)
    {
        static const QStringList identityNames {
            QStringLiteral("id"), QStringLiteral("index"), QStringLiteral("name")
        };
        for (const QString &name : identityNames) {
            if (node.attributes.contains(name)) {
                return node.name + QStringLiteral(":") + node.attributes.value(name);
            }
        }
        return node.name + QStringLiteral("#") + QString::number(ordinal);
    }

    void appendChange(QVector<Change> &out, Change::Kind kind, const QString &path,
                      const QString &field, const QString &before, const QString &after)
    {
        Change change;
        change.kind = kind;
        change.path = path;
        change.field = field;
        change.before = before;
        change.after = after;
        out.append(change);
    }

    void diffNodes(const XmlNode &oldNode, const XmlNode &newNode, const QString &parentPath,
                   QVector<Change> &out)
    {
        if (oldNode.name != newNode.name) {
            appendChange(out, Change::Kind::Modified, parentPath, QStringLiteral("element"),
                         oldNode.name, newNode.name);
            return;
        }

        const QString path = parentPath.isEmpty()
            ? segment(oldNode)
            : parentPath + QStringLiteral("/") + segment(oldNode);

        for (auto it = oldNode.attributes.cbegin(); it != oldNode.attributes.cend(); ++it) {
            if (!newNode.attributes.contains(it.key())) {
                appendChange(out, Change::Kind::Removed, path, it.key(), it.value(), QString());
            } else if (newNode.attributes.value(it.key()) != it.value()) {
                appendChange(out, Change::Kind::Modified, path, it.key(), it.value(),
                             newNode.attributes.value(it.key()));
            }
        }
        for (auto it = newNode.attributes.cbegin(); it != newNode.attributes.cend(); ++it) {
            if (!oldNode.attributes.contains(it.key())) {
                appendChange(out, Change::Kind::Added, path, it.key(), QString(), it.value());
            }
        }

        if (oldNode.text != newNode.text) {
            appendChange(out, Change::Kind::Modified, path, QStringLiteral("text"),
                         oldNode.text, newNode.text);
        }

        QMap<QString, QVector<XmlNode>> oldChildren;
        QMap<QString, QVector<XmlNode>> newChildren;
        for (qsizetype i = 0; i < oldNode.children.size(); ++i) {
            oldChildren[childKey(oldNode.children.at(i), i)].append(oldNode.children.at(i));
        }
        for (qsizetype i = 0; i < newNode.children.size(); ++i) {
            newChildren[childKey(newNode.children.at(i), i)].append(newNode.children.at(i));
        }

        QStringList sortedKeys = oldChildren.keys();
        sortedKeys.append(newChildren.keys());
        sortedKeys.removeDuplicates();
        std::sort(sortedKeys.begin(), sortedKeys.end());
        for (const QString &key : sortedKeys) {
            const QVector<XmlNode> &oldList = oldChildren.value(key);
            const QVector<XmlNode> &newList = newChildren.value(key);
            const qsizetype common = qMin(oldList.size(), newList.size());

            for (qsizetype i = 0; i < common; ++i) {
                diffNodes(oldList.at(i), newList.at(i), path, out);
            }
            for (qsizetype i = common; i < oldList.size(); ++i) {
                appendChange(out, Change::Kind::Removed,
                             path + QStringLiteral("/") + segment(oldList.at(i)),
                             QString(), canonical(oldList.at(i)), QString());
            }
            for (qsizetype i = common; i < newList.size(); ++i) {
                appendChange(out, Change::Kind::Added,
                             path + QStringLiteral("/") + segment(newList.at(i)),
                             QString(), QString(), canonical(newList.at(i)));
            }
        }
    }

} // namespace

    Result diffFiles(const QString &oldPath, const QString &newPath)
    {
        Result result;

        QFile oldFile(oldPath);
        if (!oldFile.open(QIODevice::ReadOnly)) {
            result.error = QStringLiteral("cannot open '%1': %2")
                .arg(oldPath, oldFile.errorString());
            return result;
        }
        const QByteArray oldXml = oldFile.readAll();

        QFile newFile(newPath);
        if (!newFile.open(QIODevice::ReadOnly)) {
            result.error = QStringLiteral("cannot open '%1': %2")
                .arg(newPath, newFile.errorString());
            return result;
        }

        return diffXml(oldXml, newFile.readAll());
    }

    Result diffXml(const QByteArray &oldXml, const QByteArray &newXml)
    {
        Result result;

        XmlNode oldRoot;
        QString error;
        if (!parseDocument(oldXml, oldRoot, &error)) {
            result.error = QStringLiteral("old codeplug: %1").arg(error);
            return result;
        }

        XmlNode newRoot;
        if (!parseDocument(newXml, newRoot, &error)) {
            result.error = QStringLiteral("new codeplug: %1").arg(error);
            return result;
        }

        diffNodes(oldRoot, newRoot, QString(), result.changes);
        return result;
    }

    QString format(const Result &result)
    {
        if (!result.ok()) {
            return QStringLiteral("error: %1").arg(result.error);
        }
        if (result.changes.isEmpty()) {
            return QStringLiteral("no differences");
        }

        QStringList lines;
        lines << QStringLiteral("%1 difference(s)")
            .arg(static_cast<int>(result.changes.size()));
        for (const Change &change : result.changes) {
            switch (change.kind) {
            case Change::Kind::Added:
                lines << QStringLiteral("+ %1  %2").arg(change.path, change.after);
                break;
            case Change::Kind::Removed:
                lines << QStringLiteral("- %1  %2").arg(change.path, change.before);
                break;
            case Change::Kind::Modified:
                lines << QStringLiteral("~ %1.%2: %3 -> %4")
                    .arg(change.path, change.field, change.before, change.after);
                break;
            }
        }
        return lines.join(QStringLiteral("\n"));
    }

    bool selfTest(QString *failure)
    {
        const QByteArray oldXml =
            "<Codeplug>"
            "<ChannelList>"
            "<Channel id=\"1\" name=\"A\" rx_frequency=\"145.5\"/>"
            "<Channel id=\"2\" name=\"B\" rx_frequency=\"146.0\"/>"
            "</ChannelList>"
            "<MasterID radio_id=\"123\"/>"
            "</Codeplug>";

        const QByteArray newXml =
            "<Codeplug>"
            "<ChannelList>"
            "<Channel id=\"1\" name=\"A\" rx_frequency=\"145.625\"/>"
            "<Channel id=\"3\" name=\"C\" rx_frequency=\"147.0\"/>"
            "</ChannelList>"
            "<MasterID radio_id=\"456\"/>"
            "</Codeplug>";

        const Result result = diffXml(oldXml, newXml);
        auto fail = [failure](const QString &message) {
            if (failure) {
                *failure = message;
            }
            return false;
        };

        if (!result.ok()) {
            return fail(QStringLiteral("diff failed: ") + result.error);
        }
        if (result.changes.size() != 4) {
            return fail(QStringLiteral("expected 4 changes, got %1:\n%2")
                .arg(static_cast<int>(result.changes.size())).arg(format(result)));
        }

        int modified = 0;
        int added = 0;
        int removed = 0;
        bool frequencyFound = false;
        bool radioIdFound = false;
        for (const Change &change : result.changes) {
            switch (change.kind) {
            case Change::Kind::Modified:
                ++modified;
                if (change.field == QStringLiteral("rx_frequency")
                    && change.before == QStringLiteral("145.5")
                    && change.after == QStringLiteral("145.625")) {
                    frequencyFound = true;
                }
                if (change.field == QStringLiteral("radio_id")
                    && change.before == QStringLiteral("123")
                    && change.after == QStringLiteral("456")) {
                    radioIdFound = true;
                }
                break;
            case Change::Kind::Added:
                ++added;
                break;
            case Change::Kind::Removed:
                ++removed;
                break;
            }
        }

        if (modified != 2 || added != 1 || removed != 1) {
            return fail(QStringLiteral("unexpected change kinds:\n") + format(result));
        }
        if (!frequencyFound || !radioIdFound) {
            return fail(QStringLiteral("expected field changes missing:\n") + format(result));
        }
        return true;
    }

} // namespace CodeplugDiff
