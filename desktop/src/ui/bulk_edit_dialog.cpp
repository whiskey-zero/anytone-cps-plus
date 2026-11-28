#include "ui/bulk_edit_dialog.h"

#include "backup_manager.h"
#include "codeplug_validator.h"
#include "user_settings.h"
#include "memory/anytone_memory.h"
#include "memory/channel.h"
#include "memory/roaming_channel.h"
#include "memory/scanlist.h"
#include "memory/talkgroup.h"
#include "memory/zone.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Anytone;

namespace {
    enum class ObjectType { Channels, Talkgroups, Zones, ScanLists, RoamingChannels };
    enum class Operation {
        Prefix, Suffix, Replace,
        ChannelColorCode, ChannelTimeslot, ChannelPower,
        TalkgroupCallType
    };

    bool matchesFilter(const QString &name, const QString &filter)
    {
        return filter.isEmpty() || name.contains(filter, Qt::CaseInsensitive);
    }

    QString applyNameOp(Operation op, const QString &name,
                        const QString &value, const QString &replacement)
    {
        switch(op){
            case Operation::Prefix: return value + name;
            case Operation::Suffix: return name + value;
            case Operation::Replace: {
                QString result = name;
                return result.replace(value, replacement, Qt::CaseInsensitive);
            }
            default: return name;
        }
    }
}

BulkEditDialog::BulkEditDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Bulk Edit"));
    resize(900, 560);

    m_type = new QComboBox(this);
    m_type->addItem(tr("Channels"), static_cast<int>(ObjectType::Channels));
    m_type->addItem(tr("Talkgroups"), static_cast<int>(ObjectType::Talkgroups));
    m_type->addItem(tr("Zones"), static_cast<int>(ObjectType::Zones));
    m_type->addItem(tr("Scan lists"), static_cast<int>(ObjectType::ScanLists));
    m_type->addItem(tr("Roaming channels"), static_cast<int>(ObjectType::RoamingChannels));

    m_operation = new QComboBox(this);
    m_operation->addItem(tr("Add prefix"), static_cast<int>(Operation::Prefix));
    m_operation->addItem(tr("Add suffix"), static_cast<int>(Operation::Suffix));
    m_operation->addItem(tr("Find and replace in name"),
                         static_cast<int>(Operation::Replace));
    m_operation->addItem(tr("Set channel color code"),
                         static_cast<int>(Operation::ChannelColorCode));
    m_operation->addItem(tr("Set channel timeslot (1 or 2)"),
                         static_cast<int>(Operation::ChannelTimeslot));
    m_operation->addItem(tr("Set channel TX power (0-3)"),
                         static_cast<int>(Operation::ChannelPower));
    m_operation->addItem(tr("Set talkgroup call type (0=group, 1=private)"),
                         static_cast<int>(Operation::TalkgroupCallType));

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Only names containing this text (blank = all)"));
    m_value = new QLineEdit(this);
    m_value2 = new QLineEdit(this);
    m_value2->setPlaceholderText(tr("Replacement (for find and replace)"));

    auto *form = new QFormLayout();
    form->addRow(tr("Object type"), m_type);
    form->addRow(tr("Operation"), m_operation);
    form->addRow(tr("Name filter"), m_filter);
    form->addRow(tr("Value"), m_value);
    form->addRow(tr("Replacement"), m_value2);

    m_preview = new QTableWidget(this);
    m_preview->setColumnCount(5);
    m_preview->setHorizontalHeaderLabels(
        {tr("ID"), tr("Name"), tr("Field"), tr("Before"), tr("After")});
    m_preview->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_preview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_preview->setSelectionBehavior(QAbstractItemView::SelectRows);

    m_summary = new QLabel(this);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *apply_button = buttons->addButton(tr("Apply"),
                                                   QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_preview, 1);
    layout->addWidget(m_summary);
    layout->addWidget(buttons);

    connect(m_type, &QComboBox::currentIndexChanged, this, &BulkEditDialog::onOperationChanged);
    connect(m_operation, &QComboBox::currentIndexChanged, this, &BulkEditDialog::onOperationChanged);
    connect(m_filter, &QLineEdit::textChanged, this, &BulkEditDialog::refreshPreview);
    connect(m_value, &QLineEdit::textChanged, this, &BulkEditDialog::refreshPreview);
    connect(m_value2, &QLineEdit::textChanged, this, &BulkEditDialog::refreshPreview);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(apply_button, &QPushButton::clicked, this, &BulkEditDialog::applyChanges);

    // Restore the options from the previous session. Unknown combo values are
    // ignored by findData(); onOperationChanged() then revalidates the pair.
    const BulkEditSettings &saved = UserSettings::bulk_edit;
    auto select = [](QComboBox *combo, int data){
        const int index = combo->findData(data);
        if(index >= 0) combo->setCurrentIndex(index);
    };
    select(m_type, saved.object_type);
    select(m_operation, saved.operation);
    m_filter->setText(saved.name_filter);
    m_value->setText(saved.value);
    m_value2->setText(saved.replacement);

    onOperationChanged();
}

