#ifndef CSV_EXPORT_H
#define CSV_EXPORT_H

#include <QString>

namespace CsvExport {

    // Write CSV files for the main codeplug sections into `dir`, plus an
    // `anytone-cps-plus.LST` index compatible with Tools → Import → Import List.
    // Returns false and sets `error` if any file could not be written.
    bool exportAll(const QString &dir, QString *error = nullptr);

} // namespace CsvExport

#endif // CSV_EXPORT_H
