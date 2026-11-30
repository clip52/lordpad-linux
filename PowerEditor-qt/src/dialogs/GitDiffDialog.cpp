#include "GitDiffDialog.h"
#include "../GitOps.h"
#include "../Theme.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSplitter>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QDir>
#include <QFileInfo>
#include <QKeyEvent>

namespace {

// Realçador de sintaxe para visualização de patches e diffs
class DiffSyntaxHighlighter : public QSyntaxHighlighter {
public:
    explicit DiffSyntaxHighlighter(QTextDocument* parent = nullptr)
        : QSyntaxHighlighter(parent)
    {
        bool dark = ThemeManager::isSystemDark();

        // Linhas adicionadas (+)
        m_addedFormat.setForeground(dark ? QColor("#50fa7b") : QColor("#22863a"));
        m_addedFormat.setBackground(dark ? QColor(40, 70, 50, 100) : QColor(220, 252, 231, 150));

        // Linhas removidas (-)
        m_removedFormat.setForeground(dark ? QColor("#ff5555") : QColor("#cb2431"));
        m_removedFormat.setBackground(dark ? QColor(75, 35, 35, 100) : QColor(254, 226, 226, 150));

        // Cabeçalho de hunk (@@ ... @@)
        m_hunkFormat.setForeground(dark ? QColor("#8be9fd") : QColor("#005cc5"));
        m_hunkFormat.setFontWeight(QFont::Bold);

        // Cabeçalhos diff / index / --- / +++
        m_headerFormat.setForeground(dark ? QColor("#bd93f9") : QColor("#6f42c1"));
        m_headerFormat.setFontWeight(QFont::Bold);
    }

protected:
    void highlightBlock(const QString& text) override {
        if (text.startsWith("+++") || text.startsWith("---") ||
            text.startsWith("diff ") || text.startsWith("index ")) {
            setFormat(0, text.length(), m_headerFormat);
        } else if (text.startsWith("@@")) {
            setFormat(0, text.length(), m_hunkFormat);
        } else if (text.startsWith('+')) {
            setFormat(0, text.length(), m_addedFormat);
        } else if (text.startsWith('-')) {
            setFormat(0, text.length(), m_removedFormat);
        }
    }

private:
    QTextCharFormat m_addedFormat;
    QTextCharFormat m_removedFormat;
    QTextCharFormat m_hunkFormat;
    QTextCharFormat m_headerFormat;
};

} // namespace

