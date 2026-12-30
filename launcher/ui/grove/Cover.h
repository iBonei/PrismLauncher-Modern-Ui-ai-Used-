// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QImageReader>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>
#include <QUrl>

namespace Grove {
inline bool saveCover(QIODevice* source, const QString& file)
{
    QImageReader reader(source);
    reader.setAutoTransform(true);
    auto format = reader.format().toLower();
    if (format != "jpeg" && format != "png" && format != "webp")
        return false;
    auto size = reader.size();
    if (size.isEmpty() || size.width() > 16384 || size.height() > 16384 || qint64(size.width()) * size.height() > 32000000)
        return false;
    if (size.width() > 1920 || size.height() > 1920)
        reader.setScaledSize(size.scaled(1920, 1920, Qt::KeepAspectRatio));
    auto image = reader.read();
    QSaveFile output(file);
    return !image.isNull() && output.open(QIODevice::WriteOnly) && image.save(&output, "PNG") && output.commit();
}

inline QUrl projectCover(const QString& type, QJsonObject project)
{
    if (type == "flame")
        project = project.value("data").toObject();
    if (type == "modrinth" && project.value("project_type").toString() != "modpack")
        return {};
    if (type == "flame" && project.value("classId").toInt() != 4471)
        return {};
    auto gallery = project.value(type == "flame" ? "screenshots" : type == "ftb" ? "art" : "gallery").toArray();
    QString best;
    for (const auto& entry : gallery) {
        auto obj = entry.toObject();
        auto url = obj.value("url").toString();
        if (url.isEmpty())
            continue;
        if (best.isEmpty())
            best = url;
        if (obj.value("featured").toBool() || obj.value("type").toString().toLower() == "splash") {
            best = url;
            break;
        }
    }
    if (best.isEmpty())
        best = type == "flame" ? project.value("logo").toObject().value("url").toString() : project.value("icon_url").toString();
    QUrl url(best);
    auto host = url.host();
    if ((type == "modrinth" && host == "cdn.modrinth.com") ||
        (type == "flame" && host.endsWith(".forgecdn.net")) ||
        (type == "ftb" && (host.endsWith(".feed-the-beast.com") || host.endsWith(".creeper.host") || host.endsWith(".ftbcdn.net"))))
        return url;
    return {};
}
}
