// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"
#include "ui_MainWindow.h"

#include "Application.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "icons/IconList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "ui/instanceview/InstanceView.h"
#include "ui/instanceview/InstanceProxyModel.h"

#include <QComboBox>
#include <QDragEnterEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QLocale>
#include <QMap>
#include <QStyle>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QTextDocument>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

namespace {
// Read cached components only. Painting a row must never reload a pack.
MinecraftInstance* instanceAt(const QModelIndex& index)
{
    return static_cast<MinecraftInstance*>(index.data(InstanceList::InstancePointerRole).value<void*>());
}

QString runtimeLabel(MinecraftInstance* instance)
{
    auto* profile = instance->getPackProfile();
    if (!profile)
        return {};
    QString version = profile->getComponentVersion("net.minecraft");
    for (const auto& loader : { "net.fabricmc.fabric-loader", "net.neoforged", "net.minecraftforge", "org.quiltmc.quilt-loader" }) {
        if (!profile->getComponentVersion(loader).isEmpty()) {
            static const QMap<QString, QString> names{ { "net.fabricmc.fabric-loader", "Fabric" }, { "net.neoforged", "NeoForge" },
                                                      { "net.minecraftforge", "Forge" }, { "org.quiltmc.quilt-loader", "Quilt" } };
            return version + "  ·  " + names.value(loader);
        }
    }
    return version;
}

bool pinned(MinecraftInstance* instance)
{
    return instance->settings()->get("StudioPinned").toBool();
}

class LibraryModel final : public QSortFilterProxyModel {
   public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    QString search;
    int section = 0;
    int order = 0;

    bool filterAcceptsRow(int row, const QModelIndex& parent) const override
    {
        const auto index = sourceModel()->index(row, 0, parent);
        auto* item = instanceAt(index);
        if (!item || (section == 1 && !pinned(item)) || (section == 2 && !item->isRunning()))
            return false;
        return search.isEmpty() || item->name().contains(search, Qt::CaseInsensitive) ||
               index.data(InstanceList::GroupRole).toString().contains(search, Qt::CaseInsensitive) ||
               runtimeLabel(item).contains(search, Qt::CaseInsensitive);
    }

    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override
    {
        auto* a = instanceAt(left);
        auto* b = instanceAt(right);
        if (!a || !b)
            return left.row() < right.row();
        if (pinned(a) != pinned(b))
            return pinned(a);
        if (order == 0 && a->lastLaunch() != b->lastLaunch())
            return a->lastLaunch() > b->lastLaunch();
        if (order == 2 && a->totalTimePlayed() != b->totalTimePlayed())
            return a->totalTimePlayed() > b->totalTimePlayed();
        return QString::localeAwareCompare(a->name(), b->name()) < 0;
    }
};

// A stepped landscape rendered at the window's device scale.
class Panorama final : public QWidget {
   public:
    using QWidget::QWidget;

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(rect(), 14, 14);
        p.setClipPath(path);
        const int w = width(), h = height();
        QLinearGradient sky(0, 0, 0, h);
        sky.setColorAt(0, QColor("#244863"));
        sky.setColorAt(1, QColor("#ffaf71"));
        p.fillRect(rect(), sky);
        p.fillRect(w * 7 / 10, h / 5, 32, 32, QColor("#ffe3a8"));
        const QColor layers[] = { QColor("#86647a"), QColor("#434360"), QColor("#20384b") };
        for (int n = 0; n < 3; ++n) {
            for (int x = 0; x < w; x += 8) {
                double wave = std::sin(x * .021 + n * 2) + .42 * std::cos(x * .058 + n);
                int y = 6 * int(h * (.47 + n * .16 + wave * .105) / 6);
                p.fillRect(x, y, 8, h - y, layers[n]);
                if (n == 2 && (x / 8) % 5 == 0) {
                    int top = y - 18 - (x % 3) * 5;
                    p.fillRect(x, top, 5, y - top, layers[n]);
                    p.fillRect(x - 5, top + 6, 15, 7, layers[n]);
                    p.fillRect(x - 10, top + 13, 25, 7, layers[n]);
                }
            }
        }
        QLinearGradient shade(0, 0, w, 0);
        shade.setColorAt(0, QColor("#12212f"));
        shade.setColorAt(.44, QColor("#ed12212f"));
        shade.setColorAt(.73, QColor("#3012212f"));
        shade.setColorAt(1, QColor("#b012212f"));
        p.fillRect(rect(), shade);
    }
};

