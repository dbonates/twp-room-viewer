#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest/QTest>

static int pngCount(const QString &path) {
    return QDir(path).entryList({"*.png"}, QDir::Files).size();
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc == 3) {
        QTemporaryDir dir; if (!dir.isValid()) return 1;
        for (const QString mode : {"first", "second"}) {
            QProcess child;
            child.setProcessChannelMode(QProcess::ForwardedChannels);
            child.start(QCoreApplication::applicationFilePath(), {argv[1], argv[2], dir.path(), mode});
            if (!child.waitForFinished(60000) || child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0) return 1;
        }
        qInfo() << "Two-process capture persistence, shortcut and unavailable folder passed";
        return 0;
    }
    if (argc != 5) return 2;
    const QString base = argv[3], mode = argv[4];
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, base);
    const QString first = QDir(base).filePath("first"), second = QDir(base).filePath("second");
    if (mode == "first" && (!QDir().mkpath(first) || !QDir().mkpath(second))) return 1;
    Viewer viewer;
    if (!viewer.openPath(argv[1]) || !viewer.loadRoom(argv[2])) return 1;
    viewer.show(); app.processEvents();
    auto *action = viewer.findChild<QAction *>("captureAction");
    auto *change = viewer.findChild<QAction *>("changeCaptureDirectory");
    auto *view = dynamic_cast<RoomView *>(viewer.findChild<QGraphicsView *>());
    if (!action || !change || !view || action->shortcut() != QKeySequence(QKeySequence::Save)) return 1;
    int selections = 0;
    viewer.chooseCaptureDirectory = [&](const QString &) { ++selections; return first; };
    if (mode == "first") {
        QTest::keyClick(&viewer, Qt::Key_S, Qt::ControlModifier); app.processEvents();
        if (selections != 1 || pngCount(first) != 1) return 1;
        action->trigger();
        if (selections != 1 || pngCount(first) != 2) return 1;
    } else {
        action->trigger();
        if (selections != 0 || pngCount(first) != 3) return 1;
        viewer.chooseCaptureDirectory = [&](const QString &) { ++selections; return second; };
        change->trigger(); action->trigger();
        if (selections != 1 || pngCount(second) != 1) return 1;
        if (!QDir(second).removeRecursively()) return 1;
        const QRectF frame = view->frame; const QRectF scene = view->scene()->sceneRect();
        viewer.chooseCaptureDirectory = [&](const QString &) { ++selections; return QString(); };
        action->trigger();
        if (selections != 2 || view->frame != frame || view->scene()->sceneRect() != scene) return 1;
        viewer.chooseCaptureDirectory = [&](const QString &) { ++selections; return first; };
        action->trigger();
        if (selections != 3 || pngCount(first) != 4 || view->frame != frame) return 1;
    }
    return 0;
}
