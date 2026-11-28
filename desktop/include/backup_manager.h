#ifndef BACKUP_MANAGER_H
#define BACKUP_MANAGER_H

#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QDateTime>

#include "device.h"

namespace Backup {

    struct Result {
        bool ok = false;
        QString error;
        QString atdPath;
        QString sha256;
        QString model;
        QString version;
        QDateTime created;
        QStringList imagePaths;
    };

    // Read the radio and write a timestamped backup into `dir`.
    // Nothing is written to the radio. `options` controls which regions are
    // read; RADIO_DATA and DIGITAL_CONTACTS are always required for a usable
    // .atd backup. BOOT_IMAGE / BK1_IMAGE / BK2_IMAGE are saved as .bin files.
    Result createBackup(const QString &port,
                        const QString &dir,
                        DeviceRWType options =
                            DeviceRWType::RADIO_DATA |
                            DeviceRWType::DIGITAL_CONTACTS |
                            DeviceRWType::BOOT_IMAGE |
                            DeviceRWType::BK1_IMAGE |
                            DeviceRWType::BK2_IMAGE,
                        const QString &label = QString());

    // Save a backup from codeplug data that is already in memory. This is used
    // when Read From Radio has succeeded: the snapshot is taken before any
    // edits, so no second serial session is needed at write time.
    Result saveSnapshot(const QByteArray &atd,
                        const QString &dir,
                        const QString &label = QString());

    // Read the radio again and compare the written sections with `expected`.
    // Only sections included in `options` are checked.
    Result verifyReadback(const QString &port,
                          const QByteArray &expected,
                          DeviceRWType options = DeviceRWType::RADIO_DATA |
                                                 DeviceRWType::DIGITAL_CONTACTS);

    // Serialize the current in-memory codeplug to .atd XML.
    QByteArray serializeCurrentCodeplug();

    // Replace the global in-memory codeplug with the contents of `xml`.
    bool restoreCodeplug(const QByteArray &xml);

} // namespace Backup

#endif // BACKUP_MANAGER_H
