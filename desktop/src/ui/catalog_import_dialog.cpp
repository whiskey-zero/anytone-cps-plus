#include "ui/catalog_import_dialog.h"

#include "backup_manager.h"
#include "codeplug_validator.h"
#include "user_settings.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QVariantList>

namespace {
    QLineEdit *pathField(const QString &text, QWidget *parent)
    {
        QLineEdit *field = new QLineEdit(parent);
        field->setText(text);
        return field;
    }

    QPushButton *browseButton(QLineEdit *field, const QString &label, QWidget *parent)
    {
        QPushButton *button = new QPushButton(label, parent);
        QObject::connect(button, &QPushButton::clicked, parent, [field, parent](){
            const QString path = QFileDialog::getOpenFileName(
                parent, QObject::tr("Select file"), UserSettings::dialogDir(),
                QObject::tr("CSV and JSON files (*.csv *.json *.CSV *.JSON);;All files (*)"));
            if(!path.isEmpty()){
                field->setText(path);
                UserSettings::rememberFile(path);
            }
        });
        return button;
    }

    QPushButton *fetchButton(QLineEdit *url_field, QLineEdit *path, QWidget *parent)
    {
        QPushButton *button = new QPushButton(QObject::tr("Fetch"), parent);
        QObject::connect(button, &QPushButton::clicked, parent, [url_field, path, parent](){
            QString error;
            QApplication::setOverrideCursor(Qt::WaitCursor);
            QByteArray data;
            const bool ok = CatalogImport::fetch(QUrl(url_field->text()), &data, &error);
            if(ok){
                const QString target = QFileDialog::getSaveFileName(
                    parent, QObject::tr("Save fetched data"), UserSettings::dialogDir(),
                    QObject::tr("Data files (*.csv *.json);;All files (*)"));
                if(target.isEmpty()){
                    QApplication::restoreOverrideCursor();
                    return;
                }
                QFile file(target);
                if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
                   file.write(data) < 0){
                    error = file.errorString();
                }else{
                    path->setText(target);
                    UserSettings::rememberFile(target);
                }
            }
            QApplication::restoreOverrideCursor();
            if(!error.isEmpty())
                QMessageBox::warning(parent, QObject::tr("Fetch"), error);
        });
        return button;
    }
}

