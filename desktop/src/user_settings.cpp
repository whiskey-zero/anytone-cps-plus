#include <QString>
#include <QDir>
#include <QFileInfo>
#include "user_settings.h"
#include "memory/anytone_memory.h"
#include "memory/channel.h"

QString UserSettings::comport = QString("");
QString UserSettings::virtual_file_name = QString("");
QString UserSettings::theme = "";
DeviceRWType UserSettings::read_write_options = DeviceRWType::RADIO_DATA;
bool UserSettings::verify_after_write = false;
int UserSettings::aprs_alt_type = 0;
QString UserSettings::last_save_file = "";
QString UserSettings::last_dir = "";
Anytone::RadioModel UserSettings::radio_model = Anytone::RadioModel::None;
BulkEditSettings UserSettings::bulk_edit;
CatalogImportSettings UserSettings::catalog_import;

QString UserSettings::getUserDirectory(){
    #ifdef _WIN32
    QString dir = "C:/Users/" + QString(getenv("USERNAME")) + "/anytone-cps/";
    #else
    QString dir = "/home/" + QString(getenv("USER")) + "/anytone-cps/";
    #endif

    QDir dirObj;

    if (!dirObj.mkpath(dir)) {
        qDebug() << "Failed to create directory:" << dir;
    }

    return dir;
}

QString UserSettings::dialogDir(){
    if(!last_dir.isEmpty() && QDir(last_dir).exists()) return last_dir;
    if(!last_save_file.isEmpty()){
        const QString dir = QFileInfo(last_save_file).absolutePath();
        if(QDir(dir).exists()) return dir;
    }
    #ifdef _WIN32
    return "C:/Users/" + QString(getenv("USERNAME")) + "/Documents";
    #else
    return "/home/" + QString(getenv("USER")) + "/Documents";
    #endif
}
QString UserSettings::codeplugDir(){
    if(!last_save_file.isEmpty()){
        const QString dir = QFileInfo(last_save_file).absolutePath();
        if(QDir(dir).exists()) return dir;
    }
    return dialogDir();
}
void UserSettings::rememberFile(const QString &filepath){
    if(filepath.isEmpty()) return;
    const QString dir = QFileInfo(filepath).absolutePath();
    if(dir.isEmpty() || dir == last_dir) return;
    last_dir = dir;
    save();
}

