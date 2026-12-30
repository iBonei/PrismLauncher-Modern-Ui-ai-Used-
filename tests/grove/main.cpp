// SPDX-License-Identifier: GPL-3.0-only
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QQuickWidget>
#include <QQuickItem>
#include <QQmlEngine>
#include <QTimer>

int main(int argc, char** argv)
{
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext&, const QString& s) { fprintf(stderr, "%s\n", qPrintable(s)); });
    QApplication app(argc, argv);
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
    render("home", "first-run");
    view.resize(800,560);
    render("home", "compact");
    render("library", "empty");
    view.resize(1100,720);
    root->setProperty("versions", QVariantList{QVariantMap{{"kind","release"},{"name","1.21.1"}}});
    root->setProperty("items", QVariantList{QVariantMap{{"key","sample"},{"name","Survival"},{"played","7h"},{"version","1.21.1"},
        {"running",false},{"playable",true},{"editable",true},{"pinned",true},{"icon","qrc:/grove/Mark.svg"},{"last",1},{"date",""},{"group",""}}});
    root->setProperty("selectedKey", "sample");
    root->setProperty("packs", QVariantList{QVariantMap{{"title","Sample pack"},{"description","Example description"}}});
    root->setProperty("profiles", QVariantList{QVariantMap{{"name","Player"},{"key","test"},{"online",true},{"busy",false},{"inUse",false},{"current",true}}});
    root->setProperty("accountName", "Player");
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
    render("instance", "overview");
    auto* scene = root->findChild<QQuickItem*>("instanceScene");
    if (!scene || !scene->property("source").toUrl().isEmpty())
        ++failures;
    auto sample = root->property("items").toList().first().toMap();
    QImage fixture(128, 64, QImage::Format_RGB32);
    fixture.fill(Qt::darkGreen);
    fixture.save("captures/test-cover.png");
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
    for (QString route : {"accounts","tools","create"})
        render(route, route + "-compact");
    return failures ? 3 : 0;
}
