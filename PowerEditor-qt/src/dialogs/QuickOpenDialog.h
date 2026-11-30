#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QList>

class QLineEdit;
class QListView;
class QStandardItemModel;
class QSortFilterProxyModel;
class QuickOpenFilterProxy;

struct QuickOpenFileItem {
    QString fullPath;
    QString fileName;
    QString relativePath;
    bool isOpen = false;
    bool isRecent = false;
};

class QuickOpenDialog : public QDialog {
    Q_OBJECT
public:
    explicit QuickOpenDialog(QWidget* parent = nullptr);
    ~QuickOpenDialog() override = default;

    void present(const QString& rootPath,
                 const QStringList& openTabs,
                 const QStringList& recentFiles);

signals:
    void fileSelected(const QString& fullPath);
    void fileLineSelected(const QString& fullPath, int line);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void onSearchTextChanged(const QString& text);
    void onItemActivated();

private:
    void triggerSelected();
    void moveSelection(int delta);
    void scanProjectFiles(const QString& rootPath,
                          const QStringList& openTabs,
                          const QStringList& recentFiles);

    QLineEdit*             m_search = nullptr;
    QListView*             m_list   = nullptr;
    QStandardItemModel*    m_model  = nullptr;
    QuickOpenFilterProxy*  m_proxy  = nullptr;
    QString                m_rootPath;
};
