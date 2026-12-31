// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "Application.h"
#include "settings/SettingsObject.h"
#include "Cover.h"
#include "Diagnosis.h"
#include <QDesktopServices>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QCoreApplication>
#include <QDir>
#include <QWindow>
#include <QWidget>
#include <QMouseEvent>
#include <QTimer>

namespace Grove {
class Desktop : public QObject {
    QString updateUrl;
    QString wall = QDir(APPLICATION->dataRoot()).filePath("grove/background.png");
    int revision = 0;
   public:
    QWidget* frame = nullptr;
    QObject* root = nullptr;
    void initialize(QWidget* widget, QObject* object)
    {
        root = object;
        frame = widget;
        widget->installEventFilter(this);
#ifdef Q_OS_WIN
        root->setProperty("chrome",true);
#endif
        background();
        if (APPLICATION->settings()->get("GroveAutoCheck").toBool())
            QTimer::singleShot(3500,this,[this]{ check(); });
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
#ifdef Q_OS_WIN
        if (watched==frame && (event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonDblClick)) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button()!=Qt::LeftButton) return false;
            auto* win = frame->window();
            auto* handle = win->windowHandle();
            if (!handle || win->isFullScreen()) return false;
            const auto pos = mouse->position();
            Qt::Edges edges;
            if (pos.x()<6) edges |= Qt::LeftEdge;
            if (pos.x()>frame->width()-6) edges |= Qt::RightEdge;
            if (pos.y()<6) edges |= Qt::TopEdge;
            if (pos.y()>frame->height()-6) edges |= Qt::BottomEdge;
            if (edges && !win->isMaximized()) return handle->startSystemResize(edges);
            if (pos.y()<34 && pos.x()<frame->width()-144) {
                if (event->type()==QEvent::MouseButtonDblClick) {
                    win->isMaximized()?win->showNormal():win->showMaximized();
                    return true;
                }
                return handle->startSystemMove();
            }
        }
#endif
        return false;
    }

    void background()
    {
        if (!QFileInfo::exists(wall)) {
            root->setProperty("wallpaper",QString());
            return;
        }
        auto path = wall;
        int blur = APPLICATION->settings()->get("GroveBlur").toInt();
        if (blur>0) {
            auto small = QImage(wall).scaled(QSize(1920,1920)/blur, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            path += ".soft.png";
            if (!small.save(path)) path = wall;
        }
        auto url = QUrl::fromLocalFile(path);
        url.setQuery(QString::number(++revision));
        root->setProperty("wallpaper",url.toString());
    }

    void setBackground(const QString& path)
    {
        QFile file(path);
        if (path.isEmpty()) {
            QFile::remove(wall);
            QFile::remove(wall+".soft.png");
        } else if (!file.open(QIODevice::ReadOnly) || file.size()>32*1024*1024 || !saveCover(&file,wall)) {
            root->setProperty("notice","Could not read this image.");
            return;
        }
        background();
    }

    void openUpdate() { if (!updateUrl.isEmpty()) QDesktopServices::openUrl(QUrl(updateUrl)); }

    void check()
    {
        root->setProperty("updateText","Checking for Grove builds…");
        const auto repo = QString("iBonei/PrismLauncher-Modern-Ui-ai-Used-");
        QNetworkRequest req(QUrl("https://api.github.com/repos/"+repo+
            "/actions/workflows/studio-check.yml/runs?branch=prism12-studio&status=success&event=push&per_page=1"));
        req.setTransferTimeout(12000);
        req.setRawHeader("User-Agent","Grove-Desktop");
        auto* reply = APPLICATION->network()->get(req);
        connect(reply,&QNetworkReply::finished,reply,&QObject::deleteLater);
        connect(reply,&QNetworkReply::finished,this,[this,reply,repo] {
            auto run = QJsonDocument::fromJson(reply->readAll()).object().value("workflow_runs").toArray().at(0).toObject();
            QFile file(QCoreApplication::applicationDirPath()+"/grove-build.txt");
            int installed = file.open(QIODevice::ReadOnly)?file.readAll().trimmed().toInt():0;
            int latest = run.value("run_number").toInt();
            if (reply->error() || !latest || !run.value("id").toInteger()) {
                root->setProperty("updateText","Unable to check GitHub. Try again later.");
                return;
            }
            updateUrl = latest>installed ? "https://github.com/"+repo+"/actions/runs/"+QString::number(run.value("id").toInteger()) : QString();
            root->setProperty("updateReady",!updateUrl.isEmpty());
            root->setProperty("updateText",latest>installed ? tr("Grove build %1 is available").arg(latest) : tr("Grove is up to date"));
            if (latest>installed) root->setProperty("notice","Grove update available in Settings");
        });
    }
};

}