CatalogImportDialog::CatalogImportDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Import talkgroups, contacts and repeaters"));
    resize(820, 620);
    setMinimumSize(600, 420);

    const CatalogImportSettings &saved = UserSettings::catalog_import;
    auto existingPath = [](const QString &path){
        return !path.isEmpty() && QFileInfo(path).exists() ? path : QString();
    };

    // Talkgroups -------------------------------------------------------------
    m_tg_path = pathField(existingPath(saved.tg_path), this);
    m_tg_url = pathField(saved.tg_url, this);
    m_tg_format = new QComboBox(this);
    m_tg_format->addItem(tr("Auto detect"), QStringLiteral("auto"));
    m_tg_format->addItem(tr("BrandMeister JSON"), QStringLiteral("bm"));
    m_tg_format->addItem(tr("Talkgroup CSV"), QStringLiteral("csv"));
    m_tg_format->addItem(tr("RadioID users CSV"), QStringLiteral("radioid"));

    auto *tg_form = new QFormLayout();
    QHBoxLayout *tg_file = new QHBoxLayout();
    tg_file->addWidget(m_tg_path, 1);
    tg_file->addWidget(browseButton(m_tg_path, tr("Browse…"), this));
    tg_form->addRow(tr("Talkgroup file"), tg_file);
    QHBoxLayout *tg_fetch = new QHBoxLayout();
    tg_fetch->addWidget(m_tg_url, 1);
    tg_fetch->addWidget(fetchButton(m_tg_url, m_tg_path, this));
    tg_form->addRow(tr("Fetch URL"), tg_fetch);
    tg_form->addRow(tr("Format"), m_tg_format);
    QGroupBox *tg_group = new QGroupBox(tr("Talkgroups"), this);
    tg_group->setLayout(tg_form);

    // Contacts ---------------------------------------------------------------
    m_import_contacts = new QCheckBox(tr("Import RadioID users as digital contacts"), this);
    m_users_path = pathField(existingPath(saved.users_path), this);
    m_users_url = pathField(saved.users_url, this);
    auto *users_form = new QFormLayout();
    QHBoxLayout *users_file = new QHBoxLayout();
    users_file->addWidget(m_users_path, 1);
    users_file->addWidget(browseButton(m_users_path, tr("Browse…"), this));
    users_form->addRow(tr("Users CSV"), users_file);
    QHBoxLayout *users_fetch = new QHBoxLayout();
    users_fetch->addWidget(m_users_url, 1);
    users_fetch->addWidget(fetchButton(m_users_url, m_users_path, this));
    users_form->addRow(tr("Fetch URL"), users_fetch);
    QGroupBox *users_group = new QGroupBox(tr("Contacts"), this);
    QVBoxLayout *users_layout = new QVBoxLayout();
    users_layout->addWidget(m_import_contacts);
    users_layout->addLayout(users_form);
    users_group->setLayout(users_layout);

    // Repeaters --------------------------------------------------------------
    m_repeater_path = pathField(existingPath(saved.repeater_path), this);
    m_repeater_url = pathField(saved.repeater_url, this);
    m_repeater_format = new QComboBox(this);
    m_repeater_format->addItem(tr("Auto detect"), QStringLiteral("auto"));
    m_repeater_format->addItem(tr("RadioID JSON"), QStringLiteral("json"));
    m_repeater_format->addItem(tr("Repeater CSV"), QStringLiteral("csv"));
    m_swap_repeater = new QCheckBox(
        tr("CSV frequencies describe the repeater (swap RX/TX for radio view)"), this);

    auto *repeater_form = new QFormLayout();
    QHBoxLayout *repeater_file = new QHBoxLayout();
    repeater_file->addWidget(m_repeater_path, 1);
    repeater_file->addWidget(browseButton(m_repeater_path, tr("Browse…"), this));
    repeater_form->addRow(tr("Repeater file"), repeater_file);
    QHBoxLayout *repeater_fetch = new QHBoxLayout();
    repeater_fetch->addWidget(m_repeater_url, 1);
    repeater_fetch->addWidget(fetchButton(m_repeater_url, m_repeater_path, this));
    repeater_form->addRow(tr("Fetch URL"), repeater_fetch);
    repeater_form->addRow(tr("Format"), m_repeater_format);
    repeater_form->addRow(QString(), m_swap_repeater);
    QGroupBox *repeater_group = new QGroupBox(tr("Repeaters (optional)"), this);
    repeater_group->setLayout(repeater_form);

    // Generation options -----------------------------------------------------
    m_template = pathField(saved.channel_name_template, this);
    m_slots = new QComboBox(this);
    m_slots->addItem(tr("Both slots (two channels per item)"), 0);
    m_slots->addItem(tr("Slot 1 only"), 1);
    m_slots->addItem(tr("Slot 2 only"), 2);
    m_color_code = pathField(saved.color_code, this);
    m_rx_frequency = pathField(saved.rx_frequency, this);
    m_tx_frequency = pathField(saved.tx_frequency, this);
    m_zone_name = pathField(saved.zone_name, this);
    m_create_channels = new QCheckBox(tr("Create channels"), this);
    m_create_zone = new QCheckBox(tr("Create / update zone"), this);

    auto *options_form = new QFormLayout();
    options_form->addRow(tr("Channel name template"), m_template);
    options_form->addRow(tr("Slots"), m_slots);
    options_form->addRow(tr("Color code"), m_color_code);
    options_form->addRow(tr("TG channel RX (MHz)"), m_rx_frequency);
    options_form->addRow(tr("TG channel TX (MHz, blank = simplex)"), m_tx_frequency);
    options_form->addRow(tr("Zone name"), m_zone_name);
    QHBoxLayout *flags = new QHBoxLayout();
    flags->addWidget(m_create_channels);
    flags->addWidget(m_create_zone);
    flags->addStretch(1);
    options_form->addRow(QString(), flags);
    QGroupBox *options_group = new QGroupBox(tr("Generation options"), this);
    options_group->setLayout(options_form);

    // Preview ----------------------------------------------------------------
    QPushButton *refresh = new QPushButton(tr("Refresh preview"), this);
    m_preview = new QTableWidget(this);
    m_preview->setMinimumHeight(140);
    m_preview->setColumnCount(6);
    m_preview->setHorizontalHeaderLabels(
        {tr("Use"), tr("Type"), tr("ID / Frequency"), tr("Name"), tr("Source"), tr("Detail")});
    m_preview->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_preview->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_preview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_preview->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_summary = new QLabel(tr("No sources loaded."), this);

    QDialogButtonBox *buttons = new QDialogButtonBox(this);
    QPushButton *apply_button = buttons->addButton(tr("Apply"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);

    // Source/options forms can be taller than a laptop screen. Keep them in a
    // scroll area so the preview and buttons stay visible in a compact dialog.
    QWidget *form_contents = new QWidget(this);
    QVBoxLayout *form_layout = new QVBoxLayout(form_contents);
    form_layout->addWidget(tg_group);
    form_layout->addWidget(users_group);
    form_layout->addWidget(repeater_group);
    form_layout->addWidget(options_group);
    form_layout->addStretch(1);

    QScrollArea *scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setWidget(form_contents);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(scroll, 1);
    layout->addWidget(refresh);
    layout->addWidget(m_preview);
    layout->addWidget(m_summary);
    layout->addWidget(buttons);

    // Restore combo / checkbox state (the text fields were restored above).
    auto select = [](QComboBox *combo, const QString &data){
        const int index = combo->findData(data);
        if(index >= 0) combo->setCurrentIndex(index);
    };
    select(m_tg_format, saved.tg_format);
    select(m_repeater_format, saved.repeater_format);
    const int slot_index = m_slots->findData(saved.slot_mode);
    if(slot_index >= 0) m_slots->setCurrentIndex(slot_index);
    m_import_contacts->setChecked(saved.import_contacts);
    m_swap_repeater->setChecked(saved.swap_repeater);
    m_create_channels->setChecked(saved.create_channels);
    m_create_zone->setChecked(saved.create_zone);

    connect(refresh, &QPushButton::clicked, this, &CatalogImportDialog::refreshPreview);
    connect(m_preview, &QTableWidget::itemChanged, this, &CatalogImportDialog::onItemChanged);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(apply_button, &QPushButton::clicked, this, &CatalogImportDialog::applyChanges);
}

