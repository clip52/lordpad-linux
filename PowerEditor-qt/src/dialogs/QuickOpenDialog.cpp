#include "QuickOpenDialog.h"

#include <QApplication>
#include <QDialog>
#include <QLineEdit>
#include <QListView>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QFont>
#include <QPainter>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QFileIconProvider>
#include <QProcess>
#include <QStandardPaths>
#include <QSet>
#include <limits>

namespace {

constexpr int kRoleFullPath     = Qt::UserRole + 1;
constexpr int kRoleFileName     = Qt::UserRole + 2;
constexpr int kRoleRelativePath = Qt::UserRole + 3;
constexpr int kRoleScore        = Qt::UserRole + 4;
constexpr int kRoleIsOpen       = Qt::UserRole + 5;
constexpr int kRoleIsRecent     = Qt::UserRole + 6;

// Fuzzy subsequence match scoring algorithm
int fuzzyScore(const QString& query, const QString& target)
{
    if (query.isEmpty()) return 0;

    const QString q = query.toLower();
    const QString t = target.toLower();

    int score = 0;
    int qi = 0;
    int lastMatchPos = -2;

    for (int ti = 0; ti < t.size() && qi < q.size(); ++ti) {
        if (t[ti] == q[qi]) {
            if (ti == lastMatchPos + 1) {
                score += 3; // Contiguous bonus
            } else {
                score -= 1; // Gap penalty
            }
            if (ti == 0 || t[ti - 1] == '/' || t[ti - 1] == '_' || t[ti - 1] == '-' || t[ti - 1] == '.') {
                score += 4; // Word boundary bonus
            }
            lastMatchPos = ti;
            ++qi;
        }
    }

    if (qi < q.size()) {
        return std::numeric_limits<int>::min();
    }
    return score;
}

class QuickOpenDelegate : public QStyledItemDelegate {
public:
    explicit QuickOpenDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();

        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        // Background
        const QWidget* widget = opt.widget;
        QStyle* style = widget ? widget->style() : QApplication::style();
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, widget);

        const QRect rect = opt.rect.adjusted(6, 4, -6, -4);
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        const QString fileName = index.data(kRoleFileName).toString();
        const QString relativePath = index.data(kRoleRelativePath).toString();
        const bool isOpen = index.data(kRoleIsOpen).toBool();
        const bool isRecent = index.data(kRoleIsRecent).toBool();

        // Icon
        const int iconSize = 20;
        const int iconY = rect.top() + (rect.height() - iconSize) / 2;
        QRect iconRect(rect.left(), iconY, iconSize, iconSize);
        if (!icon.isNull()) {
            icon.paint(painter, iconRect);
        }

        const int textLeft = iconRect.right() + 8;
        const int availableWidth = rect.right() - textLeft;

        // Line 1: File name + badge
        QFont nameFont = opt.font;
        nameFont.setBold(true);
        painter->setFont(nameFont);

        const QPalette::ColorGroup cg = (opt.state & QStyle::State_Enabled)
            ? ((opt.state & QStyle::State_Active) ? QPalette::Active : QPalette::Inactive)
            : QPalette::Disabled;
        const QColor textCol = (opt.state & QStyle::State_Selected)
            ? opt.palette.color(cg, QPalette::HighlightedText)
            : opt.palette.color(cg, QPalette::Text);

