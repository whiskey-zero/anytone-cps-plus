#ifndef USER_SETTINGS_H
#define USER_SETTINGS_H

#include <QString>
#include <QSettings>
#include "device_types.h"

namespace Anytone{
    enum RadioModel;
}

// Options remembered for the Tools -> Bulk edit dialog. Values are the
// currentData()/text() of the widgets, so a saved operation must still be
// present in the combo boxes to be restored (unknown values are ignored).
struct BulkEditSettings{
    int object_type = 0;
    int operation = 0;
    QString name_filter;
    QString value;
    QString replacement;
};

// Options remembered for the Tools -> Import talkgroups / repeaters dialog.
// Local file paths are restored only when the file still exists; URLs and all
// generation options are always restored.
struct CatalogImportSettings{
    QString tg_path;
    QString tg_url = QStringLiteral("https://api.brandmeister.network/v2/talkgroup/");
    QString tg_format = QStringLiteral("auto");
    QString users_path;
    QString users_url = QStringLiteral("https://radioid.net/static/user.csv");
    bool import_contacts = false;
    // ISO timestamp of the last successful one-click digital contact update.
    QString contacts_last_updated;
    QString repeater_path;
    QString repeater_url = QStringLiteral("https://radioid.net/static/rptrs.json");
    QString repeater_format = QStringLiteral("auto");
    bool swap_repeater = true;
    QString channel_name_template = QStringLiteral("{name} S{slot}");
    int slot_mode = 0;
    QString color_code = QStringLiteral("1");
    QString rx_frequency;
    QString tx_frequency;
    QString zone_name = QStringLiteral("Imported TGs");
    bool create_channels = true;
    bool create_zone = true;

    // Settings for Tools -> Download nearby repeaters.
    double location_lat = 0;
    double location_lng = 0;
    QString location_label;
    int nearby_radius_miles = 25;
    QString map_url = QStringLiteral("https://radioid.net/static/map.json");
    QString nearby_last_updated;
};

class UserSettings{
    public:
    static QString comport;
    static QString virtual_file_name;
    static DeviceRWType read_write_options;
    // Post-write verification opens the port again. It is opt-in because some
    // cables drop the session on the extra read after a write.
    static bool verify_after_write;
    static QString theme;
    static int aprs_alt_type;
    static QString last_save_file;
    static QString last_dir;
    // Directory a file dialog should start in: the last one used, else the folder of the last
    // codeplug, else the Documents folder.
    static QString dialogDir();
    // Same for the codeplug (.atd) dialogs: the folder of the last codeplug opened or saved.
    static QString codeplugDir();
    // Remember the folder of a file the user just picked in a file dialog.
    static void rememberFile(const QString &filepath);
    static Anytone::RadioModel radio_model;
    static void load();
    static void save();
    static QString getUserDirectory();
    static void saveDefaults();
    static void loadDefaults();

    static BulkEditSettings bulk_edit;
    static CatalogImportSettings catalog_import;
};

#endif