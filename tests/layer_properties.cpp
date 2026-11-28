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
    viewer.show(); app.processEvents();
    auto *dock = viewer.findChild<QDockWidget *>("Propriedades");
    QMenu *viewMenu = nullptr;
    for (auto *action : viewer.menuBar()->actions())
        if (action->text() == "Exibir") viewMenu = action->menu();
    QAction *toggle = nullptr;
    if (viewMenu) for (auto *action : viewMenu->actions())
        if (action->text() == "Propriedades") toggle = action;
    if (!dock || !toggle || !dock->isVisible() || !toggle->isChecked()) return 1;
    dock->close(); app.processEvents();
    if (dock->isVisible() || toggle->isChecked()) return 1;
    toggle->trigger(); app.processEvents();
    if (!dock->isVisible() || !toggle->isChecked()) { qCritical() << "property dock did not reopen"; return 1; }
    auto *tree = viewer.findChild<QTreeWidget *>();
    auto *view = dynamic_cast<RoomView *>(viewer.findChild<QGraphicsView *>());
    auto *x = viewer.findChild<QDoubleSpinBox *>("layerX");
    auto *y = viewer.findChild<QDoubleSpinBox *>("layerY");
    auto *w = viewer.findChild<QDoubleSpinBox *>("layerWidth");
    auto *h = viewer.findChild<QDoubleSpinBox *>("layerHeight");
    auto *opacity = viewer.findChild<QDoubleSpinBox *>("layerOpacity");
    auto *visible = viewer.findChild<QCheckBox *>("layerVisible");
    if (!tree || !view || !x || !y || !w || !h || !opacity || !visible) return 1;
    QTreeWidgetItem *a = nullptr, *b = nullptr;
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        auto *item = tree->topLevelItem(i);
        if (item->childCount()) { if (!a) a = item; else { b = item; break; } }
    }
    if (!a || !b) { qCritical() << "two layers required"; return 1; }
    tree->setCurrentItem(a); app.processEvents();
    const double ax = x->value(), ay = y->value(), aw = w->value(), ah = h->value();
    if (aw <= 0 || ah <= 0) return 1;
    tree->setCurrentItem(b); const double bx = x->value(), by = y->value(), bw = w->value(), bh = h->value();
    tree->setCurrentItem(a->child(0));
    if (x->value() != ax || y->value() != ay || w->value() != aw || h->value() != ah) return 1;
    QTemporaryDir dir; if (!dir.isValid()) return 1;
    auto render = [&](const QString &name) { const auto path = dir.filePath(name); return viewer.exportPng(path) ? QImage(path) : QImage(); };
    const QImage before = render("before.png");
    x->setValue(ax + 80); y->setValue(ay + 20); w->setValue(aw * 0.75); h->setValue(ah * 0.8); opacity->setValue(45);
    const QImage edited = render("edited.png");
    if (before.isNull() || edited.isNull() || before == edited) { qCritical() << "edit did not affect export"; return 1; }
    tree->setCurrentItem(b);
    if (x->value() != bx || y->value() != by || w->value() != bw || h->value() != bh || opacity->value() != 100) { qCritical() << "other layer changed"; return 1; }
    tree->setCurrentItem(a);
    if (x->value() != ax + 80 || y->value() != ay + 20 || opacity->value() != 45) return 1;
    visible->click(); if (a->checkState(0) != Qt::Unchecked) return 1;
    const QImage hidden = render("hidden.png");
    visible->click(); if (a->checkState(0) != Qt::Checked || render("restored.png") != edited || hidden == edited) return 1;
    auto *edit = w->findChild<QLineEdit *>(); if (!edit) return 1;
    const double previous = w->value(); edit->setText("-10");
    if (w->hasAcceptableInput() || w->value() != previous) return 1;
    w->interpretText(); if (w->value() <= 0) return 1;
    if (qEnvironmentVariableIsSet("ROOM_VIEWER_SCREENSHOT")) viewer.grab().save(qEnvironmentVariable("ROOM_VIEWER_SCREENSHOT"));
    if (!viewer.loadRoom(argv[2]) || tree->currentItem() || x->isEnabled()) return 1;
    tree->setCurrentItem(tree->topLevelItem(0));
    if (x->value() != ax || y->value() != ay || w->value() != aw || h->value() != ah || opacity->value() != 100) return 1;
    qInfo() << "selection, transforms, opacity, visibility, export, invalid input and room reset passed";
    return 0;
}
