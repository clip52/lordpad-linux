#include "FileBrowserPanel.h"

#include <QApplication>
#include <QDockWidget>
#include <QTreeView>
#include <QFileSystemModel>
#include <QToolBar>
#include <QAction>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QClipboard>
#include <QGuiApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QMenu>
#include <QDir>
#include <QSettings>
#include <QHeaderView>
#include <QFileInfo>
#include <QKeyEvent>
#include <QStyle>

namespace {
constexpr const char* kSettingsKeyRootPath   = "fileBrowser/rootPath";
constexpr const char* kSettingsKeyShowHidden = "fileBrowser/showHidden";
}

FileBrowserPanel::FileBrowserPanel(QWidget* parent)
    : QDockWidget(tr("File Browser"), parent)
{
    setObjectName("FileBrowserPanel");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto* container = new QWidget(this);
    auto* layout    = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    QStyle* style = QApplication::style();

    // ----- Toolbar -----
    m_toolbar = new QToolBar(container);
    m_toolbar->setIconSize(QSize(16, 16));
    m_toolbar->setMovable(false);
    m_toolbar->setFloatable(false);

    auto addBtn = [&](const QString& text, const QString& themeName, QStyle::StandardPixmap pixmap, auto slot) -> QAction* {
        QIcon icon = QIcon::fromTheme(themeName, style->standardIcon(pixmap));
        QAction* act = m_toolbar->addAction(icon, text);
        act->setToolTip(text);
        connect(act, &QAction::triggered, this, slot);
        return act;
    };

    addBtn(tr("Abrir Pasta..."), QStringLiteral("folder-open"), QStyle::SP_DialogOpenButton, &FileBrowserPanel::onOpenFolderClicked);
    addBtn(tr("Subir Diretório"), QStringLiteral("go-up"), QStyle::SP_FileDialogToParent, &FileBrowserPanel::onUpClicked);
    addBtn(tr("Pasta Inicial"), QStringLiteral("user-home"), QStyle::SP_DirHomeIcon, &FileBrowserPanel::onHomeClicked);
    addBtn(tr("Atualizar"), QStringLiteral("view-refresh"), QStyle::SP_BrowserReload, &FileBrowserPanel::onRefreshClicked);
    addBtn(tr("Localizar Arquivo Atual"), QStringLiteral("edit-find"), QStyle::SP_FileDialogDetailedView, &FileBrowserPanel::onLocateCurrentClicked);

    m_toolbar->addSeparator();

    QIcon hiddenIcon = QIcon::fromTheme(QStringLiteral("view-hidden"), style->standardIcon(QStyle::SP_FileDialogListView));
    m_actShowHidden = m_toolbar->addAction(hiddenIcon, tr("Mostrar Ocultos"));
    m_actShowHidden->setCheckable(true);
    m_actShowHidden->setToolTip(tr("Alternar exibição de arquivos e pastas ocultas"));
    connect(m_actShowHidden, &QAction::toggled, this, &FileBrowserPanel::onToggleHiddenClicked);

    layout->addWidget(m_toolbar);

    // ----- Filter -----
    m_filterEdit = new QLineEdit(container);
    m_filterEdit->setPlaceholderText(tr("Filtrar arquivos (ex: *.cpp)..."));
    m_filterEdit->setClearButtonEnabled(true);
    connect(m_filterEdit, &QLineEdit::textChanged,
            this, &FileBrowserPanel::onFilterChanged);
    layout->addWidget(m_filterEdit);

    // ----- Model -----
    m_model = new QFileSystemModel(this);
    m_model->setReadOnly(false);

    QSettings settings;
    const bool showHidden = settings.value(kSettingsKeyShowHidden, false).toBool();
    m_actShowHidden->setChecked(showHidden);

    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
    if (showHidden) filters |= QDir::Hidden;
    m_model->setFilter(filters);
    m_model->setNameFilterDisables(false);

    // ----- Tree -----
    m_tree = new QTreeView(container);
    m_tree->setModel(m_model);
    m_tree->setIndentation(14);
    m_tree->setUniformRowHeights(true);
    m_tree->setAnimated(true);
    m_tree->setSortingEnabled(true);
    m_tree->setHeaderHidden(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->installEventFilter(this);

    // Hide all but the Name column.
    m_tree->setColumnHidden(1, true);
    m_tree->setColumnHidden(2, true);
    m_tree->setColumnHidden(3, true);
    if (auto* hdr = m_tree->header()) {
        hdr->setStretchLastSection(true);
        hdr->setSectionResizeMode(0, QHeaderView::Stretch);
    }

    connect(m_tree, &QTreeView::doubleClicked, this, &FileBrowserPanel::onDoubleClicked);
    connect(m_tree, &QTreeView::customContextMenuRequested, this, &FileBrowserPanel::onCustomContextMenu);

    layout->addWidget(m_tree, 1);

    container->setLayout(layout);
    setWidget(container);

    // ----- Initial root -----
    QString initial = settings.value(kSettingsKeyRootPath).toString();
    if (initial.isEmpty() || !QFileInfo(initial).isDir()) {
        initial = QDir::currentPath();
    }
    setRootPath(initial);
}

void FileBrowserPanel::setRootPath(const QString& folder)
{
    QString target = folder;
    if (target.isEmpty()) {
        target = QDir::homePath();
    }

    const QFileInfo fi(target);
    if (!fi.exists() || !fi.isDir()) {
        target = QDir::homePath();
    }

    m_rootPath = QDir(target).absolutePath();

    if (m_model) {
        m_model->setRootPath(m_rootPath);
    }
    if (m_tree && m_model) {
        m_tree->setRootIndex(m_model->index(m_rootPath));
    }

    QSettings settings;
    settings.setValue(kSettingsKeyRootPath, m_rootPath);
}

QString FileBrowserPanel::rootPath() const
{
    return m_rootPath;
}

void FileBrowserPanel::setCurrentActiveFilePath(const QString& filePath)
{
    m_currentActiveFilePath = filePath;
}

void FileBrowserPanel::locateFile(const QString& filePath)
{
    if (filePath.isEmpty() || !m_model || !m_tree) return;

    const QFileInfo fi(filePath);
    if (!fi.exists()) return;

    // If file is outside current root path, adjust root to its folder or git root
    if (!m_rootPath.isEmpty() && !filePath.startsWith(m_rootPath)) {
        QDir dir = fi.dir();
        // Check if there is a git root up the hierarchy
        QDir checkDir = dir;
        while (!checkDir.isRoot()) {
            if (checkDir.exists(QStringLiteral(".git"))) {
                dir = checkDir;
                break;
            }
            if (!checkDir.cdUp()) break;
        }
        setRootPath(dir.absolutePath());
    }

    const QModelIndex idx = m_model->index(filePath);
    if (!idx.isValid()) {
        // Model might need a moment to index directory
        m_model->setRootPath(m_rootPath);
    }

    // Expand parents
    QModelIndex parentIdx = idx.parent();
    while (parentIdx.isValid() && parentIdx != m_tree->rootIndex()) {
        m_tree->expand(parentIdx);
        parentIdx = parentIdx.parent();
    }

    m_tree->setCurrentIndex(idx);
    m_tree->scrollTo(idx, QAbstractItemView::PositionAtCenter);
    if (auto* sel = m_tree->selectionModel()) {
        sel->select(idx, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
}

void FileBrowserPanel::onOpenFolderClicked()
{
    const QString chosen = QFileDialog::getExistingDirectory(
        this,
        tr("Abrir Pasta como Raiz"),
        m_rootPath.isEmpty() ? QDir::homePath() : m_rootPath);
    if (!chosen.isEmpty()) {
        setRootPath(chosen);
    }
}

void FileBrowserPanel::onUpClicked()
{
    if (m_rootPath.isEmpty()) return;
    QDir d(m_rootPath);
    if (d.cdUp()) {
        setRootPath(d.absolutePath());
    }
}

void FileBrowserPanel::onHomeClicked()
{
    setRootPath(QDir::homePath());
}

void FileBrowserPanel::onRefreshClicked()
{
    if (m_model && !m_rootPath.isEmpty()) {
        m_model->setRootPath(m_rootPath);
        if (m_tree) {
            m_tree->setRootIndex(m_model->index(m_rootPath));
        }
    }
}

void FileBrowserPanel::onLocateCurrentClicked()
{
    if (!m_currentActiveFilePath.isEmpty()) {
        locateFile(m_currentActiveFilePath);
    }
}

void FileBrowserPanel::onToggleHiddenClicked(bool checked)
{
    QDir::Filters filters = QDir::AllEntries | QDir::NoDotAndDotDot;
    if (checked) filters |= QDir::Hidden;

    if (m_model) {
        m_model->setFilter(filters);
    }
    QSettings settings;
    settings.setValue(kSettingsKeyShowHidden, checked);
}

void FileBrowserPanel::onFilterChanged(const QString& text)
{
    if (!m_model) return;
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        m_model->setNameFilters(QStringList());
    } else {
        m_model->setNameFilters(QStringList{trimmed});
    }
}

void FileBrowserPanel::onDoubleClicked(const QModelIndex& index)
{
    if (!index.isValid() || !m_model) return;
    if (m_model->isDir(index)) return;

    const QString path = m_model->filePath(index);
    if (!path.isEmpty()) {
        emit openFileRequested(path);
    }
}

QString FileBrowserPanel::selectedPath() const
{
    if (!m_tree || !m_model) return m_rootPath;
    const QModelIndex idx = m_tree->currentIndex();
    if (idx.isValid()) {
        return m_model->filePath(idx);
    }
    return m_rootPath;
}

QString FileBrowserPanel::selectedDirectory() const
{
    const QString path = selectedPath();
    if (path.isEmpty()) return m_rootPath;
    const QFileInfo fi(path);
    if (fi.isDir()) return path;
    return fi.dir().absolutePath();
}

void FileBrowserPanel::onCustomContextMenu(const QPoint& pos)
{
    const QModelIndex idx = m_tree->indexAt(pos);
    const QString path = idx.isValid() ? m_model->filePath(idx) : m_rootPath;
    const QFileInfo fi(path);
    const bool isDir = fi.isDir();

    QMenu menu(this);

    if (!isDir && idx.isValid()) {
        menu.addAction(tr("Abrir"), this, [this, path]() {
            emit openFileRequested(path);
        });
        menu.addAction(tr("Comparar com Git HEAD"), this, [this, path]() {
            emit compareWithHeadRequested(path);
        });
        menu.addSeparator();
    } else if (isDir && idx.isValid() && path != m_rootPath) {
        menu.addAction(tr("Definir como Raiz do Projeto"), this, [this, path]() {
            setRootPath(path);
        });
        menu.addSeparator();
    }

    menu.addAction(tr("Novo Arquivo..."), this, &FileBrowserPanel::onNewFile);
    menu.addAction(tr("Nova Pasta..."), this, &FileBrowserPanel::onNewFolder);
    menu.addSeparator();

    if (idx.isValid() && path != m_rootPath) {
        menu.addAction(tr("Renomear..."), this, &FileBrowserPanel::onRenameItem);
        menu.addAction(tr("Mover para a Lixeira"), this, &FileBrowserPanel::onDeleteItem);
        menu.addSeparator();
    }

    menu.addAction(tr("Copiar Caminho Absoluto"), this, &FileBrowserPanel::onCopyPath);
    menu.addAction(tr("Copiar Caminho Relativo"), this, &FileBrowserPanel::onCopyRelativePath);
    menu.addSeparator();

    menu.addAction(tr("Abrir no Terminal"), this, &FileBrowserPanel::onOpenInTerminal);
    menu.addAction(tr("Revelar no Gerenciador de Arquivos"), this, &FileBrowserPanel::onRevealInFileManager);

    menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

void FileBrowserPanel::onNewFile()
{
    const QString targetDir = selectedDirectory();
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Novo Arquivo"), tr("Nome do arquivo:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    const QString newFilePath = QDir(targetDir).filePath(name.trimmed());
    QFile file(newFilePath);
    if (file.exists()) {
        QMessageBox::warning(this, tr("Erro"), tr("O arquivo '%1' já existe.").arg(name));
        return;
    }

    if (file.open(QIODevice::WriteOnly)) {
        file.close();
        emit openFileRequested(newFilePath);
        locateFile(newFilePath);
    } else {
        QMessageBox::critical(this, tr("Erro"), tr("Não foi possível criar o arquivo:\n%1").arg(file.errorString()));
    }
}

void FileBrowserPanel::onNewFolder()
{
    const QString targetDir = selectedDirectory();
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Nova Pasta"), tr("Nome da pasta:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QDir dir(targetDir);
    if (!dir.mkdir(name.trimmed())) {
        QMessageBox::critical(this, tr("Erro"), tr("Não foi possível criar a pasta '%1'.").arg(name));
    }
}

void FileBrowserPanel::onRenameItem()
{
    const QString oldPath = selectedPath();
    if (oldPath.isEmpty() || oldPath == m_rootPath) return;

    const QFileInfo fi(oldPath);
    bool ok = false;
    const QString newName = QInputDialog::getText(
        this, tr("Renomear"), tr("Novo nome:"), QLineEdit::Normal, fi.fileName(), &ok);
    if (!ok || newName.trimmed().isEmpty() || newName.trimmed() == fi.fileName()) return;

    const QString newPath = fi.dir().filePath(newName.trimmed());
    if (QFile::exists(newPath)) {
        QMessageBox::warning(this, tr("Erro"), tr("Já existe um item com o nome '%1'.").arg(newName));
        return;
    }

    if (!QFile::rename(oldPath, newPath)) {
        QMessageBox::critical(this, tr("Erro"), tr("Falha ao renomear item."));
    }
}

void FileBrowserPanel::onDeleteItem()
{
    const QString path = selectedPath();
    if (path.isEmpty() || path == m_rootPath) return;

    const QFileInfo fi(path);
    const auto btn = QMessageBox::question(
        this,
        tr("Confirmar Exclusão"),
        tr("Deseja mover '%1' para a lixeira?").arg(fi.fileName()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    if (btn != QMessageBox::Yes) return;

    if (!QFile::moveToTrash(path)) {
        QMessageBox::critical(this, tr("Erro"), tr("Falha ao mover '%1' para a lixeira.").arg(fi.fileName()));
    }
}

void FileBrowserPanel::onCopyPath()
{
    const QString path = selectedPath();
    if (!path.isEmpty()) {
        QGuiApplication::clipboard()->setText(path);
    }
}

void FileBrowserPanel::onCopyRelativePath()
{
    const QString path = selectedPath();
    if (!path.isEmpty()) {
        const QString rel = QDir(m_rootPath).relativeFilePath(path);
        QGuiApplication::clipboard()->setText(rel);
    }
}

void FileBrowserPanel::onOpenInTerminal()
{
    const QString dir = selectedDirectory();
    emit openTerminalRequested(dir);
}

void FileBrowserPanel::onRevealInFileManager()
{
    const QString dir = selectedDirectory();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

bool FileBrowserPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_tree && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            const QModelIndex cur = m_tree->currentIndex();
            if (cur.isValid() && !m_model->isDir(cur)) {
                emit openFileRequested(m_model->filePath(cur));
                return true;
            }
        } else if (ke->key() == Qt::Key_Delete) {
            onDeleteItem();
            return true;
        }
    }
    return QDockWidget::eventFilter(watched, event);
}
