// SPDX-License-Identifier: GPL-3.0-only
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QQuickWidget>
#include <QQuickItem>
#include <QQmlEngine>
#include <QTimer>
#include <QBuffer>
#include "../../launcher/ui/grove/Cover.h"
#include "../../launcher/ui/grove/Copy.h"
#include "../../launcher/ui/grove/Diagnosis.h"

int main(int argc, char** argv)
{
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& s) { fprintf(stderr, "%s\n", qPrintable(s)); });
    QApplication app(argc, argv);
    QTemporaryDir test;
    if (!test.isValid()) return 9;
    QDir tree(test.path());
    tree.mkpath("source/.minecraft/logs");
    QFile marker(tree.filePath("source/instance.cfg"));
    if (!marker.open(QIODevice::WriteOnly) || marker.write("[General]")<=0) return 10;
    marker.close();
    QFile trace(tree.filePath("source/.minecraft/logs/latest.log"));
    if (!trace.open(QIODevice::WriteOnly) || trace.write("java.lang.OutOfMemoryError")<=0) return 11;
    trace.close();
    if (!Grove::copyTree(tree.filePath("source"),tree.filePath("imported")) ||
        Grove::copyTree(tree.filePath("source"),tree.filePath("imported")) ||
        Grove::copyTree(tree.filePath("source"),tree.filePath("source/nested")) ||
        !tree.exists("source/instance.cfg") || !tree.exists("imported/instance.cfg") ||
        !Grove::diagnose(tree.filePath("imported/.minecraft")).contains("Memory")) return 12;
    QQuickWidget view;
    int failures = 0;
    QObject::connect(view.engine(), &QQmlEngine::warnings, &view, [&](const QList<QQmlError>& errors) {
        for (const auto& warning : errors) {
            qWarning() << warning;
            failures++;
        }
    });
    view.setResizeMode(QQuickWidget::SizeRootObjectToView);
    view.resize(1000, 750);
    view.setSource(QUrl("qrc:/grove/Home.qml"));
    if (view.status()!=QQuickWidget::Ready || !view.rootObject()) {
        for (const auto& error : view.errors()) fprintf(stderr, "%s\n", qPrintable(error.toString()));
        return 1;
    }
    view.show();
    auto* root = view.rootObject();
    if (root->metaObject()->indexOfSignal("command(QString,QString)") < 0)
        return 2;
    QDir().mkpath("captures");
    auto render = [&](const QString& route, const QString& name) {
        root->setProperty("route", route);
        QEventLoop loop;
        QTimer::singleShot(350, &loop, &QEventLoop::quit);
        loop.exec();
        auto frame = view.grabFramebuffer();
        if (frame.isNull() || !frame.save("captures/" + name + ".png"))
            ++failures;
    };
    root->setProperty("chrome",true);
    root->setProperty("prefs",QVariantMap{{"GroveAccent","#bbf57d"},{"GroveAutoCheck",true},{"GroveBackups",true},{"GroveDim",75},{"GroveBlur",12}});
    render("home", "first-run");
    view.resize(800,560);
    render("home", "compact");
    render("library", "empty");
    view.resize(1100,720);
    root->setProperty("versions", QVariantList{QVariantMap{{"kind","release"},{"name","1.21.1"}}});
    QVariantMap sample{{"key","sample"},{"name","Survival"},{"played","7h"},{"version","1.21.1"},
        {"running",false},{"playable",true},{"editable",true},{"pinned",true},{"icon","qrc:/grove/Mark.svg"},{"last",1},{"date",""},{"group",""}};
    root->setProperty("items", QVariantList{sample});
    root->setProperty("selectedKey", "sample");
    root->setProperty("packs", QVariantList{QVariantMap{{"title","Sample pack"},{"description","Example description"}}});
    root->setProperty("profiles", QVariantList{QVariantMap{{"name","Player"},{"key","test"},{"online",true},{"busy",false},{"inUse",false},{"current",true}}});
    root->setProperty("accountName", "Player");
    root->setProperty("pending",1);
    root->setProperty("downloads",QVariantList{QVariantMap{{"name","Sodium   /   Survival"},{"state","Downloading"},{"number",1},{"ratio",0.36},{"detail","3 MB/s   ·   2 s left"}},
        QVariantMap{{"name","Iris   /   Survival"},{"state","Installed"},{"number",0},{"ratio",1.0},{"detail","Today"}}});
    render("downloads","downloads");
    root->setProperty("loaderName", "Fabric");
    root->setProperty("builds", QStringList{"0.16.10", "0.16.9"});
    root->setProperty("buildName", "0.16.10");
    root->setProperty("loadingBuilds", false);
    QVariantList actions;
    for (const QString& section : {"Folders","Edit","Help","View"})
        actions.append(QVariantMap{{"section",section},{"title",section+" action"},{"index",1},{"checked",false},{"available",true},{"shortcut",""}});
    root->setProperty("toolsList",actions);
    root->setProperty("optionList",actions);
    root->setProperty("directories",QStringList{"instances"});
    for (QString route : {"home","library","instance","discover","settings","create","tools","options","accounts","sources","importer"})
        render(route, route);
    root->setProperty("category","mod");
    root->setProperty("target","sample");
    render("discover","filtered");
    root->setProperty("category","modpack");
    render("instance", "overview");
    auto* scene = root->findChild<QQuickItem*>("instanceScene");
    if (!scene || !scene->property("source").toUrl().isEmpty())
        ++failures;
    QImage fixture(128, 64, QImage::Format_RGB32);
    fixture.fill(Qt::darkGreen);
    QBuffer encoded;
    encoded.open(QIODevice::ReadWrite);
    fixture.save(&encoded, "PNG");
    encoded.seek(0);
    if (!Grove::saveCover(&encoded, "captures/test-cover.png"))
        return 4;
    QBuffer corrupt;
    corrupt.setData("Not an image");
    corrupt.open(QIODevice::ReadOnly);
    if (Grove::saveCover(&corrupt, "captures/test-cover.png"))
        return 5;
    const QString expected = "https://cdn.modrinth.com/data/pack/art.png";
    QJsonObject pack{{"project_type","modpack"},{"gallery",QJsonArray{
        QJsonObject{{"url","https://cdn.modrinth.com/other.png"}}, QJsonObject{{"url",expected},{"featured",true}}}}};
    if (Grove::projectCover("modrinth",pack).toString()!=expected)
        return 6;
    pack.insert("project_type","mod");
    if (!Grove::projectCover("modrinth",pack).isEmpty() || !Grove::projectCover("modrinth",{}).isEmpty())
        return 7;
    pack = QJsonObject{{"project_type","modpack"},{"icon_url","https://cdn.modrinth.com.example.org/image.png"}};
    if (!Grove::projectCover("modrinth",pack).isEmpty())
        return 8;
    auto local = QUrl::fromLocalFile(QDir::current().absoluteFilePath("captures/test-cover.png"));
    local.setQuery("1");
    sample.insert("cover", local.toString());
    sample.insert("customArt", true);
    root->setProperty("items", QVariantList{sample});
    render("instance", "custom");
    if (!scene || scene->property("source").toUrl() != local || scene->property("status").toInt()!=1)
        ++failures;
    root->setProperty("entries", QVariantList{QVariantMap{{"name","Sodium"},{"key","sodium.jar"},{"info","0.6.0"},{"enabled",true}},
        QVariantMap{{"name","Iris"},{"key","iris.jar"},{"info","1.8.0"},{"enabled",false}}});
    for (QString section : {"mods","resourcepacks","shaderpacks","worlds","memory","console"}) {
        root->setProperty("editorTab", section);
        render("instance",section);
    }
    root->setProperty("editorTab","overview");
    view.resize(800,560);
    render("instance","custom-compact");
    auto plain = sample;
    plain.remove("cover");
    plain.insert("key","plain");
    plain.insert("name","Vanilla");
    plain.insert("customArt",false);
    root->setProperty("items", QVariantList{sample,plain});
    render("library","mixed");
    root->setProperty("layoutMode",2);
    render("library","details");
    for (QString route : {"accounts","tools","create","settings","downloads","discover"})
        render(route, route + "-compact");
    return failures ? 3 : 0;
}
