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

#include "BuildConfig.h"
#include "meta/Index.h"
#include "meta/VersionList.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "minecraft/auth/AccountList.h"
#include <QCursor>
#include <QDir>
#include <QToolBar>
#include <QMenuBar>
#include <QQmlError>
#include <QDragEnterEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScopedValueRollback>
#include <QStatusBar>
#include <QUrlQuery>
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

class GroveView final : public QQuickWidget {
   public:
    using QQuickWidget::QQuickWidget;
    Task::Ptr loading;
    int request = 0;
    bool busy = false;

    void dragEnterEvent(QDragEnterEvent* e) override
    {
        if (e->mimeData()->hasUrls())
            e->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent* e) override
    {
        if (e->mimeData()->hasUrls())
            e->acceptProposedAction();
    }
    void dropEvent(QDropEvent* e) override
    {
        if (e->mimeData()->hasUrls()) {
            e->acceptProposedAction();
            auto* window = static_cast<MainWindow*>(this->window());
            QTimer::singleShot(0, window, [window, urls = e->mimeData()->urls()] { window->processURLs(urls); });
        }
    }
};

class GroveIcons final : public QQuickImageProvider {
   public:
    GroveIcons() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requested) override
    {
        auto pix = APPLICATION->icons()->getIcon(QUrl::fromPercentEncoding(id.toUtf8())).pixmap(requested.isValid() ? requested : QSize(96, 96));
        if (size)
            *size = pix.size();
        return pix;
    }
};
const QStringList preferences = { "LaunchMaximized", "ShowConsole", "ShowConsoleOnError", "EditInstanceOnDoubleClick", "ShowGameTime" };
}  // namespace

void MainWindow::setupStudio()
{
    Q_INIT_RESOURCE(grove);
    auto* quick = new GroveView(ui->centralWidget);
    quick->setResizeMode(QQuickWidget::SizeRootObjectToView);
    quick->setClearColor(QColor("#101115"));
    quick->engine()->addImageProvider("grove", new GroveIcons);
    quick->setSource(QUrl("qrc:/grove/Home.qml"));
    if (quick->status() != QQuickWidget::Ready || !quick->rootObject()) {
        qWarning() << quick->errors();
        quick->deleteLater();
        return;
    }
    studio = quick;
    studio->hide();
    studio->setAcceptDrops(true);
    ui->horizontalLayout->addWidget(studio);
    connect(quick->rootObject(), SIGNAL(command(QString,QString)), this, SLOT(groveCommand(QString,QString)), Qt::QueuedConnection);

    auto* mode = new QAction(tr("Grove"), this);
    mode->setObjectName("groveMode");
    mode->setCheckable(true);
    mode->setShortcut(QKeySequence("Ctrl+Shift+L"));
    ui->viewMenu->addAction(mode);
    ui->mainToolBar->addAction(mode);
    addAction(mode);
    auto* commands = new QMenu(this);
    commands->setObjectName("groveTools");
    commands->addActions(ui->menuBar->actions());
    commands->addSeparator();
    commands->addAction(tr("Switch to Classic"), mode, &QAction::toggle);
    auto* options = new QMenu(this);
    options->setObjectName("groveOptions");
    options->addActions({ ui->actionLaunchInstance, ui->actionEditInstance, ui->actionViewSelectedInstFolder, ui->actionRenameInstance,
                          ui->actionChangeInstIcon, ui->actionChangeInstGroup, ui->actionCopyInstance, ui->actionExportInstance,
                          ui->actionCreateInstanceShortcut, ui->actionKillInstance, ui->actionDeleteInstance });

    auto* timer = new QTimer(quick);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, &MainWindow::syncGrove);
    auto refresh = [timer] { timer->start(0); };
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, refresh);
    connect(proxymodel, &QAbstractItemModel::rowsInserted, this, refresh);
    connect(proxymodel, &QAbstractItemModel::rowsRemoved, this, refresh);
    connect(proxymodel, &QAbstractItemModel::modelReset, this, refresh);
    connect(proxymodel, &QAbstractItemModel::dataChanged, this, refresh);
    connect(APPLICATION->icons(), &IconList::iconUpdated, this, refresh);
    connect(APPLICATION, &Application::globalSettingsApplied, this, refresh);
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, refresh);
    connect(APPLICATION->accounts(), &AccountList::listChanged, this, refresh);
    connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, quick, [this, quick, refresh](const QString&) {
        if (studioActive) {
            refresh();
            quick->rootObject()->setProperty("route", "library");
        }
    });
    auto watch = [this, refresh](const QModelIndex&, int first, int last) {
        for (int i = first; i <= last; ++i) {
            if (auto* item = instanceAt(APPLICATION->instances()->index(i, 0)))
                connect(item, &BaseInstance::runningStatusChanged, this, refresh);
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
            setWindowTitle("Grove");
            setWindowIcon(QIcon(":/grove/Mark.svg"));
            studio->setMinimumSize(760, 510);
            syncGrove();
            studio->setFocus();
        } else {
            studio->hide();
            view->show();
            setWindowTitle(APPLICATION->applicationDisplayName());
            setWindowIcon(APPLICATION->logo());
            restoreState(classicState);
            updateMainToolBar();
            statusBar()->setVisible(ui->actionToggleStatusBar->isChecked());
            view->setFocus();
        }
    });
    mode->setChecked(APPLICATION->settings()->get("StudioLibrary").toBool());
}