        painter->setPen(textCol);
        QRect nameRect(textLeft, rect.top() + 1, availableWidth, opt.fontMetrics.height());
        painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, fileName);

        // Badge if open or recent
        if (isOpen || isRecent) {
            const QString badge = isOpen ? QStringLiteral("[Aberto]") : QStringLiteral("[Recente]");
            QFont badgeFont = opt.font;
            badgeFont.setPointSize(qMax(8, opt.font.pointSize() - 2));
            painter->setFont(badgeFont);
            QColor badgeCol = (opt.state & QStyle::State_Selected)
                ? textCol
                : (isOpen ? QColor("#50FA7B") : opt.palette.color(cg, QPalette::PlaceholderText));
            painter->setPen(badgeCol);
            const int nameWidth = opt.fontMetrics.horizontalAdvance(fileName) + 8;
            QRect badgeRect(textLeft + nameWidth, rect.top() + 1, availableWidth - nameWidth, opt.fontMetrics.height());
            painter->drawText(badgeRect, Qt::AlignLeft | Qt::AlignVCenter, badge);
        }

        // Line 2: Relative path
        QFont pathFont = opt.font;
        pathFont.setPointSize(qMax(8, opt.font.pointSize() - 1));
        painter->setFont(pathFont);
        QColor pathCol = (opt.state & QStyle::State_Selected)
            ? textCol
            : opt.palette.color(cg, QPalette::PlaceholderText);
        painter->setPen(pathCol);

        QRect pathRect(textLeft, rect.top() + opt.fontMetrics.height() + 3, availableWidth, QFontMetrics(pathFont).height());
        const QString elidedPath = QFontMetrics(pathFont).elidedText(relativePath, Qt::ElideMiddle, availableWidth);
        painter->drawText(pathRect, Qt::AlignLeft | Qt::AlignVCenter, elidedPath);

        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        Q_UNUSED(index);
        const int h = option.fontMetrics.height() * 2 + 10;
        return QSize(200, qMax(42, h));
    }
};

} // namespace

class QuickOpenFilterProxy : public QSortFilterProxyModel {
public:
    explicit QuickOpenFilterProxy(QObject* parent = nullptr)
        : QSortFilterProxyModel(parent)
    {
        setDynamicSortFilter(true);
    }

    void setQuery(const QString& q)
    {
        QString raw = q.trimmed();
        int colonIdx = raw.lastIndexOf(':');
        if (colonIdx >= 0) {
            bool ok = false;
            int line = raw.mid(colonIdx + 1).toInt(&ok);
            if (ok) {
                m_targetLine = line;
                raw = raw.left(colonIdx).trimmed();
            } else {
                m_targetLine = 0;
            }
        } else {
            m_targetLine = 0;
        }

        m_query = raw;
        invalidate();
        sort(0, Qt::DescendingOrder);
    }

    int targetLine() const { return m_targetLine; }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        if (m_query.isEmpty()) return true;

        const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
        const QString fileName = idx.data(kRoleFileName).toString();
        const QString relPath  = idx.data(kRoleRelativePath).toString();

        const int scoreName = fuzzyScore(m_query, fileName);
        const int scorePath = fuzzyScore(m_query, relPath);

        const int best = qMax(scoreName >= 0 ? scoreName + 1000 : std::numeric_limits<int>::min(),
                              scorePath);

        if (best > std::numeric_limits<int>::min()) {
            sourceModel()->setData(idx, best, kRoleScore);
            return true;
        }
        return false;
    }

    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override
    {
        if (m_query.isEmpty()) {
            const bool leftOpen = left.data(kRoleIsOpen).toBool();
            const bool rightOpen = right.data(kRoleIsOpen).toBool();
            if (leftOpen != rightOpen) return !leftOpen;

            const bool leftRec = left.data(kRoleIsRecent).toBool();
            const bool rightRec = right.data(kRoleIsRecent).toBool();
            if (leftRec != rightRec) return !leftRec;

            return left.data(kRoleFileName).toString().localeAwareCompare(right.data(kRoleFileName).toString()) > 0;
        }

        const int leftScore  = left.data(kRoleScore).toInt();
        const int rightScore = right.data(kRoleScore).toInt();
        if (leftScore != rightScore) {
            return leftScore < rightScore;
        }
        return left.data(kRoleFileName).toString().localeAwareCompare(right.data(kRoleFileName).toString()) > 0;
    }

private:
    QString m_query;
    int     m_targetLine = 0;
};

