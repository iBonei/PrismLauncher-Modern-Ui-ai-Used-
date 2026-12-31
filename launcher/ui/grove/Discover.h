// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Application.h"
#include "BuildConfig.h"
#include "minecraft/PackProfile.h"
#include "minecraft/MinecraftInstance.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QRegularExpression>

namespace Grove {
inline QString catalogImage(const QString& link, bool flame)
{
    QUrl url(link);
    if (url.scheme() != "https" || !url.userInfo().isEmpty() || url.port(443) != 443)
        return {};
    return (flame ? url.host().endsWith(".forgecdn.net") : url.host()=="cdn.modrinth.com") ? link : QString();
}

class Discovery : public QObject {
    int serial = 0;
   public:
    QVariantList results;
    QString type, target;
    bool curse = false;

    void search(QObject* root, const QString& term, MinecraftInstance* inst)
    {
        const int token = ++serial;
        type = root->property("category").toString();
        curse = root->property("curse").toBool();
        target = inst ? inst->id() : QString();
        results.clear();
        root->setProperty("packs",results);
        QString version, loader;
        if (inst && inst->getPackProfile() && type != "modpack") {
            auto* profile = inst->getPackProfile();
            version = profile->getComponentVersion("net.minecraft");
            if (type=="mod") {
                const auto list = profile->getModLoadersList();
                if (!list.isEmpty()) loader = ModPlatform::getModLoaderAsString(list.first()).toLower();
            }
        }
        QUrl url(curse ? BuildConfig.FLAME_BASE_URL + "/mods/search" : BuildConfig.MODRINTH_PROD_URL + "/search");
        QUrlQuery query;
        auto encoded = QString::fromLatin1(QUrl::toPercentEncoding(term.trimmed().left(100)));
        if (curse) {
            query.addQueryItem("gameId","432");
            query.addQueryItem("classId",type=="mod"?"6":type=="shader"?"6552":type=="resourcepack"?"12":"4471");
            query.addQueryItem("searchFilter",encoded);
            query.addQueryItem("sortField","6");
            query.addQueryItem("sortOrder","desc");
            query.addQueryItem("pageSize","36");
            if (!version.isEmpty()) query.addQueryItem("gameVersion", version);
            const QMap<QString,QString> loaders{{"fabric","4"},{"forge","1"},{"quilt","5"},{"neoforge","6"}};
            if (loaders.contains(loader)) query.addQueryItem("modLoaderType", loaders.value(loader));
        } else {
            QJsonArray facets;
            facets.append(QJsonArray{QString("project_type:") + type});
            if (!version.isEmpty()) facets.append(QJsonArray{QString("versions:") + version});
            if (!loader.isEmpty()) facets.append(QJsonArray{QString("categories:") + loader});
            query.addQueryItem("facets", QString::fromUtf8(QJsonDocument(facets).toJson(QJsonDocument::Compact)));
            query.addQueryItem("query",encoded);
            query.addQueryItem("index","downloads");
            query.addQueryItem("limit","36");
        }
        url.setQuery(query);
        QNetworkRequest req(url);
        req.setTransferTimeout(15000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setRawHeader("User-Agent",APPLICATION->getUserAgent().toUtf8());
        if (curse) req.setRawHeader("x-api-key",APPLICATION->getFlameAPIKey().toUtf8());
        auto* reply = APPLICATION->network()->get(req);
        connect(reply,&QNetworkReply::finished,reply,&QObject::deleteLater);
        connect(reply,&QNetworkReply::finished,this,[this,reply,root,token] {
            if (token != serial) return;
            auto data = QJsonDocument::fromJson(reply->readAll()).object().value(curse?"data":"hits");
            for (const auto& result : data.toArray()) {
                const auto p = result.toObject();
                auto id = p.value(curse?"id":"project_id").toVariant().toString();
                static const QRegularExpression valid("^[A-Za-z0-9_-]{1,100}$");
                if (!valid.match(id).hasMatch()) continue;
                const auto gallery = p.value(curse?"screenshots":"gallery").toArray();
                QStringList images;
                auto featured = catalogImage(p.value("featured_gallery").toString(),curse);
                if (!featured.isEmpty()) images.append(featured);
                for (const auto& item : gallery) {
                    auto image = catalogImage(curse?item.toObject().value("url").toString():item.toString(),curse);
                    if (!image.isEmpty() && !images.contains(image)) images.append(image);
                    if (images.size()>=8) break;
                }
                const auto authors = p.value("authors").toArray();
                auto icon = curse?p.value("logo").toObject().value("thumbnailUrl"):p.value("icon_url");
                results.append(QVariantMap{{"project_id",id},{"title",p.value(curse?"name":"title").toString()},
                    {"author",curse ? authors.at(0).toObject().value("name").toString() : p.value("author").toString()},
                    {"description",p.value(curse?"summary":"description").toString()},
                    {"shots",images},{"icon_url",catalogImage(icon.toString(),curse)},
                    {"file",p.value("mainFileId").toVariant().toString()},
                    {"count",QLocale().toString(p.value(curse?"downloadCount":"downloads").toInteger())}});
            }
            root->setProperty("packs",results);
            root->setProperty("searchError",bool(reply->error()) || !data.isArray());
            root->setProperty("searching",false);
        });
    }
};
}
