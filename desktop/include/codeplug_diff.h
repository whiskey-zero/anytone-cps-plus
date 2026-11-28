#ifndef CODEPLUG_DIFF_H
#define CODEPLUG_DIFF_H

#include <QString>
#include <QVector>

namespace CodeplugDiff {

    struct Change {
        enum class Kind { Added, Removed, Modified };

        Kind kind = Kind::Modified;
        QString path;
        QString field;
        QString before;
        QString after;
    };

    struct Result {
        QVector<Change> changes;
        QString error;

        bool ok() const { return error.isEmpty(); }
    };

    // Compare two .atd files field by field.
    Result diffFiles(const QString &oldPath, const QString &newPath);

    // Compare two .atd documents held in memory.
    Result diffXml(const QByteArray &oldXml, const QByteArray &newXml);

    // Human-readable, deterministic rendering of a result.
    QString format(const Result &result);

    // Built-in regression check; returns true on success.
    bool selfTest(QString *failure = nullptr);

} // namespace CodeplugDiff

#endif // CODEPLUG_DIFF_H