void UserSettings::load(){
    QSettings settings(getUserDirectory() + "/settings.ini", QSettings::IniFormat);
    UserSettings::comport = settings.value("serial/comport", "VIRTUAL").toString();
    UserSettings::virtual_file_name = settings.value("serial/virt_filename", "").toString();
    UserSettings::theme = settings.value("user/theme", "").toString();
    UserSettings::read_write_options = static_cast<DeviceRWType>(settings.value("user/rwoption", 1).toInt());
    UserSettings::verify_after_write = settings.value("user/verify_after_write", false).toBool();
    UserSettings::last_save_file = settings.value("user/save_file", "").toString();
    UserSettings::last_dir = settings.value("user/last_dir", "").toString();
    UserSettings::radio_model = static_cast<Anytone::RadioModel>(settings.value("user/radio_model", 0).toInt());

    BulkEditSettings &bulk = UserSettings::bulk_edit;
    bulk.object_type = settings.value("bulk_edit/object_type", bulk.object_type).toInt();
    bulk.operation = settings.value("bulk_edit/operation", bulk.operation).toInt();
    bulk.name_filter = settings.value("bulk_edit/name_filter", bulk.name_filter).toString();
    bulk.value = settings.value("bulk_edit/value", bulk.value).toString();
    bulk.replacement = settings.value("bulk_edit/replacement", bulk.replacement).toString();

    CatalogImportSettings &catalog = UserSettings::catalog_import;
    catalog.tg_path = settings.value("catalog_import/tg_path", catalog.tg_path).toString();
    catalog.tg_url = settings.value("catalog_import/tg_url", catalog.tg_url).toString();
    catalog.tg_format = settings.value("catalog_import/tg_format", catalog.tg_format).toString();
    catalog.users_path = settings.value("catalog_import/users_path", catalog.users_path).toString();
    catalog.users_url = settings.value("catalog_import/users_url", catalog.users_url).toString();
    catalog.contacts_last_updated = settings.value("catalog_import/contacts_last_updated",
                                                   catalog.contacts_last_updated).toString();
    catalog.import_contacts = settings.value("catalog_import/import_contacts",
                                            catalog.import_contacts).toBool();
    catalog.repeater_path = settings.value("catalog_import/repeater_path",
                                           catalog.repeater_path).toString();
    catalog.repeater_url = settings.value("catalog_import/repeater_url",
                                          catalog.repeater_url).toString();
    catalog.repeater_format = settings.value("catalog_import/repeater_format",
                                             catalog.repeater_format).toString();
    catalog.swap_repeater = settings.value("catalog_import/swap_repeater",
                                           catalog.swap_repeater).toBool();
    catalog.channel_name_template = settings.value("catalog_import/channel_name_template",
                                                   catalog.channel_name_template).toString();
    catalog.slot_mode = settings.value("catalog_import/slot_mode", catalog.slot_mode).toInt();
    catalog.color_code = settings.value("catalog_import/color_code", catalog.color_code).toString();
    catalog.rx_frequency = settings.value("catalog_import/rx_frequency", catalog.rx_frequency).toString();
    catalog.tx_frequency = settings.value("catalog_import/tx_frequency", catalog.tx_frequency).toString();
    catalog.zone_name = settings.value("catalog_import/zone_name", catalog.zone_name).toString();
    catalog.create_channels = settings.value("catalog_import/create_channels",
                                             catalog.create_channels).toBool();
    catalog.create_zone = settings.value("catalog_import/create_zone",
                                         catalog.create_zone).toBool();
    catalog.location_lat = settings.value("catalog_import/location_lat",
                                          catalog.location_lat).toDouble();
    catalog.location_lng = settings.value("catalog_import/location_lng",
                                          catalog.location_lng).toDouble();
    catalog.location_label = settings.value("catalog_import/location_label",
                                            catalog.location_label).toString();
    catalog.nearby_radius_miles = settings.value("catalog_import/nearby_radius_miles",
                                                 catalog.nearby_radius_miles).toInt();
    catalog.map_url = settings.value("catalog_import/map_url", catalog.map_url).toString();
    catalog.nearby_last_updated = settings.value("catalog_import/nearby_last_updated",
                                                 catalog.nearby_last_updated).toString();
}
void UserSettings::save(){
    QSettings settings(getUserDirectory() + "/settings.ini", QSettings::IniFormat);
    settings.setValue("serial/comport", UserSettings::comport);
    settings.setValue("serial/virt_filename", UserSettings::virtual_file_name);
    settings.setValue("user/theme", UserSettings::theme);
    settings.setValue("user/rwoption", static_cast<uint8_t>(UserSettings::read_write_options));
    settings.setValue("user/verify_after_write", UserSettings::verify_after_write);
    settings.setValue("user/save_file", UserSettings::last_save_file);
    settings.setValue("user/last_dir", UserSettings::last_dir);
    settings.setValue("user/radio_model", static_cast<uint8_t>(UserSettings::radio_model));

    const BulkEditSettings &bulk = UserSettings::bulk_edit;
    settings.setValue("bulk_edit/object_type", bulk.object_type);
    settings.setValue("bulk_edit/operation", bulk.operation);
    settings.setValue("bulk_edit/name_filter", bulk.name_filter);
    settings.setValue("bulk_edit/value", bulk.value);
    settings.setValue("bulk_edit/replacement", bulk.replacement);

    const CatalogImportSettings &catalog = UserSettings::catalog_import;
    settings.setValue("catalog_import/tg_path", catalog.tg_path);
    settings.setValue("catalog_import/tg_url", catalog.tg_url);
    settings.setValue("catalog_import/tg_format", catalog.tg_format);
    settings.setValue("catalog_import/users_path", catalog.users_path);
    settings.setValue("catalog_import/users_url", catalog.users_url);
    settings.setValue("catalog_import/import_contacts", catalog.import_contacts);
    settings.setValue("catalog_import/contacts_last_updated", catalog.contacts_last_updated);
    settings.setValue("catalog_import/repeater_path", catalog.repeater_path);
    settings.setValue("catalog_import/repeater_url", catalog.repeater_url);
    settings.setValue("catalog_import/repeater_format", catalog.repeater_format);
    settings.setValue("catalog_import/swap_repeater", catalog.swap_repeater);
    settings.setValue("catalog_import/channel_name_template", catalog.channel_name_template);
    settings.setValue("catalog_import/slot_mode", catalog.slot_mode);
    settings.setValue("catalog_import/color_code", catalog.color_code);
    settings.setValue("catalog_import/rx_frequency", catalog.rx_frequency);
    settings.setValue("catalog_import/tx_frequency", catalog.tx_frequency);
    settings.setValue("catalog_import/zone_name", catalog.zone_name);
    settings.setValue("catalog_import/create_channels", catalog.create_channels);
    settings.setValue("catalog_import/create_zone", catalog.create_zone);
    settings.setValue("catalog_import/location_lat", catalog.location_lat);
    settings.setValue("catalog_import/location_lng", catalog.location_lng);
    settings.setValue("catalog_import/location_label", catalog.location_label);
    settings.setValue("catalog_import/nearby_radius_miles", catalog.nearby_radius_miles);
    settings.setValue("catalog_import/map_url", catalog.map_url);
    settings.setValue("catalog_import/nearby_last_updated", catalog.nearby_last_updated);
}

void UserSettings::loadDefaults(){
    QFile file(getUserDirectory() + "/defaults.xml");
    if(file.open(QIODevice::ReadOnly)){
        QXmlStreamReader xml(&file);
        QXmlStreamReader::TokenType token = QXmlStreamReader::NoToken;
        while (!xml.atEnd() && !xml.hasError()) {
            
            if (token == QXmlStreamReader::StartDocument) {
                token = xml.readNext();
                continue;
            }

            if (token == QXmlStreamReader::StartElement) {
                if(xml.name() == u"Channel") {
                    if(!Anytone::Memory::default_channel) Anytone::Memory::default_channel = new Anytone::Channel();
                    Anytone::Memory::default_channel->load(xml);
                    token = xml.readNext();
                }
            }else{
                token = xml.readNext();
            }
        }
        file.close();

        if (xml.hasError()) {
            qDebug() << "XML error:" << xml.errorString();
        }
    }else{
        Anytone::Memory::setDefaultChannel();
        qDebug() << "Could not save defaults";
    }
}

void UserSettings::saveDefaults(){
    QFile file(getUserDirectory() + "/defaults.xml");
    if(file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
        QXmlStreamWriter xml(&file);
        xml.setAutoFormatting(true);
        Anytone::Memory::default_channel->save(xml);
        file.close();
    }else{
        qDebug() << "Could not load defaults";
    }
}