// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "Application.h"
#include "BuildConfig.h"
#include "minecraft/MinecraftInstance.h"
#include <QBuffer>
#include <QDir>
#include "Cover.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSet>
#include <functional>

namespace Grove {
class Artwork : public QObject {
    QDir dir{ QDir(APPLICATION->dataRoot()).filePath("grove/artwork") };
    QSet<QString> requested;
    int revision = 0;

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
            if (saveCover(&buffer, path) && changed)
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
            const auto url = projectCover(type, project);
            if (!url.isEmpty())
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
                                   : input.open(QIODevice::ReadOnly) && input.size() <= 32 * 1024 * 1024 && saveCover(&input, custom(inst));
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