void BulkEditDialog::done(int result)
{
    BulkEditSettings &saved = UserSettings::bulk_edit;
    saved.object_type = m_type->currentData().toInt();
    saved.operation = m_operation->currentData().toInt();
    saved.name_filter = m_filter->text();
    saved.value = m_value->text();
    saved.replacement = m_value2->text();
    UserSettings::save();
    QDialog::done(result);
}

void BulkEditDialog::onOperationChanged()
{
    const Operation op = static_cast<Operation>(m_operation->currentData().toInt());
    const ObjectType type = static_cast<ObjectType>(m_type->currentData().toInt());
    const bool name_op = op == Operation::Prefix || op == Operation::Suffix ||
                         op == Operation::Replace;
    const bool channel_op = op == Operation::ChannelColorCode ||
                            op == Operation::ChannelTimeslot ||
                            op == Operation::ChannelPower;
    const bool tg_op = op == Operation::TalkgroupCallType;

    // Hide operations that do not apply to the selected object type.
    const QVector<int> allowed = [&](){
        if(type == ObjectType::Channels){
            return QVector<int>{static_cast<int>(Operation::Prefix),
                                static_cast<int>(Operation::Suffix),
                                static_cast<int>(Operation::Replace),
                                static_cast<int>(Operation::ChannelColorCode),
                                static_cast<int>(Operation::ChannelTimeslot),
                                static_cast<int>(Operation::ChannelPower)};
        }
        if(type == ObjectType::Talkgroups){
            return QVector<int>{static_cast<int>(Operation::Prefix),
                                static_cast<int>(Operation::Suffix),
                                static_cast<int>(Operation::Replace),
                                static_cast<int>(Operation::TalkgroupCallType)};
        }
        return QVector<int>{static_cast<int>(Operation::Prefix),
                            static_cast<int>(Operation::Suffix),
                            static_cast<int>(Operation::Replace)};
    }();
    if(!allowed.contains(static_cast<int>(op)) && !allowed.isEmpty()){
        const int index = m_operation->findData(allowed.first());
        if(index >= 0){
            QSignalBlocker blocker(m_operation);
            m_operation->setCurrentIndex(index);
        }
    }

    const Operation effective = static_cast<Operation>(m_operation->currentData().toInt());
    m_value2->setVisible(effective == Operation::Replace);
    m_value->setPlaceholderText(
        effective == Operation::ChannelColorCode ? tr("Color code (0-15)") :
        effective == Operation::ChannelTimeslot ? tr("Slot: 1 or 2") :
        effective == Operation::ChannelPower ? tr("Power: 0-3") :
        effective == Operation::TalkgroupCallType ? tr("0 = group, 1 = private") :
        tr("Text to add or replace"));
    Q_UNUSED(name_op); Q_UNUSED(channel_op); Q_UNUSED(tg_op);
    refreshPreview();
}

