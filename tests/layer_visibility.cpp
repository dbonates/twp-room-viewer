#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QTemporaryDir>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc != 4) { qCritical() << "usage: test_layer_visibility PACK ROOM LAYER"; return 2; }
    Viewer viewer;
    if (!viewer.openPath(argv[1]) || !viewer.loadRoom(argv[2])) return 1;
    auto *tree = viewer.findChild<QTreeWidget *>();
    QTreeWidgetItem *layer = nullptr;
    for (int i = 0; tree && i < tree->topLevelItemCount(); ++i)
        if (tree->topLevelItem(i)->text(1) == argv[3]) layer = tree->topLevelItem(i);
    if (!layer || layer->childCount() == 0) { qCritical() << "layer missing or empty"; return 1; }
    viewer.show(); app.processEvents();
    const QRect eye = tree->visualItemRect(layer);
    QPoint point(tree->columnViewportPosition(0) + tree->columnWidth(0)/2, eye.center().y());
    QMouseEvent press(QEvent::MouseButtonPress, point, point, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, point, point, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &press); QApplication::sendEvent(tree->viewport(), &release);
    if (layer->checkState(0) != Qt::Unchecked) { qCritical() << "eye click failed"; return 1; }
    QApplication::sendEvent(tree->viewport(), &press); QApplication::sendEvent(tree->viewport(), &release);
    if (layer->checkState(0) != Qt::Checked) return 1;
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    auto render = [&](const QString &name) {
        const QString path = dir.filePath(name);
        return viewer.exportPng(path) ? QImage(path) : QImage();
    };
    const QImage before = render("before.png");
    layer->setCheckState(0, Qt::Unchecked);
    const QImage hidden = render("hidden.png");
    layer->setCheckState(0, Qt::Checked);
    const QImage restored = render("restored.png");
    if (before.isNull() || hidden.isNull() || restored.isNull() || before == hidden || before != restored) {
        qCritical() << "visibility or restoration failed"; return 1;
    }
    qInfo() << "Layer hidden and restored:" << argv[3] << before.size();
    return 0;
}
