// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Application.h"
#include "BaseInstance.h"
#include "settings/SettingsObject.h"
#include <QDirIterator>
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
// Publish a completed copy with a single rename. Never follow links outside a game.
inline bool copyTree(const QString& source, const QString& destination)
{
    QDir from(source);
    QFileInfo target(destination);
    QString src = from.canonicalPath();
    if (src.isEmpty() || target.exists() || !target.dir().mkpath("."))
        return false;
    const auto parent = target.dir().canonicalPath();
    if (parent.isEmpty() || parent.compare(src, Qt::CaseInsensitive) == 0 ||
        parent.startsWith(src + "/", Qt::CaseInsensitive))
        return false;
    QTemporaryDir stage(parent + "/.grove-XXXXXX");
    if (!stage.isValid())
        return false;
    QDir out(stage.path());
    QDirIterator it(source, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const auto file = it.fileInfo();
        if (file.isSymLink() || file.isJunction())
            return false;
        const auto name = from.relativeFilePath(file.absoluteFilePath());
        if (file.isDir()) {
            if (!file.isReadable() || !out.mkpath(name))
                return false;
        } else if (!file.isFile() || !QFile::copy(file.absoluteFilePath(), out.filePath(name))) {
            return false;
        }
    }
    if (!QFileInfo::exists(out.filePath("instance.cfg")) || !QDir().rename(stage.path(), destination))
        return false;
    stage.setAutoRemove(false);
    return true;
}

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
