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
    for (QString route : {"home","library","instance","discover","settings","create"})
        render(route, route);
    return failures ? 3 : 0;
}
