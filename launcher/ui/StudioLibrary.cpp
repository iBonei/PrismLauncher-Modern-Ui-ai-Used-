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
#include "HardwareInfo.h"
#include "grove/Artwork.h"
#include "grove/Editor.h"
#include "ui/pages/BasePage.h"
#include "meta/Index.h"
#include "meta/VersionList.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "minecraft/auth/AccountList.h"
#include "Version.h"
#include "InstanceImportTask.h"
#include "Json.h"
#include "ui/dialogs/skins/SkinManageDialog.h"
#include "ui/pages/global/AccountListPage.h"
#include <QFile>
#include <QFileDialog>
#include <QEventLoop>
#include "ui/InstanceWindow.h"
#include <QPointer>
#include <QDialog>
#include <QScrollArea>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QShortcut>
#include <QCloseEvent>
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
#include <QMessageBox>
#include <QStandardPaths>
#include "grove/Desktop.h"
#include "grove/Storage.h"
#include "grove/Discover.h"
#include "grove/Transfers.h"
#include "ui/dialogs/ResourceDownloadDialog.h"
#include "ui/dialogs/ResourceUpdateDialog.h"
#include "ui/pages/modplatform/ResourcePage.h"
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

QString panelStyle()
{
    static const QString style = [] {
        QFile file(":/grove/Panel.qss");
        file.open(QIODevice::ReadOnly);
        return QString::fromUtf8(file.readAll());
    }();
    return style;
}

class GroveWindows final : public QObject {
   public:
    using QObject::QObject;
    bool active = false;
    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (active && event->type() == QEvent::Show) {
            auto* widget = qobject_cast<QWidget*>(obj);
            if (widget && widget->isWindow() && !widget->property("groveStyled").toBool() &&
                (qobject_cast<QDialog*>(obj) || qobject_cast<QMenu*>(obj) || qobject_cast<InstanceWindow*>(obj))) {
                widget->setProperty("groveStyled", true);
                auto theme = panelStyle();
                theme.replace("#bbf57d", APPLICATION->settings()->get("GroveAccent").toString());
                widget->setStyleSheet(theme + widget->styleSheet());
            }
        }
        return false;
    }
};

class GroveView final : public QQuickWidget {
   public:
    using QQuickWidget::QQuickWidget;
    Grove::Artwork artwork;
    Grove::Editor editor;
    Task::Ptr loading;
    QMap<QString, Task::Ptr> loaderJobs;
    QList<QPointer<QAction>> tools;
    QList<QPointer<QAction>> options;
    QString optionKey;
    QStringList directories;

    QVariantList actionsFor(const QList<QAction*>& entries, QList<QPointer<QAction>>& targets, const QString& section)
    {
        QVariantList out;
        for (auto* action : entries) {
            if (!action || !action->isVisible() || action->isSeparator() || action->text().isEmpty())
                continue;
            QString title = action->text();
            title.remove('&');
            if (!action->menu() || action->objectName() == "actionLaunchInstance" || action->objectName() == "actionExportInstance") {
                out.append(QVariantMap{{"title", title}, {"section", section}, {"index", int(targets.size())},
                    {"available", action->isEnabled()}, {"checked", action->isChecked()}, {"shortcut", action->shortcut().toString()}});
                targets.append(action);
            }
            if (action->menu())
                out.append(actionsFor(action->menu()->actions(), targets, title));
        }
        return out;
    }

    Grove::Discovery discovery;
    Grove::Desktop desktop;
    Grove::Transfers transfers;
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
const QStringList preferences = { "GroveRail", "GroveCompact", "GroveMotionOff", "GroveHideCreate", "GroveHideTools",
    "GroveBackups", "GroveAutoCheck", "LaunchMaximized", "ShowConsole", "ShowConsoleOnError", "EditInstanceOnDoubleClick", "ShowGameTime" };
}  // namespace