QuickOpenDialog::QuickOpenDialog(QWidget* parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
{
    setWindowModality(Qt::ApplicationModal);
    setModal(true);
    resize(640, 420);

    setStyleSheet(QStringLiteral(
        "QuickOpenDialog { border: 1px solid palette(mid); border-radius: 6px; background: palette(window); }"
        "QLineEdit { border: 1px solid palette(mid); border-radius: 4px; padding: 6px 10px; }"
    ));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Localizar arquivo por nome (use / para caminhos e :linha para ir direto)..."));
    m_search->setClearButtonEnabled(true);
    QFont searchFont = m_search->font();
    searchFont.setPointSize(11);
    m_search->setFont(searchFont);
    m_search->installEventFilter(this);
    layout->addWidget(m_search);

    m_list = new QListView(this);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_list->setUniformItemSizes(true);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->setItemDelegate(new QuickOpenDelegate(this));
    layout->addWidget(m_list, 1);

    m_model = new QStandardItemModel(this);
    m_proxy = new QuickOpenFilterProxy(this);
    m_proxy->setSourceModel(m_model);
    m_list->setModel(m_proxy);

    connect(m_search, &QLineEdit::textChanged, this, &QuickOpenDialog::onSearchTextChanged);
    connect(m_list, &QListView::activated, this, &QuickOpenDialog::onItemActivated);
    connect(m_list, &QListView::clicked, this, &QuickOpenDialog::onItemActivated);
}

void QuickOpenDialog::present(const QString& rootPath,
                             const QStringList& openTabs,
                             const QStringList& recentFiles)
{
    m_rootPath = rootPath.isEmpty() ? QDir::currentPath() : rootPath;
    scanProjectFiles(m_rootPath, openTabs, recentFiles);

    if (QWidget* p = parentWidget()) {
        const QRect pg = p->geometry();
        QRect g = geometry();
        g.moveCenter(pg.center());
        g.moveTop(pg.top() + qMax(40, pg.height() / 7));
        setGeometry(g);
    }

    m_search->clear();
    m_proxy->setQuery(QString());
    if (m_proxy->rowCount() > 0) {
        m_list->setCurrentIndex(m_proxy->index(0, 0));
    }

    show();
    raise();
    activateWindow();
    m_search->setFocus(Qt::ActiveWindowFocusReason);
}

void QuickOpenDialog::scanProjectFiles(const QString& rootPath,
                                      const QStringList& openTabs,
                                      const QStringList& recentFiles)
{
    m_model->clear();
    QSet<QString> seenPaths;
    QFileIconProvider iconProvider;

    auto addItem = [&](const QString& fullPath, bool isOpen, bool isRecent) {
        if (fullPath.isEmpty() || seenPaths.contains(fullPath)) return;
        const QFileInfo fi(fullPath);
        if (!fi.exists() || fi.isDir()) return;

        seenPaths.insert(fullPath);
        QString relPath = QDir(rootPath).relativeFilePath(fullPath);
        if (relPath.startsWith(QStringLiteral("./"))) relPath.remove(0, 2);

        auto* item = new QStandardItem(fi.fileName());
        item->setIcon(iconProvider.icon(fi));
        item->setData(fullPath, kRoleFullPath);
        item->setData(fi.fileName(), kRoleFileName);
        item->setData(relPath, kRoleRelativePath);
        item->setData(0, kRoleScore);
        item->setData(isOpen, kRoleIsOpen);
        item->setData(isRecent, kRoleIsRecent);
        m_model->appendRow(item);
    };

    // 1. Open tabs
    for (const QString& p : openTabs) {
        addItem(p, true, false);
    }

    // 2. Recent files
    for (const QString& p : recentFiles) {
        addItem(p, false, true);
    }

    // 3. Project files
    bool scanned = false;

    // Fast-path 3a: git ls-files if inside a git repository
    if (QFile::exists(rootPath + QStringLiteral("/.git"))) {
        QProcess gitProc;
        gitProc.setWorkingDirectory(rootPath);
        gitProc.start(QStringLiteral("git"), {QStringLiteral("ls-files")});
        if (gitProc.waitForFinished(1000) && gitProc.exitCode() == 0) {
            const QString output = QString::fromUtf8(gitProc.readAllStandardOutput());
            const QStringList lines = output.split('\n', Qt::SkipEmptyParts);
            for (const QString& rel : lines) {
                const QString full = QDir(rootPath).absoluteFilePath(rel.trimmed());
                addItem(full, false, false);
                if (m_model->rowCount() >= 8000) break;
            }
            scanned = true;
        }
    }

    // Fast-path 3b: rg --files if ripgrep available
    if (!scanned) {
        const QString rg = QStandardPaths::findExecutable(QStringLiteral("rg"));
        if (!rg.isEmpty()) {
            QProcess rgProc;
            rgProc.setWorkingDirectory(rootPath);
            rgProc.start(rg, {QStringLiteral("--files"), QStringLiteral("--max-filesize"), QStringLiteral("20M")});
            if (rgProc.waitForFinished(1500) && rgProc.exitCode() == 0) {
                const QString output = QString::fromUtf8(rgProc.readAllStandardOutput());
                const QStringList lines = output.split('\n', Qt::SkipEmptyParts);
                for (const QString& rel : lines) {
                    const QString full = QDir(rootPath).absoluteFilePath(rel.trimmed());
                    addItem(full, false, false);
                    if (m_model->rowCount() >= 8000) break;
                }
                scanned = true;
            }
        }
    }

    // Fallback 3c: QDirIterator
    if (!scanned) {
        const QStringList skipDirs = {
            QStringLiteral(".git"), QStringLiteral(".svn"), QStringLiteral(".hg"),
            QStringLiteral("node_modules"), QStringLiteral("build"), QStringLiteral("build-asan"),
            QStringLiteral("__pycache__"), QStringLiteral(".cache"), QStringLiteral(".venv"),
            QStringLiteral("venv"), QStringLiteral("target"), QStringLiteral("dist")
        };

        QDirIterator it(rootPath, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        int count = 0;
        while (it.hasNext() && count < 5000) {
            const QString path = it.next();
            bool skip = false;
            for (const QString& s : skipDirs) {
                if (path.contains(QStringLiteral("/") + s + QStringLiteral("/"))) {
                    skip = true;
                    break;
                }
            }
            if (!skip) {
                addItem(path, false, false);
                ++count;
            }
        }
    }

    m_proxy->sort(0, Qt::DescendingOrder);
}

bool QuickOpenDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        switch (ke->key()) {
            case Qt::Key_Down:
                moveSelection(1);
                return true;
            case Qt::Key_Up:
                moveSelection(-1);
                return true;
            case Qt::Key_PageDown:
                moveSelection(8);
                return true;
            case Qt::Key_PageUp:
                moveSelection(-8);
                return true;
            case Qt::Key_Return:
            case Qt::Key_Enter:
                triggerSelected();
                return true;
            case Qt::Key_Escape:
                reject();
                return true;
            default:
                break;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void QuickOpenDialog::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        triggerSelected();
        return;
    }
    QDialog::keyPressEvent(event);
}

void QuickOpenDialog::onSearchTextChanged(const QString& text)
{
    m_proxy->setQuery(text);
    if (m_proxy->rowCount() > 0) {
        m_list->setCurrentIndex(m_proxy->index(0, 0));
    }
}

void QuickOpenDialog::onItemActivated()
{
    triggerSelected();
}

void QuickOpenDialog::triggerSelected()
{
    const int targetLine = m_proxy->targetLine();
    const QModelIndex cur = m_list->currentIndex();
    if (!cur.isValid()) {
        if (m_proxy->rowCount() > 0) {
            const QModelIndex first = m_proxy->index(0, 0);
            const QString path = first.data(kRoleFullPath).toString();
            if (!path.isEmpty()) {
                accept();
                if (targetLine > 0) {
                    emit fileLineSelected(path, targetLine);
                } else {
                    emit fileSelected(path);
                }
            }
        }
        return;
    }

    const QString path = cur.data(kRoleFullPath).toString();
    if (!path.isEmpty()) {
        accept();
        if (targetLine > 0) {
            emit fileLineSelected(path, targetLine);
        } else {
            emit fileSelected(path);
        }
    }
}

void QuickOpenDialog::moveSelection(int delta)
{
    const int count = m_proxy->rowCount();
    if (count == 0) return;

    int current = m_list->currentIndex().row();
    if (current < 0) current = 0;

    int next = qBound(0, current + delta, count - 1);
    const QModelIndex nextIdx = m_proxy->index(next, 0);
    m_list->setCurrentIndex(nextIdx);
    m_list->scrollTo(nextIdx, QAbstractItemView::EnsureVisible);
}
