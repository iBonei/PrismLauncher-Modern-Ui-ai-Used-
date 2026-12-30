// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "Application.h"
#include "BuildConfig.h"
#include "minecraft/MinecraftInstance.h"
#include <QBuffer>
#include <QDir>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <functional>

namespace Grove {
class Artwork : public QObject {
    QDir dir{ QDir(APPLICATION->dataRoot()).filePath("grove/artwork") };
    QSet<QString> requested;
    int revision = 0;

    static bool save(QIODevice* source, const QString& file)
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

    void fetch(const QUrl& url, bool flame, std::function<void(QByteArray)> done)
    {
        if (!url.isValid() || url.scheme() != "https" || !url.userInfo().isEmpty() || url.port(443) != 443)
            return;
        QNetworkRequest req(url);
        req.setTransferTimeout(15000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        req.setRawHeader("User-Agent", APPLICATION->getUserAgent().toUtf8());
        if (flame)
            req.setRawHeader("x-api-key", APPLICATION->getFlameAPIKey().toUtf8());
        auto* reply = APPLICATION->network()->get(req);
        connect(reply, &QNetworkReply::readyRead, reply, [reply] {
            if (reply->bytesAvailable() > 12 * 1024 * 1024)
                reply->abort();
        });
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
        connect(reply, &QNetworkReply::finished, this, [reply, done] {
            if (!reply->error() && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200)
                done(reply->readAll());
        });
    }

    void request(const QString& type, const QString& id, const QString& path)
    {
        auto store = [this, path](QByteArray data) {
            QBuffer buffer(&data);
            buffer.open(QIODevice::ReadOnly);
            if (save(&buffer, path) && changed)
                changed();
        };
        if (type == "atlauncher") {
            fetch(QUrl(BuildConfig.ATL_DOWNLOAD_SERVER_URL + "launcher/images/" + id), false, store);
            return;
        }
        QString api;
        if (type == "modrinth")
            api = BuildConfig.MODRINTH_PROD_URL + "/project/" + id;
        else if (type == "flame" && !APPLICATION->getFlameAPIKey().isEmpty())
            api = BuildConfig.FLAME_BASE_URL + "/mods/" + id;
        else if (type == "ftb")
            api = BuildConfig.FTB_API_BASE_URL + "/modpack/" + id;
        else
            return;
        fetch(QUrl(api), type == "flame", [this, type, store](const QByteArray& bytes) {
            auto project = QJsonDocument::fromJson(bytes).object();
            if (type == "flame")
                project = project.value("data").toObject();
            if (type == "modrinth" && project.value("project_type").toString() != "modpack")
                return;
            if (type == "flame" && project.value("classId").toInt() != 4471)
                return;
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
                fetch(url, false, store);
        });
    }

   public:
    std::function<void()> changed;
    Artwork() { dir.mkpath("."); }

    QString custom(MinecraftInstance* inst) const
    {
        return dir.filePath("local-" + QString::fromLatin1(inst->uuid().toUtf8().toHex()) + ".png");
    }

    bool replace(MinecraftInstance* inst, const QString& source)
    {
        QFile input(source);
        bool ok = source.isEmpty() ? QFile::remove(custom(inst))
                                   : input.open(QIODevice::ReadOnly) && input.size() <= 32 * 1024 * 1024 && save(&input, custom(inst));
        if (ok)
            ++revision;
        return ok;
    }

    QString cover(MinecraftInstance* inst, bool local)
    {
        auto file = custom(inst);
        if (!local) {
            auto type = inst->getManagedPackType();
            auto id = inst->getManagedPackID();
            static const QRegularExpression valid("^[A-Za-z0-9_-][A-Za-z0-9_.-]{0,127}$");
            if (!inst->isManagedPack() || !valid.match(id).hasMatch() ||
                !QStringList{ "modrinth", "flame", "ftb", "atlauncher" }.contains(type))
                return {};
            file = dir.filePath(type + "-" + QString::fromLatin1(id.toUtf8().toHex()) + ".png");
            if (!QFileInfo::exists(file)) {
                if (!requested.contains(file)) {
                    requested.insert(file);
                    request(type, id, file);
                }
                return {};
            }
        }
        auto url = QUrl::fromLocalFile(file);
        url.setQuery(QString::number(revision));
        return url.toString();
    }
};
}