void CatalogImportDialog::done(int result)
{
    CatalogImportSettings &saved = UserSettings::catalog_import;
    saved.tg_path = m_tg_path->text();
    saved.tg_url = m_tg_url->text();
    saved.tg_format = m_tg_format->currentData().toString();
    saved.users_path = m_users_path->text();
    saved.users_url = m_users_url->text();
    saved.import_contacts = m_import_contacts->isChecked();
    saved.repeater_path = m_repeater_path->text();
    saved.repeater_url = m_repeater_url->text();
    saved.repeater_format = m_repeater_format->currentData().toString();
    saved.swap_repeater = m_swap_repeater->isChecked();
    saved.channel_name_template = m_template->text();
    saved.slot_mode = m_slots->currentData().toInt();
    saved.color_code = m_color_code->text();
    saved.rx_frequency = m_rx_frequency->text();
    saved.tx_frequency = m_tx_frequency->text();
    saved.zone_name = m_zone_name->text();
    saved.create_channels = m_create_channels->isChecked();
    saved.create_zone = m_create_zone->isChecked();
    UserSettings::save();
    QDialog::done(result);
}

CatalogImport::Options CatalogImportDialog::options() const
{
    CatalogImport::Options result;
    result.channel_name_template = m_template->text();
    result.slot_mode = m_slots->currentData().toInt();
    result.color_code = m_color_code->text().toInt();
    if(result.color_code < 0 || result.color_code > 15) result.color_code = 1;
    result.rx_frequency = m_rx_frequency->text().toDouble();
    result.tx_frequency = m_tx_frequency->text().toDouble();
    result.zone_name = m_zone_name->text();
    result.create_channels = m_create_channels->isChecked();
    result.create_zone = m_create_zone->isChecked();
    result.import_contacts = m_import_contacts->isChecked();
    result.swap_repeater_tx_rx = m_swap_repeater->isChecked();
    return result;
}

