// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ResourceDownloadTask.h"
#include "minecraft/mod/ResourceFolderModel.h"
#include "minecraft/MinecraftInstance.h"
#include <QElapsedTimer>
#include <QTimer>
#include <QLocale>
#include <QSettings>

namespace Grove {
class Transfers : public QObject {
    struct Entry {
        shared_qobject_ptr<ResourceDownloadTask> task;
        QString name, state = "Queued", detail;
        qint64 bytes = 0, total = 0;
        int id = 0;
        QElapsedTimer elapsed;
    };
    QList<std::shared_ptr<Entry>> rows;
    QVariantList history;
    QTimer ticker;
    int serial = 0;
    QObject* root = nullptr;
    QObject* owner = nullptr;
    QSettings log{QDir(APPLICATION->dataRoot()).filePath("grove/history.ini"), QSettings::IniFormat};

    void publish()
    {
        QVariantList list;
        int count = 0;
        for (auto& e : rows) {
            auto detail = e->detail;
            bool active = e->state == "Downloading";
            if (active && e->elapsed.isValid() && e->bytes > 0) {
                auto speed = e->bytes * 1000 / qMax(qint64(1), e->elapsed.elapsed());
                detail = QLocale().formattedDataSize(e->bytes) + "   •   " + QLocale().formattedDataSize(speed) + "/s";
                if (speed && e->total > e->bytes)
                    detail += tr("   •   %1 s left").arg((e->total-e->bytes)/speed);
            }
            if (active || e->state == "Queued" || e->state == "Paused")
                ++count;
            list.append(QVariantMap{{"name",e->name},{"state",e->state},{"detail",detail},{"number",e->id},
                {"ratio", e->total > 0 ? qBound(0.0,double(e->bytes)/e->total,1.0) : 0.0}});
        }
        list.append(history);
        root->setProperty("downloads", list);
        root->setProperty("pending", count);
        if (owner) owner->setProperty("grovePending",count);
        if (count == 0)
            ticker.stop();
    }

    void advance()
    {
        publish();
        for (const auto& e : rows)
            if (e->task && e->task->isRunning())
                return;
        for (const auto& e : rows) {
            if (e->state != "Queued")
                continue;
            auto* t = e->task.get();
            auto* model = t->targetModel();
            if (!model || !model->instance() || model->instance()->isRunning()) {
                e->state = "Failed";
                e->detail = tr("Close the game or reopen the instance.");
                continue;
            }
            e->state = "Downloading";
            t->prepareBackgroundInstall();
            e->elapsed.start();
            std::weak_ptr<Entry> weak(e);
            connect(t->transfer(), &Task::progress, this, [weak](qint64 now, qint64 total) {
                if (auto row = weak.lock()) { row->bytes = now; row->total = total; }
            });
            connect(t, &Task::finished, this, [this, weak, t] {
                auto e = weak.lock();
                if (!e || t != e->task.get())
                    return;
                if (t->wasSuccessful()) {
                    history.prepend(QVariantMap{{"name", e->name},{"state","Installed"},{"number",0},{"ratio",1.0},
                        {"detail",QLocale().toString(QDateTime::currentDateTime(),QLocale::ShortFormat)}});
                    history = history.mid(0, 80);
                    log.setValue("installed",history);
                    rows.removeOne(e);
                    if (t->targetModel()) t->targetModel()->update();
                } else if (e->state != "Cancelled") {
                    e->state = "Failed";
                    e->detail = t->failReason().left(180);
                }
                QTimer::singleShot(0, this, [this] { advance(); });
            });
            ticker.start();
            t->start();
            break;
        }
        publish();
    }

   public:
    bool busy(MinecraftInstance* inst) const
    {
        for (const auto& e : rows) {
            if (e->state=="Cancelled" || e->state=="Failed") continue;
            auto* target = e->task->targetModel();
            if (target && target->instance()==inst) return true;
        }
        return false;
    }

    void initialize(QObject* object, QObject* window)
    {
        owner = window;
        root = object;
        history = log.value("installed").toList();
        ticker.setInterval(350);
        connect(&ticker, &QTimer::timeout, this, [this] { publish(); });
        publish();
    }
    void add(Task::Ptr task)
    {
        auto actual = qSharedPointerDynamicCast<ResourceDownloadTask>(task);
        if (!actual || !actual->targetModel())
            return;
        auto e = std::make_shared<Entry>();
        e->task = shared_qobject_ptr<ResourceDownloadTask>(actual);
        e->name = actual->getName() + "   /   " + actual->targetModel()->instance()->name();
        e->id = ++serial;
        rows.append(e);
        QTimer::singleShot(0,this,[this]{ advance(); });
    }
    void control(QString action, int id)
    {
        for (auto e : rows) {
            if (e->id != id) continue;
            auto* task = e->task.get();
            if (action=="pause" && (e->state=="Downloading" || e->state=="Queued")) {
                e->state = "Paused";
                task->pauseTransfer(true);
            } else if (action=="resume" && e->state=="Paused") {
                e->state = task->isRunning() ? "Downloading" : "Queued";
                task->pauseTransfer(false);
            } else if (action=="cancel") {
                e->state = "Cancelled";
                if (task->isRunning()) {
                    if (!task->canAbort() || !task->abort()) {
                        if (task->isRunning()) {
                            e->state = "Downloading";
                            task->pauseTransfer(false);
                        }
                    }
                }
            } else if (action=="retry" && (e->state=="Failed" || e->state=="Cancelled") && task->targetModel()) {
                e->task.reset(new ResourceDownloadTask(task->getPack(), task->getVersion(), task->targetModel(),
                    !APPLICATION->settings()->get("ModMetadataDisabled").toBool()));
                e->bytes = e->total = 0;
                e->detail.clear();
                e->state = "Queued";
            }
            break;
        }
        advance();
    }
};
}