void MainWindow::setupStudio()
{
    Q_INIT_RESOURCE(grove);
    auto* quick = new GroveView(ui->centralWidget);
    quick->setResizeMode(QQuickWidget::SizeRootObjectToView);
    quick->setClearColor(QColor("#101115"));
    quick->engine()->addImageProvider("grove", new GroveIcons);
    quick->editor.icons = new Grove::ModIcons;
    quick->engine()->addImageProvider("modthumb", quick->editor.icons);
    quick->setSource(QUrl("qrc:/grove/Home.qml"));
    if (quick->status() != QQuickWidget::Ready || !quick->rootObject()) {
        qWarning() << quick->errors();
        quick->deleteLater();
        return;
    }
    quick->desktop.initialize(quick,quick->rootObject());
    quick->transfers.initialize(quick->rootObject(),this);
    studio = quick;
    studio->hide();
    studio->setAcceptDrops(true);
    ui->horizontalLayout->addWidget(studio);
    connect(quick->rootObject(), SIGNAL(command(QString,QString)), this, SLOT(groveCommand(QString,QString)), Qt::QueuedConnection);

    auto* windows = new GroveWindows(quick);
    qApp->installEventFilter(windows);
    auto* mode = new QAction(tr("Grove"), this);
    mode->setObjectName("groveMode");
    mode->setCheckable(true);
    mode->setShortcut(QKeySequence("Ctrl+Shift+L"));
    ui->viewMenu->addAction(mode);
    ui->mainToolBar->addAction(mode);
    addAction(mode);
    auto* options = new QMenu(this);
    options->setObjectName("groveOptions");
    options->addActions({ ui->actionLaunchInstance, ui->actionEditInstance, ui->actionViewSelectedInstFolder, ui->actionRenameInstance,
                          ui->actionChangeInstIcon, ui->actionChangeInstGroup, ui->actionCopyInstance, ui->actionExportInstance,
                          ui->actionCreateInstanceShortcut, ui->actionKillInstance, ui->actionDeleteInstance });

    auto* timer = new QTimer(quick);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, &MainWindow::syncGrove);
    auto refresh = [timer] { timer->start(0); };
    quick->artwork.changed = refresh;
    quick->rootObject()->setProperty("ramLimit", int(HardwareInfo::totalRamMiB() / 256 * 256));
    connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, refresh);
    connect(proxymodel, &QAbstractItemModel::rowsInserted, this, refresh);
    connect(proxymodel, &QAbstractItemModel::rowsRemoved, this, refresh);
    connect(proxymodel, &QAbstractItemModel::modelReset, this, refresh);
    connect(proxymodel, &QAbstractItemModel::dataChanged, this, refresh);
    connect(APPLICATION->icons(), &IconList::iconUpdated, this, refresh);
    connect(APPLICATION, &Application::globalSettingsApplied, this, refresh);
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, refresh);
    connect(APPLICATION->accounts(), &AccountList::listChanged, this, refresh);
    connect(APPLICATION->accounts(), &AccountList::listActivityChanged, this, refresh);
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
    const auto killShortcut = ui->actionKillInstance->shortcut();
    connect(mode, &QAction::toggled, this, [=, this](bool enabled) {
        ui->actionKillInstance->setShortcut(enabled ? QKeySequence() : killShortcut);
        ui->instanceToolBar->toggleViewAction()->setVisible(!enabled);
        ui->newsToolBar->toggleViewAction()->setVisible(!enabled);
        ui->actionToggleStatusBar->setVisible(!enabled);
        ui->actionLockToolbars->setVisible(!enabled);
#ifdef Q_OS_WIN
        bool restoreVisible = isVisible();
        setWindowFlag(Qt::FramelessWindowHint, enabled);
        if (restoreVisible) show();
#endif
        windows->active = enabled;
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
    auto* quick = static_cast<GroveView*>(studio);
    auto* root = quick->rootObject();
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
        const bool local = QFileInfo::exists(quick->artwork.custom(inst));
        items.append(QVariantMap{ { "key", inst->id() }, { "cover", quick->artwork.cover(inst, local) },
                                  { "customArt", local }, { "managed",inst->isManagedPack() }, { "memory", inst->settings()->get("MaxMemAlloc") },
                                  { "minimum", inst->settings()->get("MinMemAlloc") },
                                  { "overrideRam", inst->settings()->get("OverrideMemory").toBool() }, { "name", inst->name() }, { "version", runtimeLabel(inst) },
                                  { "icon", "image://grove/" + QString::fromLatin1(QUrl::toPercentEncoding(inst->iconKey())) },
                                  { "group", idx.data(InstanceList::GroupRole) }, { "pinned", inst->settings()->get("StudioPinned").toBool() },
                                  { "running", inst->isRunning() }, { "playable", inst->canLaunch() }, { "editable", inst->canEdit() },
                                  { "played", duration }, { "last", last }, { "seconds", qint64(inst->totalTimePlayed()) },
                                  { "date", show && last > 0 ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(last).date(), QLocale::ShortFormat) : QString() } });
    }
    auto account = APPLICATION->accounts()->defaultAccount();
    root->setProperty("accountName", account ? account->displayName() : QString());
    QVariantList profiles;
    auto* accounts = APPLICATION->accounts();
    for (int row = 0; row < accounts->count(); ++row) {
        const auto a = accounts->at(row);
        profiles.append(QVariantMap{{"name", a->displayName()}, {"key", a->internalId()}, {"current", a == account},
                                    {"busy", a->isActive()}, {"online", a->accountType() == AccountType::MSA}, {"inUse", a->isInUse()}});
    }
    root->setProperty("profiles", profiles);
    root->setProperty("supportsMS", bool(APPLICATION->capabilities() & Application::SupportsMSA));
    root->setProperty("supportsCF", bool(APPLICATION->capabilities() & Application::SupportsFlame));
    quick->directories.clear();
    auto dirs = Json::toStringList(APPLICATION->settings()->get("AdditionalInstanceDirs").toString());
    dirs.prepend(APPLICATION->settings()->get("InstanceDir").toString());
    for (const auto& dir : dirs) {
        QString path = QDir(dir).canonicalPath();
        if (!path.isEmpty() && !quick->directories.contains(path))
            quick->directories.append(path);
    }
    root->setProperty("directories", quick->directories);
    root->setProperty("items", items);
    root->setProperty("selectedKey", m_selectedInstance ? m_selectedInstance->id() : QString());
    quick->editor.bind(root, root->property("route").toString() == "instance" ? m_selectedInstance : nullptr,
                       root->property("editorTab").toString());
    QVariantMap prefs;
    for (const auto& key : preferences)
        prefs.insert(key, APPLICATION->settings()->get(key).toBool());
    for (const auto& key : {"GroveAccent","GroveDim","GroveBlur"})
        prefs.insert(key, APPLICATION->settings()->get(key));
    root->setProperty("prefs", prefs);
}