bool CatalogImportDialog::loadSources(QString *error)
{
    m_talkgroups.clear();
    m_repeaters.clear();

    if(!m_tg_path->text().isEmpty()){
        QFile file(m_tg_path->text());
        if(!file.open(QIODevice::ReadOnly)){
            *error = file.errorString();
            return false;
        }
        const QByteArray data = file.readAll();
        QString format = m_tg_format->currentData().toString();
        if(format == QStringLiteral("auto")){
            const QString head = QString::fromUtf8(data.left(200));
            if(head.trimmed().startsWith('{')) format = QStringLiteral("bm");
            else if(head.contains(QStringLiteral("FIRST_NAME"), Qt::CaseInsensitive))
                format = QStringLiteral("radioid");
            else format = QStringLiteral("csv");
        }
        if(format == QStringLiteral("bm")) m_talkgroups = CatalogImport::parseTalkgroupsJson(data, error);
        else if(format == QStringLiteral("radioid"))
            m_talkgroups = CatalogImport::parseRadioIdUsers(data, error);
        else m_talkgroups = CatalogImport::parseTalkgroupsCsv(data, error);
    }

    if(m_import_contacts->isChecked() && !m_users_path->text().isEmpty()){
        QFile file(m_users_path->text());
        if(!file.open(QIODevice::ReadOnly)){
            *error = file.errorString();
            return false;
        }
        const QVector<CatalogImport::TalkgroupEntry> users =
            CatalogImport::parseRadioIdUsers(file.readAll(), error);
        QSet<int> known;
        for(const CatalogImport::TalkgroupEntry &entry : m_talkgroups) known.insert(entry.dmr_id);
        for(CatalogImport::TalkgroupEntry entry : users){
            if(known.contains(entry.dmr_id)) continue;
            known.insert(entry.dmr_id);
            m_talkgroups.append(entry);
        }
    }

    if(!m_repeater_path->text().isEmpty()){
        QFile file(m_repeater_path->text());
        if(!file.open(QIODevice::ReadOnly)){
            *error = file.errorString();
            return false;
        }
        const QByteArray data = file.readAll();
        QString format = m_repeater_format->currentData().toString();
        if(format == QStringLiteral("auto"))
            format = QString::fromUtf8(data.left(200)).trimmed().startsWith('{')
                         ? QStringLiteral("json") : QStringLiteral("csv");
        if(format == QStringLiteral("json"))
            m_repeaters = CatalogImport::parseRepeatersJson(data, error);
        else m_repeaters = CatalogImport::parseRepeatersCsv(data, m_swap_repeater->isChecked(), error);
    }
    return error->isEmpty();
}

