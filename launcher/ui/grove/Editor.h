// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "minecraft/MinecraftInstance.h"
#include "minecraft/WorldList.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourcePackFolderModel.h"
#include "minecraft/mod/ShaderPackFolderModel.h"
#include "launch/LaunchTask.h"
#include "launch/LogModel.h"
#include <QPointer>
#include <QQuickImageProvider>
#include <QTimer>

namespace Grove {
class ModIcons final : public QQuickImageProvider {
   public:
    ModIcons() : QQuickImageProvider(Pixmap) {}
    QPointer<ModFolderModel> mods;
    QPixmap requestPixmap(const QString& id, QSize* size, const QSize&) override
    {
        QPixmap pix;
        int row = id.section('/', 1, 1).toInt();
        if (mods && row >= 0 && row < mods->size())
            pix = mods->at(row).icon(QSize(48, 48), Qt::KeepAspectRatio);
        if (pix.isNull()) {
            pix = QPixmap(1, 1);
            pix.fill(Qt::transparent);
        }
        if (size)
            *size = pix.size();
        return pix;
    }
};

class Editor {
    QPointer<MinecraftInstance> current;
    QString tab;
    std::unique_ptr<QTimer> timer;
    int generation = 0;

   public:
    ModIcons* icons = nullptr;
    QPointer<ResourceFolderModel> resources;
    QPointer<WorldList> worlds;

    void bind(QObject* root, MinecraftInstance* inst, const QString& page)
    {
        if (current == inst && tab == page && (inst || !timer))
            return;
        current = inst;
        tab = page;
        timer.reset();
        icons->mods = nullptr;
        resources = nullptr;
        worlds = nullptr;
        root->setProperty("entries", QVariantList{});
        root->setProperty("liveLog", QVariant::fromValue(static_cast<QObject*>(nullptr)));
        if (!inst)
            return;
        timer = std::make_unique<QTimer>();
        timer->setSingleShot(true);
        auto refresh = [this] { timer->start(60); };
        QObject::connect(timer.get(), &QTimer::timeout, root, [this, root] { populate(root); });
        if (page == "console") {
            auto log = [root](LaunchTask* task) {
                QObject* model = task ? task->getLogModel().get() : nullptr;
                root->setProperty("liveLog", QVariant::fromValue(model));
            };
            QObject::connect(inst, &BaseInstance::launchTaskChanged, timer.get(), log);
            log(inst->getLaunchTask());
        } else if (page == "worlds") {
            worlds = inst->worldList();
            QObject::connect(worlds.data(), &WorldList::changed, timer.get(), refresh);
            QObject::connect(worlds.data(), &QAbstractItemModel::modelReset, timer.get(), refresh);
            QObject::connect(worlds.data(), &QAbstractItemModel::dataChanged, timer.get(), refresh);
            worlds->update();
        } else if (page == "mods" || page == "resourcepacks" || page == "shaderpacks") {
            if (page == "mods") {
                icons->mods = inst->loaderModList();
                resources = icons->mods.data();
            } else if (page == "resourcepacks")
                resources = inst->resourcePackList();
            else
                resources = inst->shaderPackList();
            QObject::connect(resources.data(), &ResourceFolderModel::updateFinished, timer.get(), refresh);
            QObject::connect(resources.data(), &QAbstractItemModel::dataChanged, timer.get(), refresh);
            QObject::connect(resources.data(), &QAbstractItemModel::modelReset, timer.get(), refresh);
            resources->update();
        }
        populate(root);
    }

    void populate(QObject* root)
    {
        QVariantList rows;
        ++generation;
        if (resources) {
            QMap<QString,int> enabledIds;
            if (icons->mods) {
                for (int i=0; i<icons->mods->size(); ++i) {
                    const auto& mod = icons->mods->at(i);
                    if (mod.enabled() && !mod.modId().isEmpty()) ++enabledIds[mod.modId()];
                }
            }
            const QSet<QString> builtin{"java","minecraft","forge","neoforge","fabricloader","quilt_loader"};
            for (int i = 0; i < resources->size(); ++i) {
                auto& r = resources->at(i);
                if (current) r.updateIssues(current.data());
                auto warnings = r.issues();
                if (icons->mods && r.enabled()) {
                    const auto& mod = icons->mods->at(i);
                    if (enabledIds.value(mod.modId())>1) warnings.append(QObject::tr("Duplicate mod ID: %1").arg(mod.modId()));
                    for (const auto& dep : mod.dependencies())
                        if (!dep.isEmpty() && !builtin.contains(dep) && !enabledIds.contains(dep))
                            warnings.append(QObject::tr("Check dependency: %1").arg(dep));
                }
                rows.append(QVariantMap{{"key", r.internalId()}, {"name", r.name()}, {"info", r.version() + "   " + r.sizeStr()},
                    {"warning",warnings.join("   ·   ")},{"enabled", r.enabled()}, {"icon", icons->mods ? QString("image://modthumb/%1/%2").arg(generation).arg(i) : QString()}});
            }
        } else if (worlds) {
            for (const auto& world : worlds->allWorlds())
                rows.append(QVariantMap{{"key", world.folderName()}, {"name", world.name()}, {"info", world.folderName()}});
        }
        root->setProperty("entries", rows);
    }
};
}
