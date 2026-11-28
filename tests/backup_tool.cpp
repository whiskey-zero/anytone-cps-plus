// Read-only backup and post-write read-back verification CLI.
//
//   backup-tool backup COM10 fixtures/baseline [label]
//   backup-tool verify COM10 path/to/backup.atd
//
// `backup` only reads from the radio; `verify` also only reads.
#include <QCoreApplication>
#include <QFile>
#include <cstdio>

#include "backup_manager.h"

static void printResult(const Backup::Result &r)
{
    if(!r.ok){
        std::fprintf(stderr, "FAILED: %s\n", qPrintable(r.error));
        return;
    }
    std::fprintf(stderr, "OK: %s %s\n", qPrintable(r.model), qPrintable(r.version));
    if(!r.atdPath.isEmpty()) std::fprintf(stderr, "atd: %s\n", qPrintable(r.atdPath));
    std::fprintf(stderr, "sha256: %s\n", qPrintable(r.sha256));
    for(const QString &path : r.imagePaths){
        std::fprintf(stderr, "image: %s\n", qPrintable(path));
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if(argc >= 3 && QString::fromLocal8Bit(argv[1]) == QString("roundtrip")){
        QFile file(QString::fromLocal8Bit(argv[2]));
        if(!file.open(QIODevice::ReadOnly)){
            std::fprintf(stderr, "FAILED: cannot open %s\n", argv[2]);
            return 1;
        }
        const QByteArray original = file.readAll();
        file.close();
        if(!Backup::restoreCodeplug(original)){
            std::fprintf(stderr, "FAILED: cannot load codeplug\n");
            return 1;
        }
        const QByteArray restored = Backup::serializeCurrentCodeplug();
        if(restored != original){
            std::fprintf(stderr, "FAILED: roundtrip changed bytes (%d -> %d)\n",
                         original.size(), restored.size());
            if(argc > 3){
                QFile out(QString::fromLocal8Bit(argv[3]));
                if(out.open(QIODevice::WriteOnly | QIODevice::Truncate)){
                    out.write(restored);
                    out.close();
                }
            }
            return 1;
        }
        std::fprintf(stderr, "OK: roundtrip identical (%d bytes)\n", original.size());
        return 0;
    }

    if(argc < 4){
        std::fprintf(stderr,
                     "usage: backup-tool backup <port> <dir> [label]\n"
                     "       backup-tool verify <port> <backup.atd>\n"
                     "       backup-tool snapshot <backup.atd> <dir> [label]\n"
                     "       backup-tool roundtrip <backup.atd>\n");
        return 2;
    }

    const QString command = QString::fromLocal8Bit(argv[1]);
    const QString port = QString::fromLocal8Bit(argv[2]);

    if(command == QString("snapshot")){
        // Write a backup from an existing .atd without touching the radio.
        QFile file(port);
        if(!file.open(QIODevice::ReadOnly)){
            std::fprintf(stderr, "FAILED: cannot open %s\n", argv[2]);
            return 1;
        }
        const QByteArray original = file.readAll();
        file.close();
        const QString dir = QString::fromLocal8Bit(argv[3]);
        const QString label = argc > 4 ? QString::fromLocal8Bit(argv[4]) : QString();
        const Backup::Result r = Backup::saveSnapshot(original, dir, label);
        printResult(r);
        return r.ok ? 0 : 1;
    }

    if(command == QString("backup")){
        const QString label = argc > 4 ? QString::fromLocal8Bit(argv[4]) : QString();
        const Backup::Result r = Backup::createBackup(port, QString::fromLocal8Bit(argv[3]),
                                                      DeviceRWType::RADIO_DATA |
                                                          DeviceRWType::DIGITAL_CONTACTS |
                                                          DeviceRWType::BOOT_IMAGE |
                                                          DeviceRWType::BK1_IMAGE |
                                                          DeviceRWType::BK2_IMAGE,
                                                      label);
        printResult(r);
        return r.ok ? 0 : 1;
    }

    if(command == QString("verify")){
        QFile file(QString::fromLocal8Bit(argv[3]));
        if(!file.open(QIODevice::ReadOnly)){
            std::fprintf(stderr, "FAILED: cannot open %s\n", argv[3]);
            return 1;
        }
        const QByteArray expected = file.readAll();
        file.close();
        const Backup::Result r = Backup::verifyReadback(port, expected);
        printResult(r);
        return r.ok ? 0 : 1;
    }

    std::fprintf(stderr, "FAILED: unknown command %s\n", argv[1]);
    return 2;
}
