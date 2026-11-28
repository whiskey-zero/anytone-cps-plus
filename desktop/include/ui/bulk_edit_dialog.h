#ifndef BULK_EDIT_DIALOG_H
#define BULK_EDIT_DIALOG_H

#include <QDialog>
#include <QVector>
#include <functional>

class QComboBox;
class QLineEdit;
class QTableWidget;
class QLabel;

namespace Anytone {
    class Channel;
    class Talkgroup;
}

// Transactional bulk edits across channels / talkgroups / zones / scan lists /
// roaming channels. All changes are previewed, applied in memory, validated,
// and automatically rolled back if validation finds an error.
class BulkEditDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BulkEditDialog(QWidget *parent = nullptr);

signals:
    void applied();

protected:
    void done(int result) override;

private slots:
    void refreshPreview();
    void onOperationChanged();
    void applyChanges();

private:
    struct PendingChange {
        QString id;
        QString name;
        QString field;
        QString before;
        QString after;
        std::function<void()> apply;
    };

    QVector<PendingChange> buildChanges() const;

    QComboBox *m_type = nullptr;
    QComboBox *m_operation = nullptr;
    QLineEdit *m_filter = nullptr;
    QLineEdit *m_value = nullptr;
    QLineEdit *m_value2 = nullptr;
    QTableWidget *m_preview = nullptr;
    QLabel *m_summary = nullptr;
};

#endif // BULK_EDIT_DIALOG_H