void MainWindow::syncGrove()
{
    if (!studioActive)
        return;
    auto* root = static_cast<GroveView*>(studio)->rootObject();
    QVariantList items;
    for (int row = 0; row < proxymodel->rowCount(); ++row) {
        auto idx = proxymodel->index(row, 0);
        auto* inst = instanceAt(idx);
        if (!inst)
            continue;
        bool show = inst->settings()->get("ShowGameTime").toBool();
        auto last = inst->lastLaunch();
        QString duration = show && inst->totalTimePlayed() > 0
                               ? Time::prettifyDuration(inst->totalTimePlayed(), APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool())
                               : QString();
        items.append(QVariantMap{ { "key", inst->id() }, { "name", inst->name() }, { "version", runtimeLabel(inst) },
                                  { "icon", "image://grove/" + QString::fromLatin1(QUrl::toPercentEncoding(inst->iconKey())) },
                                  { "group", idx.data(InstanceList::GroupRole) }, { "pinned", inst->settings()->get("StudioPinned").toBool() },
                                  { "running", inst->isRunning() }, { "playable", inst->canLaunch() }, { "editable", inst->canEdit() },
                                  { "played", duration }, { "last", last }, { "seconds", qint64(inst->totalTimePlayed()) },
                                  { "date", show && last > 0 ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(last).date(), QLocale::ShortFormat) : QString() } });
    }
    auto account = APPLICATION->accounts()->defaultAccount();
    root->setProperty("accountName", account ? account->displayName() : QString());
    root->setProperty("items", items);
    root->setProperty("selectedKey", m_selectedInstance ? m_selectedInstance->id() : QString());
    QVariantMap prefs;
    for (const auto& key : preferences)
        prefs.insert(key, APPLICATION->settings()->get(key).toBool());
    root->setProperty("prefs", prefs);
}