void CatalogImportDialog::refreshPreview()
{
    QString error;
    if(!loadSources(&error) || (!error.isEmpty())){
        QMessageBox::warning(this, tr("Import"), error.isEmpty() ? tr("Could not load sources.")
                                                                 : error);
        return;
    }
    m_preview_talkgroups = m_talkgroups;
    m_preview_repeaters = m_repeaters;

    const CatalogImport::Options opts = options();
    const QVector<CatalogImport::PlanItem> plan =
        CatalogImport::buildPlan(m_preview_talkgroups, m_preview_repeaters, opts, &error);

    m_preview->setRowCount(m_preview_talkgroups.size() + m_preview_repeaters.size());
    int row = 0;
    for(int i = 0; i < m_preview_talkgroups.size(); ++i, ++row){
        const CatalogImport::TalkgroupEntry &entry = m_preview_talkgroups.at(i);
        QTableWidgetItem *use = new QTableWidgetItem();
        use->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        use->setCheckState(entry.selected ? Qt::Checked : Qt::Unchecked);
        use->setData(Qt::UserRole, QVariantList() << 0 << i);
        m_preview->setItem(row, 0, use);
        m_preview->setItem(row, 1, new QTableWidgetItem(
            opts.import_contacts && entry.source == QStringLiteral("radioid")
                ? tr("Contact") : tr("TG")));
        m_preview->setItem(row, 2, new QTableWidgetItem(QString::number(entry.dmr_id)));
        m_preview->setItem(row, 3, new QTableWidgetItem(entry.name));
        m_preview->setItem(row, 4, new QTableWidgetItem(entry.source));
        m_preview->setItem(row, 5, new QTableWidgetItem(entry.callsign));
    }
    for(int i = 0; i < m_preview_repeaters.size(); ++i, ++row){
        const CatalogImport::RepeaterEntry &entry = m_preview_repeaters.at(i);
        QTableWidgetItem *use = new QTableWidgetItem();
        use->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        use->setCheckState(entry.selected ? Qt::Checked : Qt::Unchecked);
        use->setData(Qt::UserRole, QVariantList() << 1 << i);
        m_preview->setItem(row, 0, use);
        m_preview->setItem(row, 1, new QTableWidgetItem(tr("Repeater")));
        m_preview->setItem(row, 2, new QTableWidgetItem(
            QString::number(entry.rx_frequency, 'f', 5)));
        m_preview->setItem(row, 3, new QTableWidgetItem(
            entry.callsign.isEmpty() ? entry.location : entry.callsign));
        m_preview->setItem(row, 4, new QTableWidgetItem(entry.source));
        m_preview->setItem(row, 5, new QTableWidgetItem(
            tr("CC %1, TX %2 MHz").arg(entry.color_code)
                .arg(entry.tx_frequency, 0, 'f', 5)));
    }

    QStringList summary;
    for(const CatalogImport::PlanItem &entry : plan){
        summary.append(QStringLiteral("%1 %2: %3 (%4)")
                           .arg(entry.type, entry.action, entry.key, entry.detail));
    }
    m_summary->setText(summary.isEmpty() ? tr("No changes predicted.")
                                         : summary.join(QStringLiteral("; ")));
}

void CatalogImportDialog::onItemChanged(QTableWidgetItem *item)
{
    if(!item || item->column() != 0) return;
    QTableWidgetItem *use = item;
    const QVariantList identity = use->data(Qt::UserRole).toList();
    if(identity.size() < 2) return;
    const bool checked = use->checkState() == Qt::Checked;
    const int kind = identity.at(0).toInt();
    const int index = identity.at(1).toInt();
    if(kind == 0 && index < m_preview_talkgroups.size())
        m_preview_talkgroups[index].selected = checked;
    else if(kind == 1 && index < m_preview_repeaters.size())
        m_preview_repeaters[index].selected = checked;
}

void CatalogImportDialog::applyChanges()
{
    if(m_preview_talkgroups.isEmpty() && m_preview_repeaters.isEmpty()){
        QMessageBox::information(this, tr("Import"), tr("Load sources and refresh the preview first."));
        return;
    }
    const QByteArray snapshot = Backup::serializeCurrentCodeplug();
    if(snapshot.isEmpty()){
        QMessageBox::critical(this, tr("Import"), tr("Could not snapshot the current codeplug."));
        return;
    }
    QString error;
    if(!CatalogImport::apply(m_preview_talkgroups, m_preview_repeaters, options(), nullptr, &error)){
        QMessageBox::critical(this, tr("Import"), error);
        return;
    }
    const QByteArray after = Backup::serializeCurrentCodeplug();
    const CodeplugValidation::Result validation = CodeplugValidation::validateXml(after);
    if(validation.hasErrors() || !validation.ok()){
        Backup::restoreCodeplug(snapshot);
        QMessageBox box(this);
        box.setWindowTitle(tr("Import rolled back"));
        box.setIcon(QMessageBox::Critical);
        box.setText(tr("The import introduced validation errors and was rolled back.\n\n%1")
                        .arg(CodeplugValidation::format(validation)));
        box.exec();
        emit applied();
        return;
    }
    accept();
    emit applied();
}
