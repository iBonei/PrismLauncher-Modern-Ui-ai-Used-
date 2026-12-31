// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Application.h"
#include "BaseInstance.h"
#include "settings/SettingsObject.h"
#include "Copy.h"
#include <QFile>
#include <QTemporaryDir>
#include <QDateTime>
#include <QUuid>
#include <QThread>
#include <future>
#include <QEventLoop>
#include <QProgressDialog>
#include <QApplication>

namespace Grove {
inline bool copyWithProgress(const QString& source, const QString& target, const QString& title)
{
    if (QThread::currentThread() != qApp->thread())
        return copyTree(source, target);
    QProgressDialog progress(title, QString(), 0, 0, QApplication::activeWindow());
    progress.setWindowTitle("Grove");
    progress.setCancelButton(nullptr);
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(0);
    auto task = std::async(std::launch::async, copyTree, source, target);
    while (task.wait_for(std::chrono::milliseconds(25)) != std::future_status::ready)
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 15);
    return task.get();
}

inline bool beforeUpdate(BaseInstance* inst)
{
    if (!APPLICATION->settings()->get("GroveBackups").toBool())
        return true;
    const auto folder = QDir(APPLICATION->dataRoot()).filePath("grove/backups/" + inst->id() + "/" +
        QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz") + "-" + QUuid::createUuid().toString(QUuid::Id128).left(6));
    return !inst->isRunning() && copyWithProgress(inst->instanceRoot(), folder, QObject::tr("Backing up %1…").arg(inst->name()));
}
}
