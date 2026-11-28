#include "backup_manager.h"
#include "codeplug_diff.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QDebug>

namespace Backup {

    QByteArray serializeCurrentCodeplug()
    {
        QByteArray out;
        QBuffer buffer(&out);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter writer(&buffer);
        writer.setAutoFormatting(true);
        Anytone::Memory::saveData(writer);
        buffer.close();
        return out;
    }

    bool restoreCodeplug(const QByteArray &xml)
    {
        Anytone::Memory::radio_model = Anytone::RadioModel::D878UVII_FW400;
        Anytone::Memory::init();
        QXmlStreamReader reader(xml);
        Anytone::Memory::loadData(reader);
        return !reader.hasError();
    }

    static bool writeFile(const QString &path, const QByteArray &data, QString *error)
    {
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            if(error) *error = QString("cannot write %1: %2").arg(path, file.errorString());
            return false;
        }
        if(file.write(data) != data.size()){
            if(error) *error = QString("short write to %1").arg(path);
            file.close();
            return false;
        }
        file.close();
        return true;
    }

    static bool connectWithRetry(SerialDevice &device, const QString &port)
    {
        // The radio reboots when END is sent, so a port that was just used by
        // another session can take a moment to come back.
        for(int attempt = 0; attempt < 5; ++attempt){
            if(device.connect(port)) return true;
            QThread::msleep(700);
        }
        return false;
    }

    static bool isSupported(const std::vector<QString> &info)
    {
        return info.size() >= 2 &&
               info[0] == QString("ID878UV2") &&
               info[1] == QString("V101");
    }

    struct SessionData {
        QString model;
        QString version;
        QByteArray boot;
        QByteArray bk1;
        QByteArray bk2;
    };

    static bool readRadioSession(SerialDevice &device, const QString &port,
                                 DeviceRWType options, SessionData *data,
                                 QString *error)
    {
        // SerialWorker::runSerial() repeats the whole PROGRAM/read session when
        // a read fails; opening the port once is not enough. The radio can
        // answer the identify command and then stop answering 16-byte reads if
        // the previous session left it in an awkward state. A mandatory backup
        // must use the same retry strategy as the normal GUI read.
        for(int session = 0; session < 5; ++session){
            if(!connectWithRetry(device, port)){
                if(error) *error = QString("cannot open %1").arg(port);
                continue;
            }

            const auto info = device.readDeviceInfo();
            if(!isSupported(info)){
                if(error) *error = QString("unsupported radio: %1 %2 (expected ID878UV/V101)")
                                       .arg(info.size() > 0 ? info[0] : QString("<none>"),
                                            info.size() > 1 ? info[1] : QString("<none>"));
                device.endProgMode();
                return false;
            }

            device.read_write_options = DeviceRWType::RADIO_DATA |
                                        DeviceRWType::DIGITAL_CONTACTS;
            Anytone::Memory::radio_model = Anytone::RadioModel::D878UVII_FW400;
            device.readRadioData();

            bool ok = device.is_alive;
            if(ok && (options & DeviceRWType::BOOT_IMAGE) != DeviceRWType::NONE){
                device.readBootImage();
                ok = device.is_alive && !device.image_data.isEmpty();
                if(ok && data) data->boot = device.image_data;
            }
            if(ok && (options & DeviceRWType::BK1_IMAGE) != DeviceRWType::NONE){
                device.readBk1Image();
                ok = device.is_alive && !device.image_data.isEmpty();
                if(ok && data) data->bk1 = device.image_data;
            }
            if(ok && (options & DeviceRWType::BK2_IMAGE) != DeviceRWType::NONE){
                device.readBk2Image();
                ok = device.is_alive && !device.image_data.isEmpty();
                if(ok && data) data->bk2 = device.image_data;
            }

            if(ok){
                if(data){
                    data->model = info[0];
                    data->version = info[1];
                }
                return true;
            }

            if(error) *error = "radio stopped responding while reading codeplug after "
                               "5 attempts; re-seat the cable and retry";
            // Best effort: leave programming mode before the next attempt so
            // the radio is not stuck on the PC READ/PC WRITE screen.
            device.endProgMode();
            QThread::msleep(1000);
        }
        return false;
    }

    Result createBackup(const QString &port,
                        const QString &dir,
                        DeviceRWType options,
                        const QString &label)
    {
        Result result;
        result.created = QDateTime::currentDateTimeUtc();

        SerialDevice device;
        SessionData session;
        if(!readRadioSession(device, port, options, &session, &result.error)){
            return result;
        }
        result.model = session.model;
        result.version = session.version;
        device.endProgMode();

        const QByteArray atd = serializeCurrentCodeplug();
        if(atd.isEmpty()){
            result.error = "codeplug serialization produced no data";
            return result;
        }
        result.sha256 = QString::fromLatin1(
            QCryptographicHash::hash(atd, QCryptographicHash::Sha256).toHex());

        QDir directory(dir);
        if(!directory.mkpath(".")){
            result.error = QString("cannot create backup directory %1").arg(dir);
            return result;
        }

        const QString stamp = result.created.toString("yyyyMMdd-HHmmssZ");
        const QString prefix = QString("backup-%1%2").arg(stamp,
                                       label.isEmpty() ? QString() : QString("-") + label);
        result.atdPath = directory.filePath(prefix + ".atd");
        if(!writeFile(result.atdPath, atd, &result.error)) return result;
        if(!writeFile(directory.filePath(prefix + ".sha256"),
                      result.sha256.toLatin1() + "\n", &result.error)) return result;

        auto saveImage = [&](const QByteArray &image, const char *name) {
            if(image.isEmpty()) return true;
            const QString path = directory.filePath(prefix + "-" + name + ".bin");
            if(!writeFile(path, image, &result.error)) return false;
            result.imagePaths.append(path);
            return true;
        };
        if(!saveImage(session.boot, "boot") ||
           !saveImage(session.bk1, "bk1") ||
           !saveImage(session.bk2, "bk2")) return result;

        result.ok = true;
        return result;
    }

    Result saveSnapshot(const QByteArray &atd,
                        const QString &dir,
                        const QString &label)
    {
        Result result;
        result.created = QDateTime::currentDateTimeUtc();
        if(atd.isEmpty()){
            result.error = "codeplug serialization produced no data";
            return result;
        }

        result.sha256 = QString::fromLatin1(
            QCryptographicHash::hash(atd, QCryptographicHash::Sha256).toHex());

        QDir directory(dir);
        if(!directory.mkpath(".")){
            result.error = QString("cannot create backup directory %1").arg(dir);
            return result;
        }

        const QString stamp = result.created.toString("yyyyMMdd-HHmmssZ");
        const QString prefix = QString("backup-%1%2").arg(stamp,
                                       label.isEmpty() ? QString() : QString("-") + label);
        result.atdPath = directory.filePath(prefix + ".atd");
        if(!writeFile(result.atdPath, atd, &result.error)) return result;
        if(!writeFile(directory.filePath(prefix + ".sha256"),
                      result.sha256.toLatin1() + "\n", &result.error)) return result;

        result.ok = true;
        return result;
    }

    Result verifyReadback(const QString &port,
                          const QByteArray &expected,
                          DeviceRWType options)
    {
        Result result;
        result.created = QDateTime::currentDateTimeUtc();
        result.sha256 = QString::fromLatin1(
            QCryptographicHash::hash(expected, QCryptographicHash::Sha256).toHex());

        SerialDevice device;
        SessionData session;
        // Only read what was actually written. Reading contacts when they were
        // not part of the write can take a very long time and makes some cables
        // appear to hang after the write has already succeeded.
        DeviceRWType readOptions = DeviceRWType::RADIO_DATA;
        if((options & DeviceRWType::DIGITAL_CONTACTS) != DeviceRWType::NONE){
            readOptions |= DeviceRWType::DIGITAL_CONTACTS;
        }
        if(!readRadioSession(device, port, readOptions, &session, &result.error)){
            return result;
        }
        result.model = session.model;
        result.version = session.version;
        device.endProgMode();

        const QByteArray actual = serializeCurrentCodeplug();
        if(actual == expected){
            result.ok = true;
            return result;
        }

        // Compare only the sections covered by the write options. A write that
        // deliberately excludes contacts must not fail because the radio still
        // has different contacts from the in-memory codeplug.
        const CodeplugDiff::Result diff = CodeplugDiff::diffXml(expected, actual);
        if(!diff.ok()){
            result.error = diff.error;
            return result;
        }
        auto isContactPath = [](const QString &path){
            return path.startsWith(QString("Codeplug/DigitalContactList/"));
        };
        QVector<CodeplugDiff::Change> relevant;
        for(const CodeplugDiff::Change &change : diff.changes){
            const bool contact = isContactPath(change.path);
            const bool wanted = contact
                ? (options & DeviceRWType::DIGITAL_CONTACTS) != DeviceRWType::NONE
                : (options & DeviceRWType::RADIO_DATA) != DeviceRWType::NONE;
            if(wanted) relevant.append(change);
        }
        if(relevant.isEmpty()){
            result.ok = true;
            return result;
        }
        CodeplugDiff::Result filtered;
        filtered.changes = relevant;
        result.error = CodeplugDiff::format(filtered);
        return result;
    }

} // namespace Backup
