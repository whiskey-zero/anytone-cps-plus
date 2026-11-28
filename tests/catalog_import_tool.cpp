// Headless talkgroup / repeater / contact import for .atd codeplugs.
//
//   catalog-import-tool --self-test
//   catalog-import-tool fetch <url> <outfile>
//   catalog-import-tool <base.atd> <out.atd> [options]
//
// Options:
//   --tg FILE [--tg-format auto|bm|csv|radioid]
//   --repeater FILE [--repeater-format auto|json|csv]
//   --contacts                 import RadioID user rows as digital contacts
//   --rx MHZ --tx MHZ          frequency for generated talkgroup channels
//   --template TEMPLATE        channel name template (default "{name} S{slot}")
//   --slots both|1|2           slot mapping
//   --cc 0..15                 color code for talkgroup channels
//   --zone NAME                generated zone name
//   --no-channels --no-zone
//   --no-update                skip already-existing talkgroups
//   --no-swap                  repeater CSV frequencies are already radio-centric
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cstdio>

#include "catalog_import.h"
#include "codeplug_validator.h"
#include "memory/anytone_memory.h"

using namespace Anytone;
using namespace CatalogImport;

namespace {
    bool readFile(const QString &path, QByteArray *out, QString *error)
    {
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){
            *error = QStringLiteral("cannot open %1: %2").arg(path, file.errorString());
            return false;
        }
        *out = file.readAll();
        return true;
    }

    bool writeFile(const QString &path, const QByteArray &data, QString *error)
    {
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            *error = QStringLiteral("cannot write %1: %2").arg(path, file.errorString());
            return false;
        }
        file.write(data);
        return true;
    }

    bool loadCodeplug(const QByteArray &xml, QString *error)
    {
        Memory::init();
        QXmlStreamReader reader(xml);
        Memory::loadData(reader);
        if(reader.hasError()){
            *error = reader.errorString();
            return false;
        }
        return true;
    }

    QByteArray saveCodeplug()
    {
        QByteArray out;
        QXmlStreamWriter writer(&out);
        writer.setAutoFormatting(false);
        Memory::saveData(writer);
        return out;
    }

    void printPlan(const QVector<PlanItem> &plan)
    {
        for(const PlanItem &entry : plan){
            std::fprintf(stderr, "  %-10s %-7s %-12s %s\n",
                         qPrintable(entry.type), qPrintable(entry.action),
                         qPrintable(entry.key), qPrintable(entry.detail));
        }
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if(argc < 2){
        std::fprintf(stderr,
            "usage: catalog-import-tool --self-test\n"
            "       catalog-import-tool fetch <url> <outfile>\n"
            "       catalog-import-tool <base.atd> <out.atd> [options]\n");
        return 2;
    }

    const QString first = QString::fromLocal8Bit(argv[1]);
    if(first == QStringLiteral("--self-test")){
        QString failure;
        if(!selfTest(&failure)){
            std::fprintf(stderr, "self-test: FAIL: %s\n", qPrintable(failure));
            return 1;
        }
        std::fprintf(stderr, "self-test: PASS\n");
        return 0;
    }

    if(first == QStringLiteral("fetch")){
        if(argc != 4){
            std::fprintf(stderr, "usage: catalog-import-tool fetch <url> <outfile>\n");
            return 2;
        }
        QByteArray data;
        QString error;
        if(!fetch(QUrl(QString::fromLocal8Bit(argv[2])), &data, &error)){
            std::fprintf(stderr, "fetch failed: %s\n", qPrintable(error));
            return 1;
        }
        if(!writeFile(QString::fromLocal8Bit(argv[3]), data, &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        std::fprintf(stderr, "OK: fetched %d bytes\n", int(data.size()));
        return 0;
    }

    if(argc < 3){
        std::fprintf(stderr, "usage: catalog-import-tool <base.atd> <out.atd> [options]\n");
        return 2;
    }

    QString tg_path;
    QString tg_format = QStringLiteral("auto");
    QString repeater_path;
    QString repeater_format = QStringLiteral("auto");
    Options options;

    for(int i = 3; i < argc; ++i){
        const QString arg = QString::fromLocal8Bit(argv[i]);
        auto next = [&]() -> QString {
            return i + 1 < argc ? QString::fromLocal8Bit(argv[++i]) : QString();
        };
        if(arg == QStringLiteral("--tg")) tg_path = next();
        else if(arg == QStringLiteral("--tg-format")) tg_format = next();
        else if(arg == QStringLiteral("--repeater")) repeater_path = next();
        else if(arg == QStringLiteral("--repeater-format")) repeater_format = next();
        else if(arg == QStringLiteral("--contacts")) options.import_contacts = true;
        else if(arg == QStringLiteral("--rx")) options.rx_frequency = next().toDouble();
        else if(arg == QStringLiteral("--tx")) options.tx_frequency = next().toDouble();
        else if(arg == QStringLiteral("--template")) options.channel_name_template = next();
        else if(arg == QStringLiteral("--cc")) options.color_code = next().toInt();
        else if(arg == QStringLiteral("--zone")) options.zone_name = next();
        else if(arg == QStringLiteral("--slots")){
            const QString value = next();
            options.slot_mode = value == QStringLiteral("1") ? 1 :
                                value == QStringLiteral("2") ? 2 : 0;
        }
        else if(arg == QStringLiteral("--no-channels")) options.create_channels = false;
        else if(arg == QStringLiteral("--no-zone")) options.create_zone = false;
        else if(arg == QStringLiteral("--no-update")) options.update_existing = false;
        else if(arg == QStringLiteral("--no-swap")) options.swap_repeater_tx_rx = false;
        else {
            std::fprintf(stderr, "unknown option: %s\n", qPrintable(arg));
            return 2;
        }
    }

    QString error;
    QByteArray base;
    if(!readFile(QString::fromLocal8Bit(argv[1]), &base, &error) ||
       !loadCodeplug(base, &error)){
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 1;
    }

    QVector<TalkgroupEntry> talkgroups;
    if(!tg_path.isEmpty()){
        QByteArray data;
        if(!readFile(tg_path, &data, &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        QString format = tg_format;
        if(format == QStringLiteral("auto")){
            const QString head = QString::fromUtf8(data.left(200));
            if(head.trimmed().startsWith('{')) format = QStringLiteral("bm");
            else if(head.contains(QStringLiteral("FIRST_NAME"), Qt::CaseInsensitive))
                format = QStringLiteral("radioid");
            else format = QStringLiteral("csv");
        }
        if(format == QStringLiteral("bm")) talkgroups = parseTalkgroupsJson(data, &error);
        else if(format == QStringLiteral("radioid"))
            talkgroups = parseRadioIdUsers(data, &error, options.max_entries);
        else talkgroups = parseTalkgroupsCsv(data, &error);
        if(!error.isEmpty()){
            std::fprintf(stderr, "talkgroup parse failed: %s\n", qPrintable(error));
            return 1;
        }
    }

    QVector<RepeaterEntry> repeaters;
    if(!repeater_path.isEmpty()){
        QByteArray data;
        if(!readFile(repeater_path, &data, &error)){
            std::fprintf(stderr, "%s\n", qPrintable(error));
            return 1;
        }
        QString format = repeater_format;
        if(format == QStringLiteral("auto"))
            format = QString::fromUtf8(data.left(200)).trimmed().startsWith('{')
                         ? QStringLiteral("json") : QStringLiteral("csv");
        if(format == QStringLiteral("json")) repeaters = parseRepeatersJson(data, &error);
        else repeaters = parseRepeatersCsv(data, options.swap_repeater_tx_rx, &error);
        if(!error.isEmpty()){
            std::fprintf(stderr, "repeater parse failed: %s\n", qPrintable(error));
            return 1;
        }
    }

    std::fprintf(stderr, "Parsed %d talkgroups, %d repeaters\n",
                 int(talkgroups.size()), int(repeaters.size()));
    printPlan(buildPlan(talkgroups, repeaters, options, &error));

    QVector<PlanItem> applied;
    if(!apply(talkgroups, repeaters, options, &applied, &error)){
        std::fprintf(stderr, "apply failed: %s\n", qPrintable(error));
        return 1;
    }
    const QByteArray result = saveCodeplug();
    const CodeplugValidation::Result validation = CodeplugValidation::validateXml(result);
    if(validation.hasErrors() || !validation.ok()){
        std::fprintf(stderr, "validation failed:\n%s\n",
                     qPrintable(CodeplugValidation::format(validation)));
        return 1;
    }
    if(!writeFile(QString::fromLocal8Bit(argv[2]), result, &error)){
        std::fprintf(stderr, "%s\n", qPrintable(error));
        return 1;
    }
    std::fprintf(stderr, "OK: wrote %s (%d bytes)\n", argv[2], int(result.size()));
    return 0;
}
