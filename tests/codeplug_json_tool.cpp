// Headless JSON interchange for .atd codeplugs.
//   json-tool --self-test
//   json-tool export <codeplug.atd> <out.json>
//   json-tool import <base.atd> <in.json> <out.atd>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <cstdio>

#include "codeplug_json.h"

namespace {
    bool readFile(const QString &path, QByteArray *out, QString *error)
    {
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){
            *error = QString("cannot open %1: %2").arg(path, file.errorString());
            return false;
        }
        *out = file.readAll();
        return true;
    }

    bool writeFile(const QString &path, const QByteArray &data, QString *error)
    {
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            *error = QString("cannot write %1: %2").arg(path, file.errorString());
            return false;
        }
        file.write(data);
        return true;
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if(argc < 2){
        std::fprintf(stderr,
            "usage: json-tool --self-test\n"
            "       json-tool export <codeplug.atd> <out.json>\n"
            "       json-tool import <base.atd> <in.json> <out.atd>\n");
        return 2;
    }
    const QString command = QString::fromLocal8Bit(argv[1]);
    QString error;

    if(command == QStringLiteral("--self-test")){
        if(!CodeplugJson::selfTest(&error)){
            std::fprintf(stderr, "self-test: FAIL: %s\n", qPrintable(error));
            return 1;
        }
        std::fprintf(stderr, "self-test: PASS\n");
        return 0;
    }

    if(command == QStringLiteral("export") && argc == 4){
        QByteArray xml;
        if(!readFile(QString::fromLocal8Bit(argv[2]), &xml, &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        const QJsonObject data = CodeplugJson::exportXml(xml, &error);
        if(data.isEmpty()){
            std::fprintf(stderr, "export failed: %s\n", qPrintable(error));
            return 1;
        }
        if(!writeFile(QString::fromLocal8Bit(argv[3]), CodeplugJson::serialize(data), &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        const int channels = data.value(QStringLiteral("channels")).toArray().size();
        const int zones = data.value(QStringLiteral("zones")).toArray().size();
        const int talkgroups = data.value(QStringLiteral("talkgroups")).toArray().size();
        std::fprintf(stderr, "OK: %d channels, %d zones, %d talkgroups\n",
                     channels, zones, talkgroups);
        return 0;
    }

    if(command == QStringLiteral("import") && argc == 5){
        QByteArray base;
        QByteArray json;
        if(!readFile(QString::fromLocal8Bit(argv[2]), &base, &error) ||
           !readFile(QString::fromLocal8Bit(argv[3]), &json, &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        QJsonObject data;
        if(!CodeplugJson::parse(json, &data, &error)){
            std::fprintf(stderr, "JSON parse failed: %s\n", qPrintable(error));
            return 1;
        }
        const QByteArray result = CodeplugJson::importXml(base, data, &error);
        if(result.isEmpty()){
            std::fprintf(stderr, "import failed: %s\n", qPrintable(error));
            return 1;
        }
        if(!writeFile(QString::fromLocal8Bit(argv[4]), result, &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        std::fprintf(stderr, "OK: wrote %s (%d bytes)\n", argv[4], int(result.size()));
        return 0;
    }

    std::fprintf(stderr, "unknown command or wrong argument count\n");
    return 2;
}