GitDiffDialog::GitDiffDialog(const QString& anchorFilePath, QWidget* parent)
    : QDialog(parent), m_anchorFile(anchorFilePath)
{
    m_repoRoot = GitOps::repoRootFor(anchorFilePath);
    setWindowTitle(tr("Git Diff Viewer - %1").arg(QFileInfo(m_repoRoot).fileName()));
    resize(950, 620);

    auto* mainLay = new QVBoxLayout(this);
    mainLay->setContentsMargins(8, 8, 8, 8);
    mainLay->setSpacing(6);

    // Barra superior: filtro e ações
    auto* topBar = new QHBoxLayout();
    m_statusLabel = new QLabel(this);

    m_radioWorking = new QRadioButton(tr("Alterações de Trabalho (Working Tree)"), this);
    m_radioStaged  = new QRadioButton(tr("Preparadas para Commit (Staged)"), this);
    m_radioWorking->setChecked(true);

    auto* bg = new QButtonGroup(this);
    bg->addButton(m_radioWorking);
    bg->addButton(m_radioStaged);

    m_btnRefresh = new QPushButton(tr("Atualizar (F5)"), this);
    m_btnRefresh->setIcon(QIcon::fromTheme("view-refresh"));

    m_btnSideBySide = new QPushButton(tr("Comparar Lado a Lado (C)"), this);
    m_btnSideBySide->setIcon(QIcon::fromTheme("split-horizontal"));

    m_btnStage = new QPushButton(tr("Alternar Stage (Espaço)"), this);

    topBar->addWidget(m_radioWorking);
    topBar->addWidget(m_radioStaged);
    topBar->addSpacing(12);
    topBar->addWidget(m_statusLabel, 1);
    topBar->addWidget(m_btnStage);
    topBar->addWidget(m_btnSideBySide);
    topBar->addWidget(m_btnRefresh);
    mainLay->addLayout(topBar);

    // Divisor principal: Árvore de arquivos à esquerda, Diff à direita
    auto* splitter = new QSplitter(Qt::Horizontal, this);

    m_fileTree = new QTreeWidget(splitter);
    m_fileTree->setHeaderLabels({ tr("Status"), tr("Arquivo") });
    m_fileTree->setRootIsDecorated(false);
    m_fileTree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_fileTree->header()->setSectionResizeMode(1, QHeaderView::Stretch);

    m_diffViewer = new QPlainTextEdit(splitter);
    m_diffViewer->setReadOnly(true);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSize(10);
    m_diffViewer->setFont(mono);
    new DiffSyntaxHighlighter(m_diffViewer->document());

    splitter->addWidget(m_fileTree);
    splitter->addWidget(m_diffViewer);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    mainLay->addWidget(splitter, 1);

    // Botões inferiores
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    mainLay->addWidget(btnBox);

    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_btnRefresh, &QPushButton::clicked, this, &GitDiffDialog::onRefresh);
    connect(m_radioWorking, &QRadioButton::toggled, this, &GitDiffDialog::onModeChanged);
    connect(m_btnSideBySide, &QPushButton::clicked, this, &GitDiffDialog::onCompareSideBySide);
    connect(m_btnStage, &QPushButton::clicked, this, &GitDiffDialog::onStageToggle);
    connect(m_fileTree, &QTreeWidget::itemSelectionChanged, this, &GitDiffDialog::onItemSelectionChanged);
    connect(m_fileTree, &QTreeWidget::itemDoubleClicked, this, &GitDiffDialog::onItemDoubleClicked);

    rebuildFileList();
}

void GitDiffDialog::selectFile(const QString& filePath)
{
    if (m_repoRoot.isEmpty()) return;
    QString rel = QDir(m_repoRoot).relativeFilePath(filePath);
    for (int i = 0; i < m_fileTree->topLevelItemCount(); ++i) {
        auto* it = m_fileTree->topLevelItem(i);
        if (it->data(1, Qt::UserRole).toString() == rel ||
            it->text(1) == rel) {
            m_fileTree->setCurrentItem(it);
            return;
        }
    }
}

void GitDiffDialog::onRefresh()
{
    rebuildFileList();
}

void GitDiffDialog::onModeChanged()
{
    rebuildFileList();
}

void GitDiffDialog::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space) {
        onStageToggle();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_F5) {
        onRefresh();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_C && !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        onCompareSideBySide();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (m_fileTree->hasFocus()) {
            onItemDoubleClicked(m_fileTree->currentItem(), 0);
            event->accept();
            return;
        }
    }
    if (event->key() == Qt::Key_Tab && !(event->modifiers() & Qt::ShiftModifier)) {
        // Alterna entre Working Tree e Staged rapidamente
        if (m_radioWorking->hasFocus() || m_radioStaged->hasFocus()) {
            m_fileTree->setFocus();
            event->accept();
            return;
        }
    }
    QDialog::keyPressEvent(event);
}

void GitDiffDialog::onItemSelectionChanged()
{
    loadDiffForCurrentItem();
}

void GitDiffDialog::onItemDoubleClicked(QTreeWidgetItem* item, int)
{
    if (!item) return;
    const QString rel = item->data(1, Qt::UserRole).toString();
    if (rel.isEmpty()) return;
    const QString absPath = QDir(m_repoRoot).filePath(rel);
    emit openFileRequested(absPath);
}

void GitDiffDialog::onCompareSideBySide()
{
    auto* item = m_fileTree->currentItem();
    if (!item) return;
    const QString rel = item->data(1, Qt::UserRole).toString();
    if (rel.isEmpty()) return;
    const QString absPath = QDir(m_repoRoot).filePath(rel);
    emit compareRequested(absPath);
}

