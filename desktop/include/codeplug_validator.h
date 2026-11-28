#ifndef CODEPLUG_VALIDATOR_H
#define CODEPLUG_VALIDATOR_H

#include <QByteArray>
#include <QString>
#include <QVector>

namespace CodeplugValidation {

    enum class Severity { Error, Warning, Info };

    struct Issue {
        Severity severity = Severity::Warning;
        QString code;
        QString message;
        QString path;
    };

    struct Result {
        QVector<Issue> issues;
        QString error;

        bool ok() const { return error.isEmpty(); }
        int errors() const;
        int warnings() const;
        bool hasErrors() const { return errors() > 0; }
    };

    Result validateFile(const QString &path);
    Result validateXml(const QByteArray &xml);
    QString format(const Result &result);

    bool selfTest(QString *failure = nullptr);

} // namespace CodeplugValidation

#endif // CODEPLUG_VALIDATOR_H
