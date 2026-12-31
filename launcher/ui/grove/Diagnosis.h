// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QDir>
#include <QFile>
namespace Grove {
inline QString diagnose(const QString& game)
{
    QDir reports(QDir(game).filePath("crash-reports"));
    auto files = reports.entryInfoList({"crash-*.txt"},QDir::Files|QDir::NoSymLinks,QDir::Time);
    QFileInfo latest(QDir(game).filePath("logs/latest.log"));
    const bool crash = !files.isEmpty();
    QFile file(crash ? files.first().absoluteFilePath() : latest.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) return QObject::tr("No local crash report or game log yet.");
    auto text = file.read(262144);
    if (file.size()>262144) { file.seek(file.size()-262144); text+=file.readAll(); }
    auto log = text.toLower();
    QString hint;
    if (log.contains("outofmemoryerror")) hint = "Java ran out of memory. Check the Memory tab and close other apps.";
    else if (log.contains("unsupportedclassversionerror")) hint = "A mod or the game needs a newer Java version. Check Java & launch.";
    else if (log.contains("incompatible mods") || log.contains("missing mandatory dependencies") || log.contains("modresolutionexception"))
        hint = "The loader reported incompatible or missing mods. Review warnings in Mods.";
    else if (log.contains("mixinapplyerror") || log.contains("mixintransformererror"))
        hint = "A mod patch failed. Check recent mod changes and loader versions.";
    else if (log.contains("glfw error 65542")) hint = "OpenGL initialization failed. Check your graphics driver.";
    else if (log.contains("accessdeniedexception")) hint = "A file was inaccessible. Check folder permissions and whether another game is running.";
    else hint = "No recognized cause. Check the full log for the first error.";
    return QFileInfo(file).fileName() + "   /   " + hint;
}
}
