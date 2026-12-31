// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QDirIterator>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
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

}
