#pragma once

#include <QDialog>
#include <QString>

class QTreeWidget;
class QTreeWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QLabel;
class QSplitter;

// GitDiffDialog — Interativo para inspecionar alterações Git no repositório.
// Exibe arquivos modificados/staged e o diff formatado com realce de sintaxe
// e opção de alternar entre "Trabalho (Working tree)" e "Preparado (Staged)",
// além de abrir no ComparePanel lado a lado.
class GitDiffDialog : public QDialog {
    Q_OBJECT
public:
    explicit GitDiffDialog(const QString& anchorFilePath, QWidget* parent = nullptr);

    // Seleciona um arquivo específico para visualização inicial
    void selectFile(const QString& filePath);

signals:
    void openFileRequested(const QString& filePath);
    void compareRequested(const QString& filePath);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void onRefresh();
    void onItemSelectionChanged();
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onModeChanged();
    void onCompareSideBySide();
    void onStageToggle();

private:
    void rebuildFileList();
    void loadDiffForCurrentItem();
    void formatDiffOutput(const QString& rawDiff);

    QString         m_anchorFile;
    QString         m_repoRoot;
    QTreeWidget*    m_fileTree = nullptr;
    QPlainTextEdit* m_diffViewer = nullptr;
    QLabel*         m_statusLabel = nullptr;
    QRadioButton*   m_radioWorking = nullptr;
    QRadioButton*   m_radioStaged = nullptr;
    QPushButton*    m_btnRefresh = nullptr;
    QPushButton*    m_btnSideBySide = nullptr;
    QPushButton*    m_btnStage = nullptr;
    bool            m_suppressSignals = false;
};
