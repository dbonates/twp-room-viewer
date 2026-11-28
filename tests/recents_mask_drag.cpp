#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QTemporaryDir>
#include <QTimer>
#include <QProcess>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc == 4 && QString(argv[1]) == "--verify-settings") {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, argv[2]);
        Viewer restarted; auto *recent = restarted.findChild<QMenu *>("recentMenu");
        qInfo() << "restart menu" << (recent ? recent->actions().size() : -1) << (recent ? recent->actions().first()->text() : QString()) << argv[3];
        return recent && recent->actions().size() == 1 && recent->actions().first()->text() == argv[3] ? 0 : 1;
    }
    if (argc != 3) return 2;
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
    const QString path = QFileInfo(argv[1]).absoluteFilePath();
    {
        Viewer first;
        if (!first.openPath(path) || !first.loadRoom(argv[2])) return 1;
    }
    QProcess restart; restart.start(QCoreApplication::applicationFilePath(), {"--verify-settings", dir.path(), path});
    if (!restart.waitForFinished(30000) || restart.exitStatus() != QProcess::NormalExit || restart.exitCode() != 0) { qCritical() << "restart failed" << restart.exitCode() << restart.readAllStandardError(); return 1; }
    Viewer viewer;
    auto *menu = viewer.findChild<QMenu *>("recentMenu");
    if (!menu || menu->actions().size() != 1 || menu->actions().first()->text() != path) return 1;
    menu->actions().first()->trigger();
    if (!viewer.loadRoom(argv[2])) return 1;
    viewer.show(); app.processEvents(); viewer.centerFrame(); viewer.fitRoom(); app.processEvents();
    auto *view = dynamic_cast<RoomView *>(viewer.findChild<QGraphicsView *>());
    auto *slider = viewer.findChild<QSlider *>("maskOpacity");
    if (!view || !slider || !slider->parentWidget()->inherits("QToolBar")) return 1;
    const QString before = dir.filePath("before.png"), after = dir.filePath("after.png"), moved = dir.filePath("moved.png");
    slider->setValue(0); app.processEvents();
    const QImage clear = view->viewport()->grab().toImage();
    if (!viewer.exportPng(before)) return 1;
    slider->setValue(100); app.processEvents();
    const QImage shaded = view->viewport()->grab().toImage();
    if (clear == shaded || !viewer.exportPng(after) || QImage(before) != QImage(after)) return 1;
    const QRectF frame = view->frame;
    const QTransform transform = view->viewportTransform();
    const QPoint center = frame.center().toPoint(), delta(35, 20);
    auto mouse = [&](QEvent::Type type, QPoint pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
        QMouseEvent event(type, pos, view->viewport()->mapToGlobal(pos), button, buttons, Qt::NoModifier);
        QApplication::sendEvent(view->viewport(), &event);
    };
    mouse(QEvent::MouseButtonPress, center, Qt::LeftButton, Qt::LeftButton);
    mouse(QEvent::MouseMove, center + delta, Qt::NoButton, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, center + delta, Qt::LeftButton, Qt::NoButton);
    if (view->frame.topLeft() != frame.topLeft() + delta || view->viewportTransform() != transform ||
        !viewer.exportPng(moved) || QImage(moved).size() != frame.size().toSize() || QImage(moved) == QImage(before)) return 1;
    const QString title = viewer.windowTitle();
    const QRectF current = view->frame;
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "Bonates", "Room Viewer");
    settings.setValue("recentFiles", QStringList{dir.filePath("removed.ggpack1"), path}); settings.sync();
    Viewer later;
    auto *laterMenu = later.findChild<QMenu *>("recentMenu");
    if (!laterMenu || laterMenu->actions().size() != 2) return 1;
    laterMenu->actions().last()->trigger();
    const QString laterTitle = later.windowTitle();
    QTimer::singleShot(0, [] { for (QWidget *w : QApplication::topLevelWidgets()) if (auto *box = qobject_cast<QMessageBox *>(w)) box->accept(); });
    QAction *missing = nullptr;
    for (auto *action : laterMenu->actions()) if (action->text() == dir.filePath("removed.ggpack1")) missing = action;
    if (!missing) return 1;
    missing->trigger();
    if (later.windowTitle() != laterTitle || viewer.windowTitle() != title || view->frame != current || !later.loadRoom(argv[2])) return 1;
    if (qEnvironmentVariableIsSet("ROOM_VIEWER_SCREENSHOT")) viewer.grab().save(qEnvironmentVariable("ROOM_VIEWER_SCREENSHOT"));
    qInfo() << "Persistent recent menu, failed reopen, mask pixels/export and center drag passed";
    return 0;
}