void MainWindow::groveCommand(QString verb, QString arg)
{
    auto* quick = static_cast<GroveView*>(studio);
    if (!studioActive || quick->busy)
        return;
    QScopedValueRollback<bool> guard(quick->busy, true);
    auto* root = quick->rootObject();
    if (verb=="window") {
        if (arg=="min") showMinimized();
        if (arg=="max") isMaximized()?showNormal():showMaximized();
        if (arg=="close") QTimer::singleShot(0,this,[this]{close();});
        return;
    }
    if (verb=="transfer") {
        quick->transfers.control(arg.section('/',0,0), arg.section('/',1,1).toInt());
        return;
    }
    if (verb=="checkBuild") { quick->desktop.check(); return; }
    if (verb=="openBuild") { quick->desktop.openUpdate(); return; }
    if (verb=="wall" || verb=="clearWall") {
        auto path = verb=="wall" ? QFileDialog::getOpenFileName(this,tr("Choose background"),{},tr("Images (*.jpg *.jpeg *.png *.webp)")) : QString();
        if (verb=="clearWall" || !path.isEmpty()) quick->desktop.setBackground(path);
        return;
    }
    if (verb=="accent" || verb=="dim" || verb=="blur") {
        if (verb=="accent" && QColor(arg).isValid()) APPLICATION->settings()->set("GroveAccent",arg);
        else if (verb=="dim") APPLICATION->settings()->set("GroveDim",qBound(0,arg.toInt(),100));
        else if (verb=="blur") {
            APPLICATION->settings()->set("GroveBlur",qBound(0,arg.toInt(),48));
            quick->desktop.background();
        }
        syncGrove();
        return;
    }
    if (verb=="backups") {
        QDir folder(QDir(APPLICATION->dataRoot()).filePath("grove/backups"));
        folder.mkpath(".");
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder.absolutePath()));
        return;
    }
    if ((verb=="migrate" || verb=="refresh" || verb=="classic") && property("grovePending").toInt()>0) {
        root->setProperty("notice",tr("Wait for resource installs to finish first."));
        return;
    }
    if (verb=="migrate") {
        auto from = QFileDialog::getExistingDirectory(this, tr("Select your old instances folder or an individual instance"),
            QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+"/PrismLauncher/instances");
        if (from.isEmpty()) return;
        QDir source(from), dest(APPLICATION->settings()->get("InstanceDir").toString());
        QFileInfoList entries;
        if (source.exists("instance.cfg")) entries.append(QFileInfo(from));
        else for (const auto& f : source.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks))
            if (QFileInfo::exists(f.filePath()+"/instance.cfg")) entries.append(f);
        if (entries.isEmpty()) { root->setProperty("notice",tr("No Prism instances here. Choose the instances folder.")); return; }
        if (QMessageBox::question(this,tr("Copy instances"),tr("Copy %1 instance(s) to %2? Close Minecraft first. Existing folders are skipped. Only import trusted instances, which may include launch commands.").arg(entries.size()).arg(dest.absolutePath()))!=QMessageBox::Yes) return;
        int copied=0, skipped=0;
        for (const auto& entry : entries) {
            if (dest.exists(entry.fileName())) { ++skipped; continue; }
            if (Grove::copyWithProgress(entry.absoluteFilePath(),dest.absoluteFilePath(entry.fileName()),tr("Copying %1…").arg(entry.fileName()))) ++copied;
        }
        refreshInstances();
        root->setProperty("route","library");
        root->setProperty("notice",tr("%1 copied   ·   %2 skipped   ·   %3 failed").arg(copied).arg(skipped).arg(entries.size()-copied-skipped));
        return;
    }
    if (verb == "editor") {
        syncGrove();
        return;
    }
    if (verb == "versions") {
        if (quick->loading)
            return;
        auto list = APPLICATION->metadataIndex()->get("net.minecraft");
        quick->loading = list->getLoadTask();
        connect(quick->loading.get(), &Task::finished, quick, [list, quick, root] {
            QVariantList versions;
            for (const auto& v : list->versions()) {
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
    const QMap<QString, QString> loaders{{"Fabric","net.fabricmc.fabric-loader"},{"Forge","net.minecraftforge"},
        {"NeoForge","net.neoforged"},{"Quilt","org.quiltmc.quilt-loader"},{"LiteLoader","com.mumfrey.liteloader"}};
    const auto loader = root->property("loaderName").toString();
    const QString uid = loaders.value(loader);
    auto compatible = [](const QString& uid, const QString& mc, const QModelIndex& index) {
        const QString parent = index.data(BaseVersionList::ParentVersionRole).toString();
        if (uid == "net.fabricmc.fabric-loader" || uid == "org.quiltmc.quilt-loader")
            return Version(mc) >= Version("1.14") && parent.isEmpty();
        return !mc.isEmpty() && parent == mc;
    };
    if (verb == "loaders") {
        if (uid.isEmpty() || quick->loaderJobs.contains(uid))
            return;
        auto list = APPLICATION->metadataIndex()->get(uid);
        auto publish = [root, list, loader, uid, compatible] {
            if (root->property("loaderName").toString() != loader)
                return;
            QString mc = root->property("chosen").toString();
            QStringList builds;
            for (int i = 0; i < list->count(); ++i) {
                if (compatible(uid, mc, list->index(i, 0)))
                    builds << list->at(i)->descriptor();
            }
            root->setProperty("builds", builds);
            root->setProperty("buildName", builds.isEmpty() ? QString() : builds.first());
            root->setProperty("loadingBuilds", false);
        };
        if (list->isLoaded() && arg != "retry") {
            publish();
            return;
        }
        auto job = list->getLoadTask(arg == "retry");
        quick->loaderJobs.insert(uid, job);
        connect(job.get(), &Task::finished, quick, [quick, uid, publish] {
            publish();
            quick->loaderJobs.remove(uid);
        });
        if (!job->isRunning())
            job->start();
        return;
    }
    if (verb == "create") {
        auto list = APPLICATION->metadataIndex()->get("net.minecraft");
        if (!list->hasVersion(arg) || arg != root->property("chosen").toString())
            return;
        QString dir = root->property("destination").toString();
        if (dir.isEmpty())
            dir = QDir(APPLICATION->settings()->get("InstanceDir").toString()).absolutePath();
        if (!quick->directories.contains(dir) || !QDir(dir).exists()) {
            root->setProperty("creationError", tr("Choose an available instance directory."));
            return;
        }
        VanillaCreationTask* task = nullptr;
        if (loader == "Vanilla") {
            task = new VanillaCreationTask(list->getVersion(arg));
        } else if (!uid.isEmpty()) {
            auto builds = APPLICATION->metadataIndex()->get(uid);
            QString build = root->property("buildName").toString();
            for (int i = 0; i < builds->count(); ++i) {
                if (builds->at(i)->descriptor() == build && compatible(uid, arg, builds->index(i, 0))) {
                    task = new VanillaCreationTask(list->getVersion(arg), uid, builds->at(i));
                    break;
                }
            }
        }
        if (!task) {
            root->setProperty("creationError", tr("Choose a compatible loader build."));
            return;
        }
        QString name = root->property("customName").toString().trimmed().left(128);
        const QString suggested = loader == "Vanilla" ? arg : arg + " " + loader;
        task->setName(name.isEmpty() ? suggested : name);
        task->setOriginalName(suggested, {});
        task->setGroup(root->property("groupName").toString().trimmed());
        task->setTargetDir(dir);
        task->setCopyTemplateDir(root->property("useTemplate").toBool());
        task->setIcon("default");
        instanceFromInstanceTask(task);
    } else if (verb == "browse") {
        auto file = QFileDialog::getOpenFileName(this, tr("Choose modpack"), {}, tr("Modpacks (*.zip *.mrpack)"));
        if (!file.isEmpty())
            root->setProperty("importPath", file);
    } else if (verb == "import") {
        auto url = QUrl::fromUserInput(arg.trimmed());
        if (url.scheme() == "curseforge" || url.scheme() == "modrinth") {
            processURLs({url});
            return;
        }
        auto file = QFileInfo(url.fileName());
        const auto suffix = file.suffix().toLower();
        if (!url.isValid() || (url.isLocalFile() ? (!QFileInfo(url.toLocalFile()).isFile() || (suffix != "zip" && suffix != "mrpack"))
                                            : (url.scheme() != "https" && url.scheme() != "http"))) {
            root->setProperty("importError", tr("Choose a ZIP or MRPACK file, or enter a download URL."));
            return;
        }
        if (arg.endsWith("?client=y"))
            url = QUrl::fromUserInput(arg.chopped(9) + "/file");
        auto* task = new InstanceImportTask(url, false, this);
        auto name = root->property("importName").toString().trimmed().left(128);
        QString base = file.completeBaseName().isEmpty() ? tr("Imported pack") : file.completeBaseName();
        task->setName(name.isEmpty() ? base : name);
        task->setOriginalName(base, {});
        task->setTargetDir(QDir(APPLICATION->settings()->get("InstanceDir").toString()).absolutePath());
        task->setIcon("default");
        instanceFromInstanceTask(task);
    } else if (verb == "search") {
        auto* target = APPLICATION->instances()->getInstanceById(root->property("target").toString());
        quick->discovery.search(root,arg,target);
        return;
    } else if (verb == "install") {
        auto& catalog = quick->discovery;
        QVariantMap project;
        for (const auto& item : catalog.results)
            if (item.toMap().value("project_id").toString()==arg) project = item.toMap();
        if (project.isEmpty()) return;
        if (catalog.type == "modpack") {
            if (!catalog.curse)
                addInstance("modrinth://modpack/" + arg, { { "pack_id", arg } });
            else {
                auto file = project.value("file").toString();
                if (file.toLongLong()<=0) { root->setProperty("notice",tr("No installable file available.")); return; }
                addInstance("curseforge://install?addonId="+arg+"&fileId="+file,{{"pack_id",arg},{"pack_version_id",file}});
            }
        } else {
            auto* target = APPLICATION->instances()->getInstanceById(catalog.target);
            if (!target || quick->transfers.busy(target) || !target->canEdit() || target->isRunning()) {
                root->setProperty("notice",tr("Select an idle instance with no downloads in progress."));
                return;
            }
            using Dialog = ResourceDownload::ResourceDownloadDialog;
            if (catalog.type=="mod" && (!target->getPackProfile() || target->getPackProfile()->getModLoadersList().isEmpty())) {
                root->setProperty("notice",tr("Install a mod loader in Versions first."));
                return;
            }
            std::unique_ptr<Dialog> dlg(catalog.type=="mod" ? Dialog::createMod(this,target->loaderModList(),target,true)
                : catalog.type=="shader" ? Dialog::createShaderPack(this,target->shaderPackList(),target,true)
                : Dialog::createResourcePack(this,target->resourcePackList(),target,true));
            QString provider = catalog.curse?"curseforge":"modrinth";
            if (dlg->getPages().isEmpty()) { root->setProperty("notice",tr("Unsupported mod loader.")); return; }
            dlg->selectPage(provider);
            auto* page = dlg->selectedPage();
            if (!page || page->id()!=provider) { root->setProperty("notice",tr("Provider unavailable for this instance.")); return; }
            page->groveInstall = true;
            page->groveProject = arg;
            page->openProject(arg);
            if (runGrovePanel(*dlg,tr("Install %1 into %2").arg(project.value("title").toString(),target->name()))) {
                for (const auto& task : dlg->getTasks()) quick->transfers.add(task);
                root->setProperty("route","downloads");
            }
        }
    } else if (verb == "source") {
        addInstance({}, { { "groveSource", arg } });
    } else if (verb == "pref" && preferences.contains(arg)) {
        APPLICATION->settings()->set(arg, !APPLICATION->settings()->get(arg).toBool());
    } else if (verb == "settings") {
        ui->actionSettings->trigger();
    } else if (verb == "signIn" || verb == "offline") {
        AccountListPage controller(this);
        if (verb == "offline")
            controller.on_actionAddOffline_triggered();
        else if (APPLICATION->capabilities() & Application::SupportsMSA)
            controller.on_actionAddMicrosoft_triggered();
    } else if (verb == "noDefault") {
        APPLICATION->accounts()->setDefaultAccount(nullptr);
    } else if (verb.startsWith("account.")) {
        auto* accounts = APPLICATION->accounts();
        for (int i = 0; i < accounts->count(); ++i) {
            auto a = accounts->at(i);
            if (a->internalId() != arg)
                continue;
            if (verb == "account.up" && i > 0)
                accounts->moveAccount(accounts->index(i, 0), -1);
            else if (verb == "account.down" && i + 1 < accounts->count())
                accounts->moveAccount(accounts->index(i, 0), 1);
            else if (!a->isActive()) {
                if (verb == "account.use")
                    accounts->setDefaultAccount(a);
                else if (verb == "account.refresh" && a->accountType() == AccountType::MSA)
                    accounts->requestRefresh(a->internalId());
                else if (verb == "account.skins" && a->accountType() == AccountType::MSA) {
                    SkinManageDialog dialog(this, a);
                    runGrovePanel(dialog, tr("Skins"));
                } else if (verb == "account.remove" && !a->isInUse())
                    accounts->removeAccount(accounts->index(i, 0));
            }
            break;
        }
    } else if (verb == "tools") {
        quick->tools.clear();
        QVariantList tools;
        for (auto* menu : {ui->foldersMenu, ui->editMenu, ui->helpMenu, ui->viewMenu})
            tools.append(quick->actionsFor(menu->actions(), quick->tools, QString(menu->title()).remove('&')));
        root->setProperty("toolsList", tools);
    } else if (verb == "tool" || verb == "option") {
        bool ok = false;
        int i = arg.toInt(&ok);
        const auto& actions = verb == "tool" ? quick->tools : quick->options;
        if (!ok || i < 0 || i >= actions.size() || !actions.at(i) || !actions.at(i)->isEnabled())
            return;
        if (verb == "option" && (!m_selectedInstance || quick->optionKey != m_selectedInstance->id()))
            return;
        actions.at(i)->trigger();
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
        if (quick->transfers.busy(inst) && verb!="select" && verb!="folder" && verb!="pin" && verb!="art" && verb!="resetArt") {
            root->setProperty("notice",tr("Finish or cancel this instance’s downloads first."));
            return;
        }
        auto notify = [root](const QString& msg) {
            root->setProperty("notice", QString());
            root->setProperty("notice", msg);
        };
        auto& editor = quick->editor;
        const auto tab = root->property("editorTab").toString();
        const bool editing = root->property("route").toString() == "instance" && inst->canEdit() && !inst->isRunning();
        if (verb == "art" || verb == "resetArt") {
            QString path;
            if (verb == "art") {
                path = QFileDialog::getOpenFileName(this, tr("Choose instance artwork"), {}, tr("Images (*.jpg *.jpeg *.png *.webp)"));
                if (path.isEmpty() || APPLICATION->instances()->getInstanceById(arg) != inst)
                    return;
            }
            if (quick->artwork.replace(inst, path))
                notify(path.isEmpty() ? tr("Custom artwork removed") : tr("Artwork saved"));
            else
                notify(tr("Could not change artwork. Use a readable image under 32 MB and 32 megapixels."));
        } else if (editing && tab == "memory" && (verb == "defaultRam" || verb.startsWith("ram/"))) {
            auto settings = inst->settings();
            int value = verb.mid(4).toInt();
            if (verb == "defaultRam")
                settings->set("OverrideMemory", false);
            else if (value >= qMax(512, settings->get("MinMemAlloc").toInt()) && value <= root->property("ramLimit").toInt()) {
                auto minimum = settings->get("MinMemAlloc");
                settings->set("OverrideMemory", true);
                settings->set("MinMemAlloc", minimum);
                settings->set("MaxMemAlloc", value);
            } else {
                notify(tr("Choose a valid memory limit"));
                return;
            }
            notify(tr("Memory settings saved"));
        } else if (editing && verb.startsWith("toggle/" + tab + "/") && editor.resources) {
            auto* model = editor.resources.data();
            auto key = verb.mid(8 + tab.size());
            for (int i = 0; i < model->size(); ++i) {
                if (model->at(i).internalId() != key)
                    continue;
                if (!model->setResourceEnabled({ model->index(i, 0) }, EnableAction::TOGGLE))
                    notify(tr("Could not change this file"));
                editor.populate(root);
                break;
            }
        } else if (editing && verb.startsWith("copy/") && editor.worlds) {
            const auto& worlds = editor.worlds->allWorlds();
            for (int i = 0; i < worlds.size(); ++i) {
                if (worlds.at(i).folderName() != verb.mid(5))
                    continue;
                auto task = editor.worlds->createCopyWorldTask(i, worlds.at(i).folderName() + QDateTime::currentDateTime().toString(" - 'Backup' yyyyMMdd-HHmmss"));
                if (task) {
                    connect(task.get(), &Task::succeeded, quick, [notify] { notify(tr("Backup created in saves")); });
                    runModalTask(task.get());
                }
                break;
            }
        } else if (editing && editor.resources && verb == "updates") {
            auto* model = editor.resources.data();
            auto candidates = model->allResources();
            if (candidates.isEmpty() || APPLICATION->settings()->get("ModMetadataDisabled").toBool()) {
                notify(tr("Updates require installed files and metadata enabled."));
                return;
            }
            ResourceUpdateDialog updates(this,inst,model,candidates,true,inst->getPackProfile()->getModLoadersList());
            updates.checkCandidates();
            if (updates.aborted()) return;
            if (updates.noUpdates()) { notify(tr("No compatible updates found")); return; }
            auto selected = updates.getTasks();
            if (selected.isEmpty()) { notify(tr("No eligible updates")); return; }
            for (const auto& task : selected) quick->transfers.add(task);
            root->setProperty("route","downloads");
        } else if (editing && verb=="managed" && inst->isManagedPack()) {
            APPLICATION->showInstanceWindow(inst,"managed_pack");
        } else if (verb=="diagnose") {
            root->setProperty("diagnosis",Grove::diagnose(inst->gameRoot()));
        } else if (verb == "play" && inst->canLaunch())
            ui->actionLaunchInstance->trigger();
        else if (verb == "activate")
            instanceActivated(view->currentIndex());
        else if (verb == "options") {
            quick->options.clear();
            quick->optionKey = arg;
            root->setProperty("optionList", quick->actionsFor(findChild<QMenu*>("groveOptions")->actions(), quick->options, tr("Instance")));
            root->setProperty("route", "options");
        }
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

// Host existing providers in the main workspace. Keep their original accept,
// validation and cancellation paths while the QML page retains its state.
int MainWindow::runGrovePanel(QDialog& dialog, const QString& title)
{
    if (!studioActive || grovePanel)
        return dialog.exec();
    QScopedValueRollback<QDialog*> current(grovePanel, &dialog);
    QWidget panel(ui->centralWidget);
    panel.setObjectName("grovePanel");
    panel.setAttribute(Qt::WA_StyledBackground);
    auto panelTheme = panelStyle();
    panelTheme.replace("#bbf57d", APPLICATION->settings()->get("GroveAccent").toString());
    panel.setStyleSheet(panelTheme);
    auto* column = new QVBoxLayout(&panel);
    column->setContentsMargins(16, 12, 16, 12);
    auto* bar = new QHBoxLayout;
    auto* back = new QPushButton(tr("Back"), &panel);
    auto* heading = new QLabel(title, &panel);
    heading->setObjectName("groveHeading");
    bar->addWidget(back);
    bar->addSpacing(10);
    bar->addWidget(heading, 1);
#ifdef Q_OS_WIN
    auto* minimize = new QPushButton(tr("Minimize"), &panel);
    auto* maximize = new QPushButton(tr("Maximize / Restore"), &panel);
    connect(minimize,&QPushButton::clicked,this,&QWidget::showMinimized);
    connect(maximize,&QPushButton::clicked,this,[this] { isMaximized()?showNormal():showMaximized(); });
    bar->addWidget(minimize);
    bar->addWidget(maximize);
#endif
    column->addLayout(bar);
    auto* content = new QScrollArea(&panel);
    content->setWidgetResizable(true);
    content->setFrameShape(QFrame::NoFrame);
    column->addWidget(content, 1);
    dialog.setWindowModality(Qt::NonModal);
    dialog.setParent(content, Qt::Widget);
    content->setWidget(&dialog);
    ui->horizontalLayout->addWidget(&panel);
    auto* mode = findChild<QAction*>("groveMode");
    mode->setEnabled(false);
    studio->hide();
    studio->setEnabled(false);
    panel.show();
    QEventLoop loop;
    connect(back, &QPushButton::clicked, &dialog, &QDialog::reject);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), &panel);
    connect(escape, &QShortcut::activated, &dialog, &QDialog::reject);
    connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
    dialog.show();
    dialog.setFocus();
    if (dialog.isVisible())
        loop.exec(QEventLoop::DialogExec);
    panel.hide();
    const int result = dialog.result();
    content->takeWidget();
    dialog.setParent(this, Qt::Dialog);
    mode->setEnabled(true);
    studio->setEnabled(true);
    studio->show();
    studio->setFocus();
    return result;
}