QVector<BulkEditDialog::PendingChange> BulkEditDialog::buildChanges() const
{
    QVector<PendingChange> changes;
    const ObjectType type = static_cast<ObjectType>(m_type->currentData().toInt());
    const Operation op = static_cast<Operation>(m_operation->currentData().toInt());
    const QString filter = m_filter->text();
    const QString value = m_value->text();
    const QString replacement = m_value2->text();
    bool conversion_ok = false;
    const int numeric = value.toInt(&conversion_ok);

    auto nameChange = [&](int id, const QString &name, QString *target){
        const QString after = applyNameOp(op, name, value, replacement);
        if(after == name) return;
        changes.append({QString::number(id), name, tr("Name"), name, after,
                        [target, after](){ *target = after; }});
    };

    if(type == ObjectType::Channels){
        for(Channel *channel : Memory::channels){
            if(!channel || channel->rx_frequency == 0) continue;
            if(!matchesFilter(channel->name, filter)) continue;
            const int id = static_cast<int>(channel->id);
            if(op == Operation::Prefix || op == Operation::Suffix ||
               op == Operation::Replace){
                nameChange(id, channel->name, &channel->name);
            }else if(op == Operation::ChannelColorCode && conversion_ok &&
                     numeric >= 0 && numeric <= 15){
                const int before = static_cast<int>(channel->rx_color_code_idx);
                changes.append({QString::number(id), channel->name, tr("Color code"),
                                QString::number(before), QString::number(numeric),
                                [channel, numeric](){
                                    channel->rx_color_code_idx = static_cast<uint8_t>(numeric);
                                    channel->tx_color_code_idx = static_cast<uint8_t>(numeric);
                                }});
            }else if(op == Operation::ChannelTimeslot && conversion_ok &&
                     numeric >= 1 && numeric <= 2){
                const int before = static_cast<int>(channel->time_slot);
                const int slot = numeric - 1;
                changes.append({QString::number(id), channel->name, tr("Timeslot"),
                                QString::number(before + 1), QString::number(numeric),
                                [channel, slot](){ channel->time_slot = static_cast<uint8_t>(slot); }});
            }else if(op == Operation::ChannelPower && conversion_ok &&
                     numeric >= 0 && numeric <= 3){
                const int before = static_cast<int>(channel->tx_power);
                changes.append({QString::number(id), channel->name, tr("TX power"),
                                QString::number(before), QString::number(numeric),
                                [channel, numeric](){
                                    channel->tx_power = static_cast<uint8_t>(numeric);
                                }});
            }
        }
    }else if(type == ObjectType::Talkgroups){
        for(Talkgroup *tg : Memory::talkgroups){
            if(!tg || tg->dmr_id == 0) continue;
            if(!matchesFilter(tg->name, filter)) continue;
            const int id = static_cast<int>(tg->id);
            if(op == Operation::Prefix || op == Operation::Suffix ||
               op == Operation::Replace){
                nameChange(id, tg->name, &tg->name);
            }else if(op == Operation::TalkgroupCallType && conversion_ok &&
                     numeric >= 0 && numeric <= 1){
                const int before = static_cast<int>(tg->call_type);
                changes.append({QString::number(id), tg->name, tr("Call type"),
                                QString::number(before), QString::number(numeric),
                                [tg, numeric](){
                                    tg->call_type = static_cast<uint8_t>(numeric);
                                }});
            }
        }
    }else if(type == ObjectType::Zones){
        for(Zone *zone : Memory::zones){
            if(!zone || zone->name.isEmpty()) continue;
            if(!matchesFilter(zone->name, filter)) continue;
            nameChange(static_cast<int>(zone->id), zone->name, &zone->name);
        }
    }else if(type == ObjectType::ScanLists){
        for(ScanList *scanlist : Memory::scanlists){
            if(!scanlist || scanlist->name.isEmpty()) continue;
            if(!matchesFilter(scanlist->name, filter)) continue;
            nameChange(static_cast<int>(scanlist->id), scanlist->name, &scanlist->name);
        }
    }else if(type == ObjectType::RoamingChannels){
        for(RoamingChannel *channel : Memory::roaming_channels){
            if(!channel || channel->name.isEmpty()) continue;
            if(!matchesFilter(channel->name, filter)) continue;
            nameChange(static_cast<int>(channel->id), channel->name, &channel->name);
        }
    }
    return changes;
}

void BulkEditDialog::refreshPreview()
{
    const QVector<PendingChange> changes = buildChanges();
    m_preview->setRowCount(changes.size());
    for(int row = 0; row < changes.size(); ++row){
        const PendingChange &change = changes.at(row);
        m_preview->setItem(row, 0, new QTableWidgetItem(change.id));
        m_preview->setItem(row, 1, new QTableWidgetItem(change.name));
        m_preview->setItem(row, 2, new QTableWidgetItem(change.field));
        m_preview->setItem(row, 3, new QTableWidgetItem(change.before));
        m_preview->setItem(row, 4, new QTableWidgetItem(change.after));
    }
    m_summary->setText(tr("%1 change(s) previewed").arg(changes.size()));
}

void BulkEditDialog::applyChanges()
{
    const QVector<PendingChange> changes = buildChanges();
    if(changes.isEmpty()){
        QMessageBox::information(this, tr("Bulk Edit"), tr("Nothing to change."));
        return;
    }
    const QByteArray snapshot = Backup::serializeCurrentCodeplug();
    if(snapshot.isEmpty()){
        QMessageBox::critical(this, tr("Bulk Edit"),
                              tr("Could not snapshot the current codeplug."));
        return;
    }
    for(const PendingChange &change : changes) change.apply();

    const CodeplugValidation::Result validation =
        CodeplugValidation::validateXml(Backup::serializeCurrentCodeplug());
    if(validation.hasErrors() || !validation.ok()){
        Backup::restoreCodeplug(snapshot);
        QMessageBox box(this);
        box.setWindowTitle(tr("Bulk Edit Rolled Back"));
        box.setIcon(QMessageBox::Critical);
        box.setText(tr("The edit introduced validation errors and was rolled back.\n\n%1")
                        .arg(CodeplugValidation::format(validation)));
        box.exec();
        refreshPreview();
        // restoreCodeplug() reinitializes Memory, so the table models must be
        // rebuilt even though the visible data is unchanged.
        emit applied();
        return;
    }
    accept();
    emit applied();
}