void MainWindow::groveCommand(QString verb, QString arg)
{
    auto* quick = static_cast<GroveView*>(studio);
    if (!studioActive || quick->busy)
        return;
    QScopedValueRollback<bool> guard(quick->busy, true);
    auto* root = quick->rootObject();
    if (verb == "versions") {
        if (quick->loading)
            return;
        auto list = APPLICATION->metadataIndex()->get("net.minecraft");
        quick->loading = list->getLoadTask();
        connect(quick->loading.get(), &Task::finished, quick, [list, quick, root] {
            QVariantList versions;
            for (const auto& v : list->versions()) {
                if (v->type() == "release" || v->type() == "snapshot")
                    versions.append(QVariantMap{ { "name", v->descriptor() }, { "kind", v->type() } });
            }
            root->setProperty("versions", versions);
            root->setProperty("loadingVersions", false);
            quick->loading.reset();
        });
        if (!quick->loading->isRunning())
            quick->loading->start();
        return;
    }
    if (verb == "create") {
        auto list = APPLICATION->metadataIndex()->get("net.minecraft");
        if (!list->hasVersion(arg))
            return;
        auto* task = new VanillaCreationTask(list->getVersion(arg));
        QString name = root->property("customName").toString().trimmed().left(128);
        task->setName(name.isEmpty() ? arg : name);
        task->setOriginalName(arg, {});
        task->setTargetDir(QDir(APPLICATION->settings()->get("InstanceDir").toString()).absolutePath());
        task->setIcon("default");
        instanceFromInstanceTask(task);
    } else if (verb == "search") {
        const int sequence = ++quick->request;
        QUrl url(BuildConfig.MODRINTH_PROD_URL + "/search");
        QUrlQuery query;
        query.addQueryItem("limit", "24");
        query.addQueryItem("index", "downloads");
        query.addQueryItem("facets", R"([["project_type:modpack"]])");
        query.addQueryItem("query", QString::fromLatin1(QUrl::toPercentEncoding(arg.trimmed().left(90))));
        url.setQuery(query);
        QNetworkRequest request(url);
        request.setTransferTimeout(15000);
        request.setRawHeader("User-Agent", APPLICATION->getUserAgent().toUtf8());
        auto* reply = APPLICATION->network()->get(request);
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
        connect(reply, &QNetworkReply::finished, quick, [reply, sequence, root, quick] {
            if (sequence != quick->request)
                return;
            auto result = QJsonDocument::fromJson(reply->readAll()).object();
            QVariantList packs;
            for (const auto& hit : result.value("hits").toArray()) {
                auto pack = hit.toObject();
                QUrl image(pack.value("icon_url").toString());
                if (image.scheme() != "https" || image.host() != "cdn.modrinth.com")
                    pack.remove("icon_url");
                packs.append(pack.toVariantMap());
            }
            root->setProperty("packs", packs);
            root->setProperty("searchError", reply->error() != QNetworkReply::NoError || !result.contains("hits"));
            root->setProperty("searching", false);
        });
        return;
    } else if (verb == "pack") {
        addInstance("modrinth://modpack/" + arg, { { "pack_id", arg } });
    } else if (verb == "source") {
        addInstance({}, { { "groveSource", arg } });
    } else if (verb == "pref" && preferences.contains(arg)) {
        APPLICATION->settings()->set(arg, !APPLICATION->settings()->get(arg).toBool());
    } else if (verb == "settings") {
        ui->actionSettings->trigger();
    } else if (verb == "accounts") {
        ui->actionManageAccounts->trigger();
    } else if (verb == "profiles") {
        ui->actionAccountsButton->menu()->popup(QCursor::pos());
    } else if (verb == "tools") {
        findChild<QMenu*>("groveTools")->popup(QCursor::pos());
    } else if (verb == "classic") {
        findChild<QAction*>("groveMode")->toggle();
    } else if (verb == "folderRoot") {
        ui->actionViewInstanceFolder->trigger();
    } else if (verb == "refresh") {
        refreshInstances();
    } else {
        auto* inst = APPLICATION->instances()->getInstanceById(arg);
        if (!inst)
            return;
        setSelectedInstanceById(arg);
        if (m_selectedInstance != inst)
            return;
        if (verb == "play" && inst->canLaunch())
            ui->actionLaunchInstance->trigger();
        else if (verb == "activate")
            instanceActivated(view->currentIndex());
        else if (verb == "options")
            findChild<QMenu*>("groveOptions")->popup(QCursor::pos());
        else if (verb == "folder")
            ui->actionViewSelectedInstFolder->trigger();
        else if (verb == "pin")
            inst->settings()->set("StudioPinned", !inst->settings()->get("StudioPinned").toBool());
        else if (verb == "rename")
            ui->actionRenameInstance->trigger();
        else if (verb == "icon")
            ui->actionChangeInstIcon->trigger();
        else if (verb == "console" || (inst->canEdit() && QStringList{ "mods", "worlds", "version", "resourcepacks", "shaderpacks", "settingsPage", "screenshots" }.contains(verb)))
            APPLICATION->showInstanceWindow(inst, verb == "settingsPage" ? QString("settings") : verb);
    }
    syncGrove();
}