void GitDiffDialog::onStageToggle()
{
    auto* item = m_fileTree->currentItem();
    if (!item) return;
    const QString rel = item->data(1, Qt::UserRole).toString();
    if (rel.isEmpty()) return;

    bool isCurrentlyStaged = m_radioStaged->isChecked();
    QString err;
    if (isCurrentlyStaged) {
        GitOps::resetIndex(m_anchorFile, rel, &err);
    } else {
        GitOps::add(m_anchorFile, rel, &err);
    }
    rebuildFileList();
}

void GitDiffDialog::rebuildFileList()
{
    m_suppressSignals = true;
    m_fileTree->clear();
    m_diffViewer->clear();

    if (m_repoRoot.isEmpty()) {
        m_statusLabel->setText(tr("Não está em um repositório git."));
        m_suppressSignals = false;
        return;
    }

    QList<GitOps::StatusRow> rows;
    QString err;
    if (!GitOps::status(m_anchorFile, rows, &err)) {
        m_statusLabel->setText(tr("Erro: %1").arg(err));
        m_suppressSignals = false;
        return;
    }

    bool showStaged = m_radioStaged->isChecked();
    int count = 0;

    for (const auto& r : rows) {
        QString statusText;
        if (showStaged) {
            if (r.staged != " " && r.staged != "?" && !r.staged.isEmpty()) {
                statusText = r.staged;
            }
        } else {
            if (r.unstaged != " " && !r.unstaged.isEmpty()) {
                statusText = r.unstaged;
            }
        }

        if (statusText.isEmpty()) continue;

        auto* item = new QTreeWidgetItem(m_fileTree);
        item->setText(0, statusText);
        item->setText(1, r.path);
        item->setData(1, Qt::UserRole, r.path);

        if (statusText == "M") {
            item->setForeground(0, QColor("#e5c07b"));
        } else if (statusText == "A" || statusText == "?") {
            item->setForeground(0, QColor("#98c379"));
        } else if (statusText == "D") {
            item->setForeground(0, QColor("#e06c75"));
        }
        count++;
    }

    m_statusLabel->setText(tr("%1 arquivo(s) com alterações %2.")
        .arg(count)
        .arg(showStaged ? tr("preparadas (staged)") : tr("não preparadas (working)")));

    m_btnStage->setText(showStaged ? tr("Despreparar (Unstage)") : tr("Preparar (Stage)"));

    m_suppressSignals = false;

    if (m_fileTree->topLevelItemCount() > 0) {
        m_fileTree->setCurrentItem(m_fileTree->topLevelItem(0));
    } else {
        // Exibir diff geral do repo se não houver seleção de arquivo individual
        QString fullDiff;
        if (GitOps::diff(m_anchorFile, QString(), showStaged, fullDiff)) {
            if (fullDiff.trimmed().isEmpty()) {
                m_diffViewer->setPlainText(tr("Nenhuma alteração detectada."));
            } else {
                m_diffViewer->setPlainText(fullDiff);
            }
        }
    }
}

void GitDiffDialog::loadDiffForCurrentItem()
{
    if (m_suppressSignals) return;
    auto* item = m_fileTree->currentItem();
    if (!item) {
        m_diffViewer->clear();
        return;
    }

    const QString rel = item->data(1, Qt::UserRole).toString();
    bool staged = m_radioStaged->isChecked();
    QString diffOut, err;
    if (!GitOps::diff(m_anchorFile, rel, staged, diffOut, &err)) {
        m_diffViewer->setPlainText(tr("Erro ao gerar diff: %1").arg(err));
        return;
    }

    if (diffOut.trimmed().isEmpty()) {
        m_diffViewer->setPlainText(tr("Arquivo sem alterações no modo selecionado."));
    } else {
        m_diffViewer->setPlainText(diffOut);
    }
}
