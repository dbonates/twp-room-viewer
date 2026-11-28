#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QProcess>
#include <QTimer>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc != 3) return 2;
    Viewer viewer;
    if (!viewer.openPath(argv[1]) || !viewer.loadRoom(argv[2])) return 1;
    viewer.show(); app.processEvents();
    auto *view = dynamic_cast<RoomView *>(viewer.findChild<QGraphicsView *>());
    auto *overlay = viewer.findChild<QWidget *>("canvasControls");
    auto *canvas = viewer.findChild<QComboBox *>("toolbarPreset");
    auto *inspector = viewer.findChild<QComboBox *>("inspectorPreset");
    auto *center = viewer.findChild<QAction *>("centerCapture");
    auto *third = viewer.findChild<QAction *>("capturePreset2");
    bool menuFound = false;
    for (auto *action : viewer.menuBar()->actions()) if (action->text() == "Captura" && action->menu()) menuFound = true;
    if (!view || overlay || !canvas || !inspector || !center || !third || !menuFound) return 1;
    auto *width = viewer.findChild<QSpinBox *>("captureWidth");
    auto *height = viewer.findChild<QSpinBox *>("captureHeight");
    if (!width || !height) return 1;
    const QList<QSize> sizes = {QSize(320,180), QSize(480,270), QSize(640,360), QSize(1024,576), QSize(1088,612), QSize(1280,720)};
    if (inspector->count() != 7 || canvas->count() != 7) return 1;
    for (int i = 0; i < sizes.size(); ++i) {
        auto *action = viewer.findChild<QAction *>(QString("capturePreset%1").arg(i));
        if (!action || inspector->itemData(i).toSize() != sizes[i]) return 1;
        action->trigger();
        if (!action->isChecked() || canvas->currentIndex() != i || inspector->currentIndex() != i || view->frame.size() != QSizeF(sizes[i]) || width->value() != sizes[i].width() || height->value() != sizes[i].height()) return 1;
    }
    if (qEnvironmentVariableIsSet("ROOM_VIEWER_POPUP_SCREENSHOT")) {
        QTimer::singleShot(1000, [&] {
            QProcess::execute("/usr/sbin/screencapture", {"-x", qEnvironmentVariable("ROOM_VIEWER_POPUP_SCREENSHOT")});
            canvas->hidePopup();
            app.quit();
        });
        QTimer::singleShot(0, canvas, &QComboBox::showPopup);
        app.exec();
    }
    viewer.resize(600, 500); app.processEvents();
    auto *last = viewer.findChild<QAction *>("capturePreset5");
    last->trigger();
    if (view->frame.size() != QSizeF(1280, 720)) return 1;
    canvas->setCurrentIndex(1);
    if (inspector->currentIndex() != 1 || view->frame.size() != QSizeF(480, 270)) return 1;
    third->trigger();
    if (inspector->currentIndex() != 2 || canvas->currentIndex() != 2 || !third->isChecked() || view->frame.size() != QSizeF(640, 360)) return 1;
    inspector->setCurrentIndex(0);
    auto *first = viewer.findChild<QAction *>("capturePreset0");
    if (canvas->currentIndex() != 0 || !first || !first->isChecked()) return 1;
    center->trigger();
    const QSize room = view->viewport()->size();
    if (view->frame.topLeft() != QPointF((room.width() - 320) / 2, (room.height() - 180) / 2)) return 1;
    if (qEnvironmentVariableIsSet("ROOM_VIEWER_SCREENSHOT")) viewer.grab().save(qEnvironmentVariable("ROOM_VIEWER_SCREENSHOT"));
    qInfo() << "Toolbar selector, capture menu, synchronization and centering passed";
    return 0;
}
