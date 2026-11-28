#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QTemporaryDir>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc != 3) { qCritical() << "usage: test_canvas_gestures PACK ROOM"; return 2; }
    Viewer viewer;
    if (!viewer.openPath(argv[1]) || !viewer.loadRoom(argv[2])) return 1;
    viewer.show();
    app.processEvents(); viewer.centerFrame(); viewer.fitRoom();
    auto *view = viewer.findChild<QGraphicsView *>();
    if (!view) return 1;
    QTemporaryDir dir;
    const QString beforePath = dir.filePath("before.png"), afterPath = dir.filePath("after.png");
    if (!dir.isValid() || !viewer.exportPng(beforePath)) return 1;
    const QPoint cursor(view->viewport()->width() * 2 / 3, view->viewport()->height() / 2);
    auto *roomView = dynamic_cast<RoomView *>(view);
    if (!roomView || viewer.findChild<QWidget *>("canvasControls")) return 1;
    Qt::KeyboardModifiers currentModifiers = Qt::NoModifier;
    roomView->gestureModifiers = [&] { return currentModifiers; };
    auto zoom = [&](qreal amount, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        currentModifiers = modifiers;
        QNativeGestureEvent event(Qt::ZoomNativeGesture, QPointingDevice::primaryPointingDevice(), 2,
                                  cursor, cursor, view->viewport()->mapToGlobal(cursor), amount, {});
        // Match Cocoa: the gesture itself contains no Command modifier.
        QApplication::sendEvent(view->viewport(), &event);
    };
    const QRectF fixedFrame = roomView->frame;
    const qreal initialScale = view->transform().m11();
    // Zoom in enough that the scene can scroll, then check the anchor away from its edges.
    zoom(10.0);
    const QPointF anchor = view->mapToScene(cursor);
    const qreal zoomedScale = view->transform().m11();
    zoom(0.2);
    if (zoomedScale <= initialScale || view->transform().m11() <= zoomedScale ||
        QLineF(anchor, view->mapToScene(cursor)).length() * view->transform().m11() > 2.0) {
        qCritical() << "zoom or cursor anchor failed"; return 1;
    }
    const int scrollBefore = view->horizontalScrollBar()->value();
    QWheelEvent wheel(cursor, view->viewport()->mapToGlobal(cursor), QPoint(-45, 0), {},
                      Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
    QApplication::sendEvent(view->viewport(), &wheel);
    if (view->horizontalScrollBar()->value() != scrollBefore + 45) {
        qCritical() << "horizontal pixel scroll failed"; return 1;
    }
    const int verticalBefore = view->verticalScrollBar()->value();
    QWheelEvent verticalWheel(cursor, view->viewport()->mapToGlobal(cursor), QPoint(0, -35), {},
                              Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
    QApplication::sendEvent(view->viewport(), &verticalWheel);
    if (view->verticalScrollBar()->value() != verticalBefore + 35) {
        qCritical() << "vertical pixel scroll failed"; return 1;
    }
    const qreal beforeOut = view->transform().m11();
    zoom(-0.2);
    if (view->transform().m11() >= beforeOut || !viewer.exportPng(afterPath) ||
        QImage(beforePath) == QImage(afterPath) || roomView->frame != fixedFrame) {
        qCritical() << "zoom out, fixed frame or changed export failed" << beforeOut << view->transform().m11() << (QImage(beforePath) == QImage(afterPath)) << roomView->frame << fixedFrame; return 1;
    }
    for (int i = 0; i < 100; ++i) zoom(0.5);
    if (view->transform().m11() > 32.001) { qCritical() << "maximum zoom failed"; return 1; }
    for (int i = 0; i < 100; ++i) zoom(-0.5);
    if (view->transform().m11() < 0.0499) { qCritical() << "minimum zoom failed"; return 1; }
    viewer.fitRoom();
    if (view->transform().m11() <= 0.05 || view->transform().m11() >= 1.0) {
        qCritical() << "fit reset failed"; return 1;
    }
    auto *preset = viewer.findChild<QComboBox *>("inspectorPreset");
    auto *width = viewer.findChild<QSpinBox *>("captureWidth");
    auto *height = viewer.findChild<QSpinBox *>("captureHeight");
    if (!preset || !width || !height) return 1;
    preset->setCurrentIndex(5); viewer.centerFrame();
    const QRectF largeFrame = roomView->frame;
    const QString largeBefore = dir.filePath("large-before.png"), largeAfter = dir.filePath("large-after.png");
    if (!viewer.exportPng(largeBefore)) return 1;
    const QPointF workspaceAnchor = roomView->viewportToWorkspace(cursor);
    zoom(-0.5, Qt::ControlModifier);
    if (qAbs(roomView->workspaceScale - 0.5) > 0.001 ||
        QLineF(workspaceAnchor, roomView->viewportToWorkspace(cursor)).length() > 3 ||
        roomView->viewportFrame().size() != QSizeF(640, 360)) {
        qCritical() << "workspace zoom or anchor failed" << roomView->workspaceScale; return 1;
    }
    QWheelEvent workspacePan(cursor, view->viewport()->mapToGlobal(cursor), QPoint(-45, -35), {},
                             Qt::NoButton, Qt::ControlModifier, Qt::ScrollUpdate, false);
    const QRectF displayedBeforePan = roomView->viewportFrame();
    QApplication::sendEvent(view->viewport(), &workspacePan);
    if (roomView->viewportFrame().topLeft() != displayedBeforePan.topLeft() + QPointF(-45, -35) ||
        roomView->frame != largeFrame || !viewer.exportPng(largeAfter) ||
        QImage(largeBefore) != QImage(largeAfter) || QImage(largeAfter).size() != QSize(1280, 720)) {
        qCritical() << "workspace pan or crop changed" << roomView->viewportFrame(); return 1;
    }
    app.processEvents();
    viewer.grab().save("/tmp/room-viewer-workspace-gesture.png");
    const QPointF dragAt = roomView->viewportFrame().center();
    QMouseEvent press(QEvent::MouseButtonPress, dragAt, view->viewport()->mapToGlobal(dragAt.toPoint()), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &press);
    QMouseEvent move(QEvent::MouseMove, dragAt + QPointF(20, 15), view->viewport()->mapToGlobal((dragAt + QPointF(20, 15)).toPoint()), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &move);
    QMouseEvent release(QEvent::MouseButtonRelease, dragAt + QPointF(20, 15), view->viewport()->mapToGlobal((dragAt + QPointF(20, 15)).toPoint()), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &release);
    if (roomView->frame.topLeft() != largeFrame.topLeft() + QPointF(40, 30)) {
        qCritical() << "drag under workspace zoom failed" << roomView->frame; return 1;
    }
    const QRectF shownFrame = roomView->viewportFrame();
    const QString roomBefore = dir.filePath("room-before.png"), roomAfter = dir.filePath("room-after.png");
    if (!viewer.exportPng(roomBefore)) return 1;
    zoom(0.2);
    QWheelEvent roomPan(cursor, view->viewport()->mapToGlobal(cursor), QPoint(-25, -15), {},
                        Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate, false);
    QApplication::sendEvent(view->viewport(), &roomPan);
    if (roomView->viewportFrame() != shownFrame || !viewer.exportPng(roomAfter) || QImage(roomBefore) == QImage(roomAfter)) {
        qCritical() << "room gesture or fixed workspace failed"; return 1;
    }
    width->setValue(4096); height->setValue(4096); viewer.centerFrame();
    const QString customBefore = dir.filePath("custom-before.png"), customAfter = dir.filePath("custom-after.png");
    if (!viewer.exportPng(customBefore)) return 1;
    zoom(-0.5, Qt::ControlModifier);
    QApplication::sendEvent(view->viewport(), &workspacePan);
    if (!viewer.exportPng(customAfter) || QImage(customBefore).size() != QSize(4096, 4096) || QImage(customBefore) != QImage(customAfter)) {
        qCritical() << "custom crop changed under workspace transform"; return 1;
    }
    qInfo() << "Command zoom and pan preserve 1280x720 and 4096x4096 crops; frame drag and unmodified gestures passed";
    qInfo() << "Zoom anchor, pixel pan, fixed controls and changed export passed" << QImage(afterPath).size();
    return 0;
}
