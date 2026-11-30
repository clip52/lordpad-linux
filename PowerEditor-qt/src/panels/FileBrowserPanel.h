#pragma once
#include <QDockWidget>
#include <QString>
#include <QModelIndex>

class QTreeView;
class QFileSystemModel;
class QToolBar;
class QLineEdit;
class QAction;

class FileBrowserPanel : public QDockWidget {
    Q_OBJECT
public:
    explicit FileBrowserPanel(QWidget* parent = nullptr);

    // Set the root folder shown by the tree. Empty string = home dir.
    void setRootPath(const QString& folder);
    QString rootPath() const;

    void locateFile(const QString& filePath);
    void setCurrentActiveFilePath(const QString& filePath);

signals:
    void openFileRequested(const QString& path);
    void openTerminalRequested(const QString& dirPath);
    void compareWithHeadRequested(const QString& filePath);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void onOpenFolderClicked();
    void onUpClicked();
    void onHomeClicked();
    void onRefreshClicked();
    void onLocateCurrentClicked();
    void onToggleHiddenClicked(bool checked);
    void onFilterChanged(const QString& text);
    void onDoubleClicked(const QModelIndex& index);
    void onCustomContextMenu(const QPoint& pos);

    // Context menu actions
    void onNewFile();
    void onNewFolder();
    void onRenameItem();
    void onDeleteItem();
    void onCopyPath();
    void onCopyRelativePath();
    void onOpenInTerminal();
    void onRevealInFileManager();

private:
    QString selectedPath() const;
    QString selectedDirectory() const;

    QToolBar*          m_toolbar = nullptr;
    QLineEdit*         m_filterEdit = nullptr;
    QTreeView*         m_tree = nullptr;
    QFileSystemModel*  m_model = nullptr;
    QString            m_rootPath;
    QString            m_currentActiveFilePath;
    QAction*           m_actShowHidden = nullptr;
};