class CardDelegate final : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return static_cast<QListView*>(parent())->gridSize();
    }
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        auto* item = instanceAt(index);
        if (!item)
            return;
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        const auto box = option.rect.adjusted(2, 3, -6, -5);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setBrush(QColor(selected ? "#1b383c" : hovered ? "#243242" : "#1a2533"));
        painter->setPen(QPen(QColor(selected ? "#65e0be" : "#2b394a"), selected ? 2 : 1));
        painter->drawRoundedRect(box, 10, 10);
        const int side = box.height() > 72 ? 48 : 34;
        index.data(Qt::DecorationRole).value<QIcon>().paint(painter, box.left() + 14, box.center().y() - side / 2, side, side);
        int x = box.left() + side + 27;
        int available = box.right() - x - 12;
        auto line = [&](int y, const QString& text, const char* color, bool bold) {
            QFont f = option.font;
            f.setBold(bold);
            painter->setFont(f);
            painter->setPen(QColor(color));
            painter->drawText(QRect(x, y, available, 22), Qt::AlignVCenter | Qt::AlignLeft,
                              painter->fontMetrics().elidedText(text, Qt::ElideRight, available));
        };
        int mid = box.center().y();
        line(mid - 22, item->name(), "#f2f6fb", true);
        QStringList details;
        if (item->isRunning())
            details << tr("Running");
        if (pinned(item))
            details << tr("Pinned");
        details << runtimeLabel(item) << index.data(InstanceList::GroupRole).toString();
        details.removeAll(QString());
        line(mid, details.join("  ·  "), item->isRunning() ? "#80ecc6" : "#a9bbcd", false);
        painter->restore();
    }
};

class Shelf final : public QListView {
   public:
    explicit Shelf(MainWindow* window) : QListView(window), owner(window)
    {
        setViewMode(QListView::IconMode);
        setMovement(QListView::Static);
        setResizeMode(QListView::Adjust);
        setWrapping(true);
        setUniformItemSizes(true);
        setEditTriggers(NoEditTriggers);
        setVerticalScrollMode(ScrollPerPixel);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setMouseTracking(true);
        setAcceptDrops(true);
        setItemDelegate(new CardDelegate(this));
    }

    void arrange(bool compact)
    {
        rows = compact;
        int w = qMax(1, viewport()->width());
        int cols = rows ? 1 : qMax(1, w / 254);
        QSize cell(w / cols, rows ? 66 : 100);
        if (gridSize() != cell)
            setGridSize(cell);
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QListView::resizeEvent(event);
        arrange(rows);
    }

    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (event->mimeData()->hasUrls())
            event->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent* event) override
    {
        if (event->mimeData()->hasUrls())
            event->acceptProposedAction();
    }
    void dropEvent(QDropEvent* event) override
    {
        if (!event->mimeData()->hasUrls())
            return;
        event->acceptProposedAction();
        QTimer::singleShot(0, owner, [window = owner, urls = event->mimeData()->urls()] { window->processURLs(urls); });
    }

   private:
    MainWindow* owner;
    bool rows = false;
};
}  // namespace

