#ifndef CONTACT_DOWNLOAD_H
#define CONTACT_DOWNLOAD_H

#include <QString>

namespace ContactDownload {

    struct Result {
        bool ok = false;
        int added = 0;
        int updated = 0;
        int ignored = 0;
        int total = 0;
        QString summary;
        QString error;
    };

    // One-click update: download the RadioID user CSV, import its rows into
    // Memory::digital_contacts and validate the result. The current codeplug
    // is snapshotted first and restored if apply or validation fails.
    Result update();

    // Human-readable timestamp of the last successful download (settings).
    QString lastUpdated();

} // namespace ContactDownload

#endif // CONTACT_DOWNLOAD_H
