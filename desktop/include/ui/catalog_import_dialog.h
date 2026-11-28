#ifndef CATALOG_IMPORT_DIALOG_H
#define CATALOG_IMPORT_DIALOG_H

#include "catalog_import.h"

#include <QDialog>
#include <QVector>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QLabel;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;

class CatalogImportDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CatalogImportDialog(QWidget *parent = nullptr);

signals:
    void applied();

protected:
    void done(int result) override;

private slots:
    void refreshPreview();
    void applyChanges();
    void onItemChanged(QTableWidgetItem *item);

private:
    QVector<CatalogImport::TalkgroupEntry> m_talkgroups;
    QVector<CatalogImport::RepeaterEntry> m_repeaters;
    QVector<CatalogImport::TalkgroupEntry> m_preview_talkgroups;
    QVector<CatalogImport::RepeaterEntry> m_preview_repeaters;

    QLineEdit *m_tg_path = nullptr;
    QLineEdit *m_tg_url = nullptr;
    QComboBox *m_tg_format = nullptr;
    QLineEdit *m_users_path = nullptr;
    QLineEdit *m_users_url = nullptr;
    QCheckBox *m_import_contacts = nullptr;
    QLineEdit *m_repeater_path = nullptr;
    QLineEdit *m_repeater_url = nullptr;
    QComboBox *m_repeater_format = nullptr;
    QCheckBox *m_swap_repeater = nullptr;

    QLineEdit *m_template = nullptr;
    QComboBox *m_slots = nullptr;
    QLineEdit *m_color_code = nullptr;
    QLineEdit *m_rx_frequency = nullptr;
    QLineEdit *m_tx_frequency = nullptr;
    QLineEdit *m_zone_name = nullptr;
    QCheckBox *m_create_channels = nullptr;
    QCheckBox *m_create_zone = nullptr;

    QTableWidget *m_preview = nullptr;
    QLabel *m_summary = nullptr;

    CatalogImport::Options options() const;
    bool loadSources(QString *error);
};

#endif // CATALOG_IMPORT_DIALOG_H
