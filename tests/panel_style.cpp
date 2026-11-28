#define main room_viewer_main
#include "../main.cpp"
#undef main
#include <QDebug>
#include <QStyleFactory>
#include <QTabBar>

// Applies bonates-qt-style-alt (or BONATES_STYLE), checks panel grouping, painted header colours
// and that the plugin build registers the style key.
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc != 4) { qCritical() << "usage: test_panel_style PACK ROOM PLUGIN_DIR"; return 2; }
    QCoreApplication::addLibraryPath(argv[3]);
    for (const char *key : {"bonates-qt-style", "bonates-qt-style-mint", "bonates-qt-style-phosphor", "bonates-qt-style-alt"})
        if (!QStyleFactory::keys().contains(key, Qt::CaseInsensitive)) { qCritical() << "plugin key missing" << key << QStyleFactory::keys(); return 1; }
    std::unique_ptr<QStyle> fromPlugin(QStyleFactory::create("bonates-qt-style-alt"));
    if (!fromPlugin) { qCritical() << "plugin did not create the style"; return 1; }
    const auto variant = BonatesQtStyle::variantFromEnvironment(BonatesQtStyle::Variant::Alt);
    BonatesQtStyle::apply(variant);
    Viewer viewer;
    if (!viewer.openPath(argv[1]) || !viewer.loadRoom(argv[2])) return 1;
    viewer.show(); app.processEvents(); app.processEvents();
    auto *info = viewer.findChild<QDockWidget *>("Info");
    auto *properties = viewer.findChild<QDockWidget *>("Propriedades");
    auto *layers = viewer.findChild<QDockWidget *>("Camadas");
    if (!info || !properties || !layers) return 1;
    if (!viewer.tabifiedDockWidgets(info).contains(properties)) { qCritical() << "Info and Propriedades are not tabbed"; return 1; }
    // Qt keeps the other tab's dock visible but covered, so compare painted regions.
    if (properties->visibleRegion().isEmpty() || !info->visibleRegion().isEmpty()) { qCritical() << "Propriedades should be the current tab"; return 1; }
    auto *header = dynamic_cast<PanelTitleBar *>(layers->titleBarWidget());
    auto *tabbedHeader = dynamic_cast<PanelTitleBar *>(properties->titleBarWidget());
    if (!header || !tabbedHeader) { qCritical() << "panel headers missing"; return 1; }
    if (header->height() < 20 || tabbedHeader->height() != 0) { qCritical() << "header heights" << header->height() << tabbedHeader->height(); return 1; }
    const QImage image = header->grab().toImage();
    const QColor tab = image.pixelColor(4, image.height() / 2), strip = image.pixelColor(image.width() - 60, image.height() / 2);
    if (tab != PanelTokens::panel || strip != PanelTokens::header) { qCritical() << "header colours" << tab << strip; return 1; }
    // The tab group has its own panel menu button acting on the current tab.
    QToolButton *groupMenu = nullptr;
    for (auto *tabs : viewer.findChildren<QTabBar *>(Qt::FindDirectChildrenOnly))
        for (auto *button : tabs->findChildren<QToolButton *>())
            if (button->toolTip() == "Opções do painel" && button->isVisible()) groupMenu = button;
    if (!groupMenu) { qCritical() << "tab group has no panel menu"; return 1; }
    auto *section = viewer.findChild<PanelSection *>();
    if (!section || !section->isExpanded()) return 1;
    section->setExpanded(false); if (section->isExpanded() || section->body()->isVisible()) return 1;
    section->setExpanded(true); app.processEvents();
        properties->setFloating(true); app.processEvents(); app.processEvents();
    if (tabbedHeader->height() < 20) { qCritical() << "floating panel lost its header"; return 1; }
    qInfo() << BonatesQtStyle::key(variant) << ": plugin keys, tab group, headers and floating checked";
    return 0;
}