void MainWindow::setupStudio()
{
    studio = new QWidget(ui->centralWidget);
    studio->setObjectName("studio");
    ui->horizontalLayout->addWidget(studio);
    studio->hide();
    studio->setStyleSheet(R"(
        QWidget#studio, QListView#shelf { background: #101822; border: none; color: #edf4fc; }
        #studio QLabel { background: transparent; color: #ecf4ff; border: none; }
        #studio QLabel#title { font-size: 24px; font-weight: bold; }
        #studio QLabel#sub { color: #b7cadd; }
        #studio QLabel#brand { color: #91efcf; font-weight: bold; letter-spacing: 1px; }
        #studio QLineEdit, #studio QComboBox, #studio QToolButton {
            background: #202d3d; color: #ecf4ff; border: 1px solid #304154;
            border-radius: 7px; padding: 7px 10px; min-height: 18px;
        }
        #studio QToolButton:hover, #studio QToolButton:checked { background: #31465c; }
        #studio QToolButton:disabled { color: #8293a7; }
        #studio QToolButton#play { background: #80efbd; color: #0a3026; font-weight: bold; padding: 12px 24px; }
        #studio QToolButton#play:hover { background: #a4ffd6; }
        #studio QToolButton#play:disabled { background: #8b9baf; }
        #studio QToolButton:focus, #studio QLineEdit:focus, #studio QComboBox:focus { border-color: #85eac6; }
    )");
    auto* layout = new QVBoxLayout(studio);
    layout->setContentsMargins(20, 15, 20, 12);
    layout->setSpacing(12);
    auto row = [layout] {
        auto* bar = new QHBoxLayout;
        bar->setSpacing(8);
        layout->addLayout(bar);
        return bar;
    };
    auto button = [](QHBoxLayout* bar, const QString& text, QAction* action = nullptr) {
        auto* b = new QToolButton;
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        if (action)
            b->setDefaultAction(action);
        if (!text.isEmpty())
            b->setText(text);
        b->setFocusPolicy(Qt::StrongFocus);
        bar->addWidget(b);
        return b;
    };
    auto* nav = row();
    auto* menuButton = button(nav, tr("Prism"));
    menuButton->setToolTip(tr("Launcher menu and Classic view"));
    auto* menu = new QMenu(this);
    menu->addActions(ui->menuBar->actions());
    menu->addSeparator();
    auto* mode = new QAction(tr("Studio library"), this);
    mode->setCheckable(true);
    mode->setShortcut(QKeySequence("Ctrl+Shift+L"));
    ui->viewMenu->addAction(mode);
    ui->mainToolBar->addAction(mode);
    addAction(mode);
    auto* classic = menu->addAction(tr("Switch to Classic"));
    connect(classic, &QAction::triggered, mode, &QAction::toggle);
    menuButton->setMenu(menu);
    menuButton->setIcon(APPLICATION->logo());
    menuButton->setPopupMode(QToolButton::InstantPopup);
    auto* search = new QLineEdit;
    search->setPlaceholderText(tr("Search instances, groups or versions"));
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(80);
    nav->addWidget(search, 1);
    auto* find = new QShortcut(QKeySequence::Find, studio);
    connect(find, &QShortcut::activated, search, [search] { search->setFocus(); search->selectAll(); });
    button(nav, tr("New"), ui->actionAddInstance);
    button(nav, {}, ui->actionSettings)->setToolButtonStyle(Qt::ToolButtonIconOnly);
    auto* account = button(nav, {}, ui->actionAccountsButton);
    account->setMaximumWidth(165);
    account->setPopupMode(QToolButton::InstantPopup);

    auto* banner = new Panorama;
    layout->addWidget(banner);
    auto* hero = new QHBoxLayout(banner);
    hero->setContentsMargins(22, 22, 24, 22);
    hero->setSpacing(18);
    auto* icon = new QLabel;
    hero->addWidget(icon);
    auto* info = new QVBoxLayout;
    hero->addLayout(info, 1);
    auto* eyebrow = new QLabel;
    eyebrow->setObjectName("brand");
    info->addWidget(eyebrow);
    auto* title = new QLabel;
    title->setTextFormat(Qt::PlainText);
    title->setObjectName("title");
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    info->addWidget(title);
    auto* details = new QLabel;
    details->setObjectName("sub");
    details->setTextFormat(Qt::PlainText);
    details->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    info->addWidget(details);
    auto* play = button(hero, {}, ui->actionLaunchInstance);
    play->setObjectName("play");
    play->setPopupMode(QToolButton::MenuButtonPopup);
    auto* console = button(hero, tr("Console"));
    console->setObjectName("play");

    auto* tools = row();
    auto* sections = new QComboBox;
    sections->addItems({ tr("All instances"), tr("Pinned"), tr("Running") });
    tools->addWidget(sections);
    auto* count = new QLabel;
    tools->addWidget(count);
    tools->addStretch();
    auto* sorting = new QComboBox;
    sorting->addItems({ tr("Recently played"), tr("Name"), tr("Most played") });
    tools->addWidget(sorting);
    auto* compact = button(tools, tr("List"));
    compact->setCheckable(true);

    auto* model = new LibraryModel(studio);
    model->setSourceModel(proxymodel);
    model->sort(0);
    auto* shelf = new Shelf(this);
    shelf->setAccessibleName(tr("Instances"));
    studioList = shelf;
    shelf->setObjectName("shelf");
    shelf->arrange(false);
    shelf->setModel(model);
    shelf->installEventFilter(this);
    layout->addWidget(shelf, 1);
    auto* empty = new QLabel;
    empty->setAlignment(Qt::AlignCenter);
    layout->addWidget(empty, 1);
    auto* actions = new QWidget;
    layout->addWidget(actions);
    auto* dock = new QHBoxLayout(actions);
    dock->setContentsMargins(0, 0, 0, 0);
    auto* pin = button(dock, tr("Pin"));
    dock->addStretch();
    auto open = [this](QToolButton* target, const QString& page) {
        connect(target, &QToolButton::clicked, this, [this, page] {
            if (m_selectedInstance && (m_selectedInstance->canEdit() || page == "console"))
                APPLICATION->showInstanceWindow(m_selectedInstance, page);
        });
    };
    open(console, "console");
    auto* mods = button(dock, tr("Mods"));
    auto* worlds = button(dock, tr("Worlds"));
    open(mods, "mods");
    open(worlds, "worlds");
    button(dock, tr("Edit"), ui->actionEditInstance);
    button(dock, tr("Folder"), ui->actionViewSelectedInstFolder);
    auto* more = button(dock, tr("More"));
    auto* options = new QMenu(this);
    options->addActions({ ui->actionRenameInstance, ui->actionChangeInstIcon, ui->actionChangeInstGroup,
                          ui->actionCopyInstance, ui->actionExportInstance, ui->actionCreateInstanceShortcut,
                          ui->actionKillInstance, ui->actionDeleteInstance });
    more->setMenu(options);
    more->setPopupMode(QToolButton::InstantPopup);
    shelf->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(shelf, &QWidget::customContextMenuRequested, this, [this, shelf, options](const QPoint& pos) {
        const auto index = shelf->indexAt(pos);
        if (!index.isValid())
            return;
        shelf->setCurrentIndex(index);
        setSelectedInstanceById(index.data(InstanceList::InstanceIDRole).toString());
        if (instanceAt(index) == m_selectedInstance)
            options->popup(shelf->viewport()->mapToGlobal(pos));
    });
    connect(shelf, &QListView::activated, this, &MainWindow::instanceActivated);
    // Qt also changes the current row during sorting and filtering. Only
    // forward deliberate navigation to the launcher's selection controller.
    connect(shelf->selectionModel(), &QItemSelectionModel::currentChanged, this, [this, shelf](const QModelIndex& index) {
        if (studioActive && shelf->hasFocus() && index.isValid())
            setSelectedInstanceById(index.data(InstanceList::InstanceIDRole).toString());
    });
    connect(shelf, &QListView::pressed, this, [this](const QModelIndex& index) {
        if (studioActive && index.isValid())
            setSelectedInstanceById(index.data(InstanceList::InstanceIDRole).toString());
    });
    connect(search, &QLineEdit::returnPressed, shelf, [shelf] { shelf->setFocus(); });
    connect(compact, &QToolButton::toggled, shelf, [shelf, compact](bool rows) {
        compact->setText(rows ? tr("Grid") : tr("List"));
        shelf->arrange(rows);
    });

    auto refresh = [=, this] {
        if (!studioActive)
            return;
        auto index = model->mapFromSource(view->currentIndex());
        if (!model->rowCount() && view->currentIndex().isValid()) {
            // Never leave a hidden instance targeted by menu actions or shortcuts.
            view->selectionModel()->clear();
        }
        if (!index.isValid() && model->rowCount() > 0) {
            index = model->index(0, 0);
            setSelectedInstanceById(index.data(InstanceList::InstanceIDRole).toString());
        }
        const QSignalBlocker guard(shelf->selectionModel());
        if (shelf->currentIndex() != index)
            shelf->setCurrentIndex(index);
        auto* item = instanceAt(index);
        const bool valid = item && item == m_selectedInstance;
        count->setText(QString::number(model->rowCount()));
        empty->setVisible(!valid);
        shelf->setVisible(valid);
        actions->setVisible(valid);
        play->setVisible(valid && !item->isRunning());
        console->setVisible(valid && item->isRunning());
        icon->setVisible(valid);
        if (!valid) {
            bool first = proxymodel->rowCount() == 0;
            eyebrow->setText(tr("LIBRARY"));
            title->setText(first ? tr("Create your first instance") : tr("No matching instances"));
            details->setText(first ? tr("Use New to install Minecraft or import a pack.") : tr("Try a different search or collection."));
            empty->setText(first ? tr("Your library is empty") : tr("No results"));
            return;
        }
        mods->setEnabled(item->canEdit());
        worlds->setEnabled(item->canEdit());
        pin->setText(pinned(item) ? tr("Unpin") : tr("Pin"));
        icon->setPixmap(APPLICATION->icons()->getIcon(item->iconKey()).pixmap(68, 68));
        eyebrow->setText(item->isRunning() ? tr("NOW PLAYING") : pinned(item) ? tr("PINNED") : tr("SELECTED INSTANCE"));
        title->setText(item->name());
        title->setToolTip(Qt::convertFromPlainText(item->name()));
        QStringList meta{ runtimeLabel(item) };
        if (item->settings()->get("ShowGameTime").toBool() && item->lastLaunch() > 0) {
            meta << QLocale().toString(QDateTime::fromMSecsSinceEpoch(item->lastLaunch()).date(), QLocale::ShortFormat);
            meta << Time::prettifyDuration(item->totalTimePlayed(), APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool());
        }
        meta.removeAll(QString());
        details->setText(meta.join("   /   "));
        details->setToolTip(Qt::convertFromPlainText(details->text()));
        shelf->viewport()->update();
    };
    auto filter = [=] {
        model->search = search->text().trimmed();
        model->section = sections->currentIndex();
        model->order = sorting->currentIndex();
        model->invalidate();
        refresh();
    };
    connect(search, &QLineEdit::textChanged, this, filter);
    connect(sections, &QComboBox::currentIndexChanged, this, filter);
    connect(sorting, &QComboBox::currentIndexChanged, this, filter);
    connect(pin, &QToolButton::clicked, this, [this, filter] {
        if (m_selectedInstance) {
            m_selectedInstance->settings()->set("StudioPinned", !pinned(m_selectedInstance));
            filter();
        }
    });
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, refresh, Qt::QueuedConnection);
    connect(model, &QAbstractItemModel::rowsInserted, this, refresh, Qt::QueuedConnection);
    connect(model, &QAbstractItemModel::rowsRemoved, this, refresh, Qt::QueuedConnection);
    connect(model, &QAbstractItemModel::modelReset, this, refresh, Qt::QueuedConnection);
    connect(model, &QAbstractItemModel::dataChanged, this, refresh, Qt::QueuedConnection);
    connect(APPLICATION->icons(), &IconList::iconUpdated, this, refresh);
    connect(APPLICATION, &Application::globalSettingsApplied, this, refresh);
    connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, this, [=, this](const QString& id) {
        if (studioActive) {
            sections->setCurrentIndex(0);
            search->clear();
            setSelectedInstanceById(id);
            refresh();
        }
    });
    auto watch = [this, filter](const QModelIndex&, int first, int last) {
        auto* instances = APPLICATION->instances();
        for (int i = first; i <= last; ++i) {
            if (auto* item = instanceAt(instances->index(i, 0)))
                connect(item, &BaseInstance::runningStatusChanged, this, filter, Qt::QueuedConnection);
        }
    };
    connect(APPLICATION->instances(), &QAbstractItemModel::rowsInserted, this, watch);
    watch({}, 0, APPLICATION->instances()->rowCount() - 1);
    connect(mode, &QAction::toggled, this, [=, this](bool enabled) {
        ui->instanceToolBar->toggleViewAction()->setVisible(!enabled);
        ui->newsToolBar->toggleViewAction()->setVisible(!enabled);
        ui->actionToggleStatusBar->setVisible(!enabled);
        ui->actionLockToolbars->setVisible(!enabled);
        studioActive = enabled;
        APPLICATION->settings()->set("StudioLibrary", enabled);
        if (enabled) {
            classicState = saveState();
            ui->mainToolBar->hide();
            ui->instanceToolBar->hide();
            ui->newsToolBar->hide();
            ui->menuBar->setVisible(ui->menuBar->isNativeMenuBar());
            statusBar()->hide();
            view->hide();
            studio->show();
            filter();
            shelf->setFocus();
        } else {
            studio->hide();
            view->show();
            restoreState(classicState);
            updateMainToolBar();
            statusBar()->setVisible(ui->actionToggleStatusBar->isChecked());
            view->setFocus();
        }
    });
    mode->setChecked(APPLICATION->settings()->get("StudioLibrary").toBool());
}
