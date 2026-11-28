// Headless CSV export: load a .atd into Memory and write official-style CSVs.
//   csv-export-tool <codeplug.atd> <output-dir>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QXmlStreamReader>
#include <cstdio>

#include "codeplug_diff.h"
#include "csv.h"
#include "csv_export.h"
#include "memory/anytone_memory.h"

using namespace Anytone;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if(argc != 3 && argc != 4){
        std::fprintf(stderr,
            "usage: csv-export-tool <codeplug.atd> <output-dir> [--roundtrip]\n");
        return 2;
    }
    const bool roundtrip = argc == 4 &&
        QString::fromLocal8Bit(argv[3]) == QStringLiteral("--roundtrip");
    const QString path = QString::fromLocal8Bit(argv[1]);
    const QString dir = QString::fromLocal8Bit(argv[2]);

    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){
        std::fprintf(stderr, "cannot open %s: %s\n", argv[1], qPrintable(file.errorString()));
        return 1;
    }
    const QByteArray xml = file.readAll();
    file.close();

    Memory::init();
    QXmlStreamReader reader(xml);
    Memory::loadData(reader);
    if(reader.hasError()){
        std::fprintf(stderr, "XML load failed: %s\n", qPrintable(reader.errorString()));
        return 1;
    }

    QString error;
    if(!CsvExport::exportAll(dir, &error)){
        std::fprintf(stderr, "CSV export failed: %s\n", qPrintable(error));
        return 1;
    }
    std::fprintf(stderr, "OK: exported %d channels, %d zones, %d talkgroups to %s\n",
                 int(Memory::channels.size()), int(Memory::zones.size()),
                 int(Memory::talkgroups.size()), argv[2]);
    if(!roundtrip) return 0;

    // Re-import the generated files and compare the resulting model with the
    // original .atd. This proves the exported headers are accepted by the
    // existing CSV importer.
    Memory::init();
    CsvList importer;
    const QMap<CsvList::ListType, QString> files = CsvList::loadFile(
        QDir(dir).filePath(QStringLiteral("anytone-cps-plus.LST")));
    if(!importer.load(files)){
        std::fprintf(stderr, "CSV re-import failed\n");
        return 1;
    }
    QByteArray result;
    QXmlStreamWriter writer(&result);
    Memory::saveData(writer);

    const CodeplugDiff::Result diff = CodeplugDiff::diffXml(xml, result);
    if(!diff.ok()){
        std::fprintf(stderr, "diff failed: %s\n", qPrintable(diff.error));
        return 1;
    }
    std::fprintf(stderr, "CSV_ROUNDTRIP_CHANGES=%d\n", int(diff.changes.size()));
    if(diff.changes.size() > 0){
        QHash<QString, int> byField;
        for(const CodeplugDiff::Change &change : diff.changes){
            byField[change.field] += 1;
        }
        for(QHash<QString, int>::const_iterator it = byField.constBegin();
            it != byField.constEnd(); ++it){
            std::fprintf(stderr, "  %s: %d\n", qPrintable(it.key()), it.value());
        }
    }
    return 0;
}
