#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QLineEdit>
#include <QTemporaryDir>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc != 3) return 2;
    Viewer viewer;
    if (!viewer.openPath(argv[1]) || !viewer.loadRoom(argv[2])) return 1;
    viewer.show(); app.processEvents(); viewer.fitRoom();
    auto *view = dynamic_cast<RoomView *>(viewer.findChild<QGraphicsView *>());
    auto *tree = viewer.findChild<QTreeWidget *>();
    auto *preset = viewer.findChild<QComboBox *>("inspectorPreset");
    auto *center = viewer.findChild<QAction *>("centerCapture");
    if (!view || !tree || !preset || !center) return 1;
    QTemporaryDir dir; if (!dir.isValid()) return 1;
    const QDateTime stamp = QDateTime::fromString("2026-11-23T12:34:56.789", Qt::ISODateWithMs);
    QString first = Viewer::uniqueCapturePath(dir.path(), "AStreet.wimpy", stamp);
    if (!first.endsWith("AStreet_2026-11-23_12-34-56-789.png") || !viewer.exportPng(first)) return 1;
    QFile original(first); if (!original.open(QIODevice::ReadOnly)) return 1;
    const QByteArray bytes = original.readAll(); original.close();
    if (viewer.exportPng(first)) { qCritical() << "overwrite succeeded"; return 1; }
    QString second = Viewer::uniqueCapturePath(dir.path(), "AStreet.wimpy", stamp);
    if (first == second || !second.endsWith("_1.png") || !viewer.exportPng(second)) return 1;
    QFile f(first); if (!f.open(QIODevice::ReadOnly) || f.readAll() != bytes) return 1;
    // The selected output folder can differ from the working directory and already contain a capture.
    QDir destination(dir.path()); if (!destination.mkdir("chosen")) return 1;
    const QString chosen = destination.filePath("chosen");
    const QString occupied = Viewer::uniqueCapturePath(chosen, "AStreet.wimpy", stamp);
    if (!viewer.exportPng(occupied)) return 1;
    const QString chosenPath = Viewer::uniqueCapturePath(chosen, "AStreet.wimpy", stamp);
    if (chosenPath == occupied || !chosenPath.endsWith("_1.png") || !viewer.exportPng(chosenPath)) return 1;
    QString later = Viewer::uniqueCapturePath(dir.path(), "AStreet.wimpy", stamp.addMSecs(1));
    if (later == first || later == second || !viewer.exportPng(later)) return 1;
    // Dragging the viewport border updates its position, independent of scene scale.
    center->trigger(); const QRectF oldFrame = view->frame;
    const QTransform roomTransform = view->viewportTransform();
    QPoint start = (oldFrame.topLeft() + QPointF(oldFrame.width()/2, 0)).toPoint();
    QPoint end = start + QPoint(25, 15);
    QMouseEvent down(QEvent::MouseButtonPress, start, start, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent move(QEvent::MouseMove, end, end, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent up(QEvent::MouseButtonRelease, end, end, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &down); QApplication::sendEvent(view->viewport(), &move); QApplication::sendEvent(view->viewport(), &up);
    if (view->frame.topLeft() != oldFrame.topLeft() + QPointF(25, 15) || view->viewportTransform() != roomTransform) return 1;
    const QString draggedPath = dir.filePath("dragged.png");
    if (!viewer.exportPng(draggedPath)) return 1;
    QImage draggedExpected(oldFrame.size().toSize(), QImage::Format_ARGB32_Premultiplied); draggedExpected.fill(Qt::transparent);
    { QPainter p(&draggedExpected); const QRectF target = view->viewportTransform().mapRect(view->scene()->sceneRect()).translated(-view->frame.topLeft());
      view->scene()->render(&p, target, view->scene()->sceneRect(), Qt::IgnoreAspectRatio); }
    if (QImage(draggedPath).convertToFormat(draggedExpected.format()) != draggedExpected || QImage(draggedPath) == QImage(first)) return 1;
    for (int i=0; i<6; ++i) {
        preset->setCurrentIndex(i); center->trigger();
        view->scale(1.35, 1.35);
        view->horizontalScrollBar()->setValue(view->horizontalScrollBar()->value() + 30);
        const QSize size = preset->currentData().toSize();
        const QString path = dir.filePath(QString("crop%1.png").arg(i));
        if (!viewer.exportPng(path)) return 1;
        QImage expected(size, QImage::Format_ARGB32_Premultiplied); expected.fill(Qt::transparent);
        { QPainter p(&expected); const QRectF target = view->viewportTransform().mapRect(view->scene()->sceneRect()).translated(-view->frame.topLeft());
          view->scene()->render(&p, target, view->scene()->sceneRect(), Qt::IgnoreAspectRatio); }
        const QImage actual = QImage(path).convertToFormat(expected.format());
        if (actual.size() != size || actual != expected) { qCritical() << "viewport crop mismatch" << size; return 1; }
    }
    auto *width = viewer.findChild<QSpinBox *>("captureWidth");
    auto *height = viewer.findChild<QSpinBox *>("captureHeight");
    auto *toolbar = viewer.findChild<QComboBox *>("toolbarPreset");
    if (!width || !height || !toolbar) return 1;
    const QPointF position = view->frame.topLeft();
    const QTransform transform = view->viewportTransform();
    width->setValue(512); height->setValue(288);
    if (preset->currentIndex() != 6 || toolbar->currentIndex() != 6 ||
        view->frame != QRectF(position, QSizeF(512, 288)) || view->viewportTransform() != transform) return 1;
    const QPoint customStart = view->frame.center().toPoint();
    const QPoint customEnd = customStart + QPoint(17, 11);
    QMouseEvent customDown(QEvent::MouseButtonPress, customStart, customStart, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent customMove(QEvent::MouseMove, customEnd, customEnd, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent customUp(QEvent::MouseButtonRelease, customEnd, customEnd, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &customDown); QApplication::sendEvent(view->viewport(), &customMove); QApplication::sendEvent(view->viewport(), &customUp);
    if (view->frame.topLeft() != position + QPointF(17, 11) || view->viewportTransform() != transform) return 1;
    const QString custom = dir.filePath("custom.png");
    if (!viewer.exportPng(custom)) return 1;
    QImage expected(QSize(512, 288), QImage::Format_ARGB32_Premultiplied); expected.fill(Qt::transparent);
    { QPainter p(&expected); const QRectF target = view->viewportTransform().mapRect(view->scene()->sceneRect()).translated(-view->frame.topLeft());
      view->scene()->render(&p, target, view->scene()->sceneRect(), Qt::IgnoreAspectRatio); }
    if (QImage(custom).convertToFormat(expected.format()) != expected) return 1;
    viewer.centerFrame(); viewer.fitRoom();
    const QString transparent = dir.filePath("transparent.png");
    if (!viewer.exportPng(transparent) || qAlpha(QImage(transparent).pixel(0, 0)) != 0) return 1;
    auto *edit = width->findChild<QLineEdit *>();
    if (!edit) return 1;
    for (const QString &invalid : {QString("0"), QString("-1"), QString("4097"), QString()}) {
        edit->setText(invalid);
        const QString path = dir.filePath("invalid.png");
        if (width->hasAcceptableInput() || viewer.exportPng(path) || QFileInfo::exists(path)) return 1;
    }
    edit->setText("512 px");
    preset->setCurrentIndex(1);
    if (width->value() != 480 || height->value() != 270 || view->frame.size() != QSizeF(480, 270)) return 1;
    // Hiding every visible layer must affect a capture and restoring them must restore it.
    preset->setCurrentIndex(0); center->trigger(); viewer.fitRoom();
    const QString a=dir.filePath("visible.png"), b=dir.filePath("hidden.png"), c=dir.filePath("restored.png");
    if (!viewer.exportPng(a)) return 1;
    for (int i=0; i<tree->topLevelItemCount(); ++i) tree->topLevelItem(i)->setCheckState(0, Qt::Unchecked);
    if (!viewer.exportPng(b)) return 1;
    for (int i=0; i<tree->topLevelItemCount(); ++i) tree->topLevelItem(i)->setCheckState(0, Qt::Checked);
    if (!viewer.exportPng(c) || QImage(a)==QImage(b) || QImage(a)!=QImage(c)) return 1;
    if (qEnvironmentVariableIsSet("ROOM_VIEWER_SCREENSHOT")) viewer.grab().save(qEnvironmentVariable("ROOM_VIEWER_SCREENSHOT"));
    qInfo() << "Viewport crops, visibility, timestamp and collision passed"; return 0;
}
