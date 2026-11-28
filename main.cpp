#include "backend.h"
#include "panel_style.h"
#include "panels.h"
#include <QGridLayout>
#include <QApplication>
#include <QActionGroup>
#include <QHBoxLayout>
#include <QMenu>
#include <QCommandLineParser>
#include <QComboBox>
#include <QDockWidget>
#include <QFormLayout>
#include <QMouseEvent>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QGraphicsRectItem>
#include <QSlider>
#include <QSettings>
#include <QSignalBlocker>
#include <QShowEvent>
#include <QToolBar>
#include <QToolButton>
#include <functional>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QScrollBar>
#include <QSplitter>
#include <QStatusBar>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

class RoomView : public QGraphicsView {
public:
    using QGraphicsView::QGraphicsView;
    QRectF frame {0, 0, 320, 180};
    qreal workspaceScale = 1.0;
    QPointF workspaceOffset;
    QPointF workspaceToViewport(QPointF p) const { return p * workspaceScale + workspaceOffset; }
    QPointF viewportToWorkspace(QPointF p) const { return (p - workspaceOffset) / workspaceScale; }
    QRectF viewportFrame() const { return QRectF(workspaceToViewport(frame.topLeft()), frame.size() * workspaceScale); }
    void resetWorkspace() { workspaceScale = 1.0; workspaceOffset = {}; }
    int maskOpacity = 110;
    std::function<void(QPoint)> frameMoved;
    // Cocoa's native zoom events do not carry modifier flags. Query each update
    // so pressing or releasing Command during a gesture takes effect immediately.
    std::function<Qt::KeyboardModifiers()> gestureModifiers = [] { return QGuiApplication::queryKeyboardModifiers(); };
protected:
    void drawForeground(QPainter *painter, const QRectF &) override {
        painter->save();
        QPainterPath shade; shade.setFillRule(Qt::OddEvenFill);
        painter->resetTransform();
        shade.addRect(viewport()->rect()); shade.addRect(viewportFrame());
        painter->fillPath(shade, QColor(0, 0, 0, maskOpacity));
        QPen pen(QColor("#f4c86a")); pen.setCosmetic(true); pen.setWidth(2);
        painter->setPen(pen); painter->setBrush(Qt::NoBrush); painter->drawRect(viewportFrame());
        painter->restore();
    }
    void mousePressEvent(QMouseEvent *event) override {
        const QPointF p = viewportToWorkspace(event->position());
        const qreal tolerance = 8.0 / workspaceScale;
        const QRectF outer = frame.adjusted(-tolerance, -tolerance, tolerance, tolerance);
        if (event->button() == Qt::LeftButton && outer.contains(p)) {
            draggingFrame = true; dragStart = p; frameStart = frame.topLeft();
            setCursor(Qt::SizeAllCursor); event->accept(); return;
        }
        QGraphicsView::mousePressEvent(event);
    }
    void mouseMoveEvent(QMouseEvent *event) override {
        if (draggingFrame) {
            const QPointF pos = frameStart + viewportToWorkspace(event->position()) - dragStart;
            frame.moveTopLeft(QPoint(qRound(pos.x()), qRound(pos.y())));
            if (frameMoved) frameMoved(frame.topLeft().toPoint());
            viewport()->update(); event->accept(); return;
        }
        QGraphicsView::mouseMoveEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (draggingFrame && event->button() == Qt::LeftButton) {
            draggingFrame = false; unsetCursor(); event->accept(); return;
        }
        QGraphicsView::mouseReleaseEvent(event);
    }
private:
    bool draggingFrame = false;
    QPointF dragStart, frameStart;
    // Keep the workspace aligned with the actual (integer-scrolled) scene mapping.
    void syncWorkspace(const QTransform &before) {
        bool ok = false;
        const QTransform inverse = before.inverted(&ok);
        if (!ok) return;
        const QPointF oldOrigin = workspaceOffset;
        const QPointF newOrigin = viewportTransform().map(inverse.map(oldOrigin));
        const QPointF newUnit = viewportTransform().map(inverse.map(oldOrigin + QPointF(workspaceScale, 0)));
        workspaceScale = newUnit.x() - newOrigin.x();
        workspaceOffset = newOrigin;
        viewport()->update();
    }
protected:
    void scrollContentsBy(int dx, int dy) override {
        QGraphicsView::scrollContentsBy(dx, dy);
        viewport()->update();
    }
    bool viewportEvent(QEvent *event) override {
        if (event->type() == QEvent::NativeGesture) {
            auto *gesture = static_cast<QNativeGestureEvent *>(event);
            if (gesture->gestureType() == Qt::ZoomNativeGesture) {
                const bool workspace = gestureModifiers().testFlag(Qt::ControlModifier);
                const QTransform beforeTransform = viewportTransform();
                const qreal current = workspace ? workspaceScale : transform().m11() / workspaceScale;
                const qreal requested = current * (1.0 + gesture->value());
                if (std::isfinite(requested) && requested > 0 && current > 0) {
                    const qreal target = std::clamp(requested, 0.05, 32.0);
                    const QPoint cursor = gesture->position().toPoint();
                    const QPointF before = mapToScene(cursor);
                    setTransformationAnchor(QGraphicsView::NoAnchor);
                    scale(target / current, target / current);
                    const QPointF after = mapToScene(cursor);
                    const QPointF offset = (before - after) * transform().m11();
                    horizontalScrollBar()->setValue(horizontalScrollBar()->value() + qRound(offset.x()));
                    verticalScrollBar()->setValue(verticalScrollBar()->value() + qRound(offset.y()));
                    if (workspace) syncWorkspace(beforeTransform);
                }
                event->accept();
                return true;
            }
        }
        return QGraphicsView::viewportEvent(event);
    }
    void wheelEvent(QWheelEvent *event) override {
        if (!event->pixelDelta().isNull()) {
            const bool workspace = event->modifiers().testFlag(Qt::ControlModifier);
            const QTransform before = viewportTransform();
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() - event->pixelDelta().x());
            verticalScrollBar()->setValue(verticalScrollBar()->value() - event->pixelDelta().y());
            if (workspace) syncWorkspace(before);
            event->accept();
            return;
        }
        QGraphicsView::wheelEvent(event);
    }
};

class LayerDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QStyleOptionViewItem clean(option); initStyleOption(&clean, index);
        clean.features &= ~QStyleOptionViewItem::HasCheckIndicator;
        const QWidget *widget = option.widget;
        (widget ? widget->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &clean, painter, widget);
        // Rows and the eye column are separated by the style's groove: dark band, then light band.
        const QRect r = option.rect;
        painter->fillRect(QRect(r.left(), r.bottom() - 1, r.width(), 1), PanelTokens::divider);
        painter->fillRect(QRect(r.left(), r.bottom(), r.width(), 1), PanelTokens::edgeLight);
        if (index.column() == 0) {
            painter->fillRect(QRect(r.right() - 1, r.top(), 1, r.height() - 1), PanelTokens::divider);
            painter->fillRect(QRect(r.right(), r.top(), 1, r.height() - 1), PanelTokens::edgeLight);
        }
    }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        QSize size = QStyledItemDelegate::sizeHint(option, index); size.setHeight(std::max(size.height(), 32)); return size;
    }
};

class LayerVisibilityCheckBox : public QCheckBox {
protected:
    void nextCheckState() override { setCheckState(checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked); }
};

class Viewer : public QMainWindow {
    RoomViewer::Backend backend;
    RoomViewer::Room room;
    QListWidget *rooms = new QListWidget;
    QTreeWidget *layers = new QTreeWidget;
    QGraphicsScene *scene = new QGraphicsScene(this);
    RoomView *view = new RoomView(scene);
    QList<QGraphicsItem *> graphics;
    struct LayerGraphic { QGraphicsRectItem *group; QRectF bounds; };
    QList<LayerGraphic> layerGraphics;
    QWidget *properties = new QWidget;
    QLabel *selectedLayerName = new QLabel("Selecione uma camada");
    QDoubleSpinBox *layerX = new QDoubleSpinBox, *layerY = new QDoubleSpinBox;
    QDoubleSpinBox *layerWidth = new QDoubleSpinBox, *layerHeight = new QDoubleSpinBox;
    QDoubleSpinBox *layerOpacity = new QDoubleSpinBox;
    QCheckBox *layerVisible = new LayerVisibilityCheckBox;
    int selectedLayer() const {
        auto *item = layers->currentItem();
        if (!item) return -1;
        if (item->parent()) item = item->parent();
        return layers->indexOfTopLevelItem(item);
    }
    void refreshProperties() {
        const int index = selectedLayer();
        const bool valid = index >= 0 && index < layerGraphics.size();
        properties->setEnabled(valid);
        selectedLayerName->setText(valid ? layers->topLevelItem(index)->text(1) : "Selecione uma camada");
        const QSignalBlocker bx(layerX), by(layerY), bw(layerWidth), bh(layerHeight), bo(layerOpacity), bv(layerVisible);
        if (!valid) return;
        const auto &layer = layerGraphics[index];
        const QRectF rect = layer.group->mapRectToScene(layer.bounds);
        layerX->setValue(rect.x()); layerY->setValue(rect.y());
        layerWidth->setValue(rect.width()); layerHeight->setValue(rect.height());
        layerWidth->setEnabled(layer.bounds.width() > 0); layerHeight->setEnabled(layer.bounds.height() > 0);
        layerOpacity->setValue(layer.group->opacity() * 100);
        layerVisible->setCheckState(layers->topLevelItem(index)->checkState(0));
    }
    void setLayerRect(int field, double value) {
        const int index = selectedLayer();
        if (index < 0 || index >= layerGraphics.size()) return;
        const auto &layer = layerGraphics[index];
        QRectF rect = layer.group->mapRectToScene(layer.bounds);
        if (field == 0) rect.moveLeft(value);
        if (field == 1) rect.moveTop(value);
        if (field == 2) rect.setWidth(value);
        if (field == 3) rect.setHeight(value);
        const qreal sx = layer.bounds.width() > 0 ? rect.width() / layer.bounds.width() : 1;
        const qreal sy = layer.bounds.height() > 0 ? rect.height() / layer.bounds.height() : 1;
        layer.group->setTransform(QTransform::fromScale(sx, sy));
        layer.group->setPos(rect.x() - layer.bounds.x() * sx, rect.y() - layer.bounds.y() * sy);
    }
    bool loading = false;
    QComboBox *preset = new QComboBox;
    QSpinBox *frameX = new QSpinBox, *frameY = new QSpinBox;
    QSpinBox *frameWidth = new QSpinBox, *frameHeight = new QSpinBox;
    QLabel *roomInfo = new QLabel("Nenhuma sala aberta");
    QMenu *recentMenu = nullptr;
    QSettings settings {QSettings::IniFormat, QSettings::UserScope, "Bonates", "Room Viewer"};
    void refreshRecentMenu() {
        recentMenu->clear();
        const QStringList paths = settings.value("recentFiles").toStringList();
        for (const QString &path : paths) {
            auto *action = recentMenu->addAction(path);
            action->setToolTip(path);
            connect(action, &QAction::triggered, this, [this, path] { openPath(path); });
        }
        if (paths.isEmpty()) {
            auto *empty = recentMenu->addAction("Nenhum arquivo recente");
            empty->setEnabled(false);
        }
    }
    void rememberPath(const QString &path) {
        const QString absolute = QFileInfo(path).absoluteFilePath();
        QStringList paths = settings.value("recentFiles").toStringList();
        paths.removeAll(absolute); paths.prepend(absolute);
        while (paths.size() > 10) paths.removeLast();
        settings.setValue("recentFiles", paths); settings.sync();
        refreshRecentMenu();
    }
    static QIcon eyeIcon(Qt::CheckState state) {
        QPixmap pix(20, 20); pix.fill(Qt::transparent); QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing); const QPalette palette = QApplication::palette();
        p.setPen(QPen(palette.color(state == Qt::Unchecked ? QPalette::Disabled : QPalette::Active, QPalette::WindowText), 1.5));
        QPainterPath eye; eye.moveTo(2, 10); eye.cubicTo(6, 4, 14, 4, 18, 10); eye.cubicTo(14, 16, 6, 16, 2, 10); p.drawPath(eye);
        p.drawEllipse(QPointF(10, 10), 2.3, 2.3);
        if (state != Qt::Checked) p.drawLine(3, 17, 17, 3);
        return QIcon(pix);
    }
    void updateFrame() {
        const QSize size(frameWidth->value(), frameHeight->value());
        view->frame = QRectF(QPointF(frameX->value(), frameY->value()), QSizeF(size));
        view->viewport()->update();
    }
public:
    // Replaceable in tests; production uses the native directory picker.
    std::function<QString(const QString &)> chooseCaptureDirectory = [this](const QString &initial) {
        return QFileDialog::getExistingDirectory(this, "Escolher pasta para captura", initial);
    };
    Viewer() {
        setWindowTitle("Room Viewer"); resize(1400, 850);
        setDockNestingEnabled(true);
        view->setBackgroundBrush(PanelTokens::pasteboard);
        // Allow either the room or the workspace to pan beyond the room bounds.
        view->setSceneRect(-100000, -100000, 200000, 200000);
        view->setRenderHint(QPainter::SmoothPixmapTransform, false);
        view->setDragMode(QGraphicsView::ScrollHandDrag);
        // The canvas is a pasteboard: navigation is by drag and gestures, so it shows no scroll bars.
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setCentralWidget(view);
        auto dock = [this](const QString &title, QWidget *content, Qt::DockWidgetArea area) {
            auto *d = new QDockWidget(title, this); d->setObjectName(title); d->setWidget(content); addDockWidget(area, d); return d;
        };
        auto *roomDock = dock("Salas", rooms, Qt::LeftDockWidgetArea);
        layers->setItemDelegate(new LayerDelegate(layers));
        layers->setColumnCount(2); layers->setHeaderHidden(true); layers->setTreePosition(1);
        layers->setIndentation(18); layers->setIconSize(QSize(32, 22));
        layers->header()->setSectionResizeMode(0, QHeaderView::Fixed); layers->setColumnWidth(0, 32);
        layers->header()->setSectionResizeMode(1, QHeaderView::Stretch);
        auto *layerDock = dock("Camadas", layers, Qt::RightDockWidgetArea);
        // Short grid labels keep two fields per row, like image editors; tooltips name them in full.
        auto fieldGrid = [](const QList<std::tuple<QString, QString, QWidget *>> &fields) {
            auto *grid = new QGridLayout; grid->setHorizontalSpacing(6); grid->setVerticalSpacing(6);
            for (int i = 0; i < fields.size(); ++i) {
                const auto &[label, tip, field] = fields[i];
                auto *name = new QLabel(label); name->setForegroundRole(QPalette::PlaceholderText); name->setToolTip(tip);
                name->setFixedWidth(14); field->setToolTip(tip); field->setMinimumWidth(60);
                grid->addWidget(name, i / 2, (i % 2) * 2); grid->addWidget(field, i / 2, (i % 2) * 2 + 1);
            }
            grid->setColumnStretch(1, 1); grid->setColumnStretch(3, 1); grid->setColumnMinimumWidth(2, 14);
            return grid;
        };
        auto *inspector = new QWidget; auto *inspectorLayout = new QVBoxLayout(inspector);
        inspectorLayout->setContentsMargins(0, 8, 0, 8); inspectorLayout->setSpacing(4);
        roomInfo->setWordWrap(true); roomInfo->setContentsMargins(10, 0, 10, 4); inspectorLayout->addWidget(roomInfo);
        preset->setObjectName("inspectorPreset");
        for (const QSize size : {QSize(320,180), QSize(480,270), QSize(640,360), QSize(1024,576), QSize(1088,612), QSize(1280,720)}) {
            const QString label = QString("%1 × %2").arg(size.width()).arg(size.height());
            preset->addItem(label, size);
        }
        preset->addItem("Personalizado");
        preset->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        frameWidth->setObjectName("captureWidth"); frameHeight->setObjectName("captureHeight");
        for (auto *spin : {frameWidth, frameHeight}) { spin->setRange(1, 4096); spin->setSuffix(" px"); }
        for (QAbstractSpinBox *spin : std::initializer_list<QAbstractSpinBox *>{frameWidth, frameHeight, frameX, frameY, layerX, layerY, layerWidth, layerHeight, layerOpacity})
            spin->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        frameWidth->setValue(320); frameHeight->setValue(180);
        for (auto *spin : {frameX, frameY}) { spin->setRange(-100000, 100000); spin->setSuffix(" px"); }
        auto *frameSection = new PanelSection("Moldura"); inspectorLayout->addWidget(frameSection);
        auto *frameLayout = new QVBoxLayout(frameSection->body()); frameLayout->setContentsMargins(10, 4, 10, 8); frameLayout->setSpacing(6);
        frameLayout->addWidget(preset);
        frameLayout->addLayout(fieldGrid({{"L", "Largura", frameWidth}, {"X", "X no canvas", frameX},
                                          {"A", "Altura", frameHeight}, {"Y", "Y no canvas", frameY}}));
        auto *hint = new QLabel("Arraste a moldura. Gestos movem a sala; com ⌘, todo o canvas.");
        hint->setWordWrap(true); hint->setForegroundRole(QPalette::PlaceholderText); frameLayout->addWidget(hint);
        inspectorLayout->addStretch();
        auto *inspectorDock = dock("Info", inspector, Qt::RightDockWidgetArea);
        auto *propertyLayout = new QVBoxLayout(properties);
        propertyLayout->setContentsMargins(0, 8, 0, 8); propertyLayout->setSpacing(4);
        selectedLayerName->setWordWrap(true); selectedLayerName->setContentsMargins(10, 0, 10, 4); propertyLayout->addWidget(selectedLayerName);
        for (auto *spin : {layerX, layerY, layerWidth, layerHeight, layerOpacity}) {
            spin->setDecimals(2);
        }
        layerX->setObjectName("layerX"); layerY->setObjectName("layerY");
        layerWidth->setObjectName("layerWidth"); layerHeight->setObjectName("layerHeight");
        layerOpacity->setObjectName("layerOpacity"); layerVisible->setObjectName("layerVisible");
        for (auto *spin : {layerX, layerY}) { spin->setRange(-1000000, 1000000); spin->setSuffix(" px"); }
        for (auto *spin : {layerWidth, layerHeight}) { spin->setRange(0.01, 1000000); spin->setSuffix(" px"); }
        layerOpacity->setRange(0, 100); layerOpacity->setSuffix(" %");
        layerVisible->setTristate(true);
        auto *transformSection = new PanelSection("Transformação"); propertyLayout->addWidget(transformSection);
        auto *transformLayout = new QVBoxLayout(transformSection->body()); transformLayout->setContentsMargins(10, 4, 10, 8);
        transformLayout->addLayout(fieldGrid({{"L", "Largura", layerWidth}, {"X", "X", layerX},
                                              {"A", "Altura", layerHeight}, {"Y", "Y", layerY}}));
        auto *layerSection = new PanelSection("Camada"); propertyLayout->addWidget(layerSection);
        auto *layerForm = new QFormLayout(layerSection->body()); layerForm->setContentsMargins(10, 4, 10, 8); layerForm->setSpacing(6);
        layerForm->addRow("Opacidade", layerOpacity); layerForm->addRow("Visível", layerVisible);
        auto *propertyHint = new QLabel("Limites da camada; alterações valem apenas nesta sala e sessão.");
        propertyHint->setWordWrap(true); propertyHint->setForegroundRole(QPalette::PlaceholderText);
        propertyHint->setContentsMargins(10, 4, 10, 0); propertyLayout->addWidget(propertyHint);
        propertyLayout->addStretch();
        auto *propertyDock = dock("Propriedades", properties, Qt::RightDockWidgetArea);
        // Info and Propriedades share one tab group above Camadas.
        splitDockWidget(inspectorDock, layerDock, Qt::Vertical);
        tabifyDockWidget(inspectorDock, propertyDock);
        propertyDock->raise();
        installPanelHeaders(this);
        properties->setEnabled(false);
        for (auto pair : {std::pair<QDoubleSpinBox *, int>{layerX, 0}, {layerY, 1}, {layerWidth, 2}, {layerHeight, 3}})
            connect(pair.first, &QDoubleSpinBox::valueChanged, this, [this, field = pair.second](double value) { setLayerRect(field, value); });
        connect(layerOpacity, &QDoubleSpinBox::valueChanged, this, [this](double value) {
            const int index = selectedLayer(); if (index >= 0 && index < layerGraphics.size()) layerGraphics[index].group->setOpacity(value / 100);
        });
        connect(layerVisible, &QCheckBox::clicked, this, [this](bool checked) {
            const int index = selectedLayer(); if (index >= 0) layers->topLevelItem(index)->setCheckState(0, checked ? Qt::Checked : Qt::Unchecked);
        });
        connect(layers, &QTreeWidget::currentItemChanged, this, [this] { if (!loading) refreshProperties(); });
        resizeDocks({roomDock, layerDock}, {220, 280}, Qt::Horizontal);
        resizeDocks({inspectorDock, layerDock}, {300, 420}, Qt::Vertical);
        connect(preset, &QComboBox::currentIndexChanged, this, [this](int index) {
            if (index >= 0 && preset->itemData(index).isValid()) {
                const QSize size = preset->itemData(index).toSize();
                const QSignalBlocker widthBlock(frameWidth), heightBlock(frameHeight);
                frameWidth->setValue(size.width()); frameHeight->setValue(size.height());
                updateFrame();
            }
        });
        auto dimensionChanged = [this] { preset->setCurrentIndex(preset->count() - 1); updateFrame(); };
        connect(frameWidth, &QSpinBox::valueChanged, this, dimensionChanged);
        connect(frameHeight, &QSpinBox::valueChanged, this, dimensionChanged);
        connect(frameX, &QSpinBox::valueChanged, this, [this] { updateFrame(); });
        connect(frameY, &QSpinBox::valueChanged, this, [this] { updateFrame(); });
        view->frameMoved = [this](QPoint p) { frameX->setValue(p.x()); frameY->setValue(p.y()); };
        auto *file = menuBar()->addMenu("Arquivo");
        auto *open = file->addAction("Abrir GGPack ou Wimpy…"); open->setShortcut(QKeySequence::Open);
        connect(open, &QAction::triggered, this, [this] {
            auto path = QFileDialog::getOpenFileName(this, "Abrir arquivo", {}, "Salas e pacotes (*.wimpy *.ggpack*);;Todos os arquivos (*)");
            if (!path.isEmpty()) openPath(path);
        });
        recentMenu = file->addMenu("Recentes"); recentMenu->setObjectName("recentMenu");
        refreshRecentMenu();
        auto *exportAction = file->addAction("Capturar PNG");
        exportAction->setObjectName("captureAction"); exportAction->setShortcut(QKeySequence::Save);
        connect(exportAction, &QAction::triggered, this, [this] { capture(); });
        auto *viewMenu = menuBar()->addMenu("Exibir");
        auto *fit = viewMenu->addAction("Ajustar sala à janela"); fit->setShortcut(QKeySequence("Ctrl+0"));
        connect(fit, &QAction::triggered, this, [this] { fitRoom(); });
        viewMenu->addSeparator();
        for (auto *d : {roomDock, layerDock, inspectorDock, propertyDock}) viewMenu->addAction(d->toggleViewAction());
        auto *captureMenu = menuBar()->addMenu("Captura");
        captureMenu->addAction(exportAction);
        auto *changeDirectory = captureMenu->addAction("Alterar pasta de capturas…");
        changeDirectory->setObjectName("changeCaptureDirectory");
        connect(changeDirectory, &QAction::triggered, this, [this] { selectCaptureDirectory(); });
        captureMenu->addSeparator();
        auto *presetGroup = new QActionGroup(this); presetGroup->setExclusive(true);
        for (int i = 0; i < preset->count() - 1; ++i) {
            auto *action = captureMenu->addAction(preset->itemText(i));
            action->setObjectName(QString("capturePreset%1").arg(i));
            action->setCheckable(true); action->setChecked(i == preset->currentIndex());
            action->setShortcut(QKeySequence(QString("Ctrl+Alt+%1").arg(i + 1)));
            presetGroup->addAction(action);
            connect(action, &QAction::triggered, this, [this, i] { preset->setCurrentIndex(i); });
        }
        connect(preset, &QComboBox::currentIndexChanged, this, [presetGroup](int i) {
            if (i < presetGroup->actions().size()) presetGroup->actions().at(i)->setChecked(true);
            else {
                presetGroup->setExclusive(false);
                for (auto *action : presetGroup->actions()) action->setChecked(false);
                presetGroup->setExclusive(true);
            }
        });
        captureMenu->addSeparator();
        auto *center = captureMenu->addAction("Centralizar moldura");
        center->setObjectName("centerCapture"); center->setShortcut(QKeySequence("Ctrl+Alt+C"));
        connect(center, &QAction::triggered, this, [this] {
            if (room.size.isEmpty()) return;
            centerFrame();
        });
        auto *toolbar = addToolBar("Ferramentas"); toolbar->setObjectName("Ferramentas"); toolbar->setMovable(false);
        open->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon)); toolbar->addAction(open);
        exportAction->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::CameraPhoto)); exportAction->setToolTip("Capturar PNG (⌘S)"); toolbar->addAction(exportAction);
        toolbar->addSeparator(); toolbar->addAction(fit); toolbar->addSeparator();
        // Option labels are dimmed, as in image editor option bars.
        auto optionLabel = [](const QString &text) { auto *l = new QLabel(text); l->setForegroundRole(QPalette::PlaceholderText); l->setContentsMargins(6, 0, 4, 0); return l; };
        toolbar->addWidget(optionLabel("Captura"));
        auto *toolbarPreset = new QComboBox; toolbarPreset->setObjectName("toolbarPreset");
        for (int i = 0; i < preset->count(); ++i) toolbarPreset->addItem(preset->itemText(i));
        toolbarPreset->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        toolbarPreset->setMinimumWidth(toolbarPreset->sizeHint().width() + 12);
        toolbar->addWidget(toolbarPreset);
        toolbar->addSeparator(); toolbar->addWidget(optionLabel("Máscara"));
        auto *opacity = new QSlider(Qt::Horizontal); opacity->setObjectName("maskOpacity");
        opacity->setRange(0, 100); opacity->setValue(43); opacity->setFixedWidth(96);
        opacity->setToolTip("Opacidade da máscara externa"); toolbar->addWidget(opacity);
        view->maskOpacity = qRound(opacity->value() * 255.0 / 100);
        connect(opacity, &QSlider::valueChanged, this, [this](int value) {
            view->maskOpacity = qRound(value * 255.0 / 100); view->viewport()->update();
        });
        connect(toolbarPreset, &QComboBox::currentIndexChanged, preset, &QComboBox::setCurrentIndex);
        connect(preset, &QComboBox::currentIndexChanged, toolbarPreset, &QComboBox::setCurrentIndex);
        connect(rooms, &QListWidget::currentTextChanged, this, [this](const QString &name) { if (!name.isEmpty()) loadRoom(name); });
        connect(layers, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int) {
            if (loading) return;
            loading = true;
            if (!item->parent()) {
                for (int i=0; i<item->childCount(); ++i) item->child(i)->setCheckState(0, item->checkState(0));
            }
            for (int i=0; i<layers->topLevelItemCount(); ++i) {
                auto *layer = layers->topLevelItem(i);
                for (int j=0; j<layer->childCount(); ++j) {
                    auto *child = layer->child(j); int index = child->data(0, Qt::UserRole).toInt();
                    if (index >= 0 && index < graphics.size()) graphics[index]->setVisible(child->checkState(0) == Qt::Checked);
                }
                int checked = 0; for (int j=0; j<layer->childCount(); ++j) checked += layer->child(j)->checkState(0) == Qt::Checked;
                layer->setCheckState(0, checked == 0 ? Qt::Unchecked : checked == layer->childCount() ? Qt::Checked : Qt::PartiallyChecked);
            }
            for (int i = 0; i < layers->topLevelItemCount(); ++i) {
                auto *group = layers->topLevelItem(i); group->setIcon(0, eyeIcon(group->checkState(0)));
                for (int j = 0; j < group->childCount(); ++j) group->child(j)->setIcon(0, eyeIcon(group->child(j)->checkState(0)));
            }
            loading = false; refreshProperties();
        });
        connect(layers, &QTreeWidget::itemClicked, this, [](QTreeWidgetItem *item, int column) {
            if (column == 0) item->setCheckState(0, item->checkState(0) == Qt::Checked ? Qt::Unchecked : Qt::Checked);
        });
        statusBar()->showMessage("Abra um GGPack ou arquivo Wimpy.");
    }
    bool openPath(const QString &path) {
        QString error;
        if (!backend.open(path, &error)) { QMessageBox::warning(this, "Erro ao abrir", error); return false; }
        rooms->clear(); layers->clear(); scene->clear(); graphics.clear(); layerGraphics.clear(); room = {}; refreshProperties();
        rooms->addItems(backend.rooms());
        setWindowTitle("Room Viewer — " + QFileInfo(path).fileName());
        if (rooms->count()) { rooms->setCurrentRow(0); rememberPath(path); }
        else statusBar()->showMessage("Nenhuma sala encontrada.");
        return rooms->count() > 0;
    }
    bool loadRoom(const QString &name) {
        RoomViewer::Room next; QString error;
        if (!backend.loadRoom(name, &next, &error)) { statusBar()->showMessage("Erro: " + error); return false; }
        loading = true; layers->clear(); scene->clear(); graphics.clear(); layerGraphics.clear(); room = next;
        scene->setSceneRect(QRectF(QPointF(0,0), QSizeF(room.size)));
        for (const auto &layer : room.layers) {
            auto *group = new QTreeWidgetItem(layers, {QString(), layer.name}); group->setFlags(group->flags() & ~Qt::ItemIsUserCheckable); group->setCheckState(0, Qt::Checked);
            auto *graphicGroup = new QGraphicsRectItem;
            graphicGroup->setPen(Qt::NoPen); graphicGroup->setBrush(Qt::NoBrush); scene->addItem(graphicGroup);
            QRectF bounds; bool hasBounds = false;
            for (const auto &sprite : layer.sprites) {
                auto *item = new QGraphicsPixmapItem(QPixmap::fromImage(sprite.image), graphicGroup);
                item->setPos(sprite.position);
                if (!sprite.image.isNull() && !sprite.size.isEmpty()) {
                    QTransform transform; transform.scale(sprite.size.width()/sprite.image.width(), sprite.size.height()/sprite.image.height()); item->setTransform(transform);
                }
                const QRectF spriteBounds = item->mapRectToParent(item->boundingRect());
                if (!spriteBounds.isEmpty()) { bounds = hasBounds ? bounds.united(spriteBounds) : spriteBounds; hasBounds = true; }
                auto *child = new QTreeWidgetItem(group, {QString(), sprite.name}); child->setFlags(child->flags() & ~Qt::ItemIsUserCheckable);
                QPixmap thumb(32, 22); thumb.fill(palette().color(QPalette::Mid));
                { QPainter p(&thumb); p.setPen(palette().color(QPalette::Dark)); p.drawRect(0, 0, 31, 21);
                  if (!sprite.image.isNull()) p.drawPixmap(QRect(2, 2, 28, 18), QPixmap::fromImage(sprite.image).scaled(28, 18, Qt::KeepAspectRatio, Qt::FastTransformation)); }
                child->setIcon(1, QIcon(thumb));
                child->setData(0, Qt::UserRole, graphics.size()); child->setCheckState(0, Qt::Checked); child->setIcon(0, eyeIcon(Qt::Checked)); graphics.append(item);
            }
            graphicGroup->setRect(bounds); layerGraphics.append({graphicGroup, bounds});
            group->setIcon(0, eyeIcon(Qt::Checked));
            group->setIcon(1, style()->standardIcon(QStyle::SP_DirIcon)); group->setExpanded(true);
        }
        fitRoom(); centerFrame();
        updateFrame(); roomInfo->setText(QString("%1\n%2 × %3 px · %4 itens").arg(room.name).arg(room.size.width()).arg(room.size.height()).arg(graphics.size()));
        loading = false; refreshProperties(); statusBar()->showMessage(QString("%1 — %2 × %3 · %4 itens").arg(room.name).arg(room.size.width()).arg(room.size.height()).arg(graphics.size()));
        return true;
    }
    void centerFrame() {
        const QSize size(frameWidth->value(), frameHeight->value());
        const QPointF center = view->viewportToWorkspace(QPointF(view->viewport()->width() / 2.0, view->viewport()->height() / 2.0));
        frameX->setValue(int(center.x() - size.width() / 2.0));
        frameY->setValue(int(center.y() - size.height() / 2.0));
    }
    void fitRoom() { if (!scene->sceneRect().isEmpty()) { view->resetWorkspace(); view->fitInView(scene->sceneRect(), Qt::KeepAspectRatio); } }
protected:
    void showEvent(QShowEvent *event) override {
        QMainWindow::showEvent(event);
        if (!shown && !room.size.isEmpty()) { fitRoom(); centerFrame(); }
        shown = true;
    }
private:
    bool shown = false;
public:
    bool hideLayer(const QString &name) {
        for (int i = 0; i < layers->topLevelItemCount(); ++i) {
            auto *layer = layers->topLevelItem(i);
            if (layer->text(1) == name) { layer->setCheckState(0, Qt::Unchecked); return true; }
        }
        return false;
    }
    bool selectCaptureDirectory() {
        const QString previous = settings.value("captureDirectory").toString();
        const QString directory = chooseCaptureDirectory(previous.isEmpty() ? QDir::currentPath() : previous);
        if (directory.isEmpty()) return false;
        settings.setValue("captureDirectory", QFileInfo(directory).absoluteFilePath());
        settings.sync();
        return true;
    }
    void capture() {
        if (room.size.isEmpty() || !frameWidth->hasAcceptableInput() || !frameHeight->hasAcceptableInput()) return;
        for (;;) {
            QString directory = settings.value("captureDirectory").toString();
            const QFileInfo info(directory);
            if (directory.isEmpty() || !info.isDir() || !info.isWritable()) {
                if (!selectCaptureDirectory()) return;
                continue;
            }
            // Retry if another process claimed the generated name between lookup and open.
            QString path;
            for (int attempt = 0; attempt < 100; ++attempt) {
                path = uniqueCapturePath(directory, room.name);
                if (exportPng(path)) {
                    statusBar()->showMessage("PNG salvo em " + path, 6000);
                    return;
                }
                if (!QFileInfo::exists(path)) break;
            }
            QMessageBox::warning(this, "Captura", "Não foi possível salvar o PNG nessa pasta. Escolha outra pasta.");
            if (!selectCaptureDirectory()) return;
        }
    }
    static QString uniqueCapturePath(const QString &directory, const QString &roomName, const QDateTime &when = QDateTime::currentDateTime()) {
        const QString base = QFileInfo(roomName).completeBaseName() + "_" + when.toString("yyyy-MM-dd_HH-mm-ss-zzz");
        QString path = QDir(directory).filePath(base + ".png");
        for (int i = 1; QFileInfo::exists(path); ++i) path = QDir(directory).filePath(base + "_" + QString::number(i) + ".png");
        return path;
    }
    bool exportPng(const QString &path) {
        if (room.size.isEmpty() || !frameWidth->hasAcceptableInput() || !frameHeight->hasAcceptableInput()) return false;
        bool invertible = false;
        const QTransform inverse = view->viewportTransform().inverted(&invertible);
        if (!invertible) return false;
        const QRectF source = inverse.mapRect(view->viewportFrame());
        QImage image(view->frame.size().toSize(), QImage::Format_ARGB32_Premultiplied);
        if (image.isNull()) return false;
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        scene->render(&painter, QRectF(QPointF(0,0), QSizeF(image.size())), source, Qt::IgnoreAspectRatio);
        painter.end();
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return false;
        if (image.save(&file, "PNG")) return true;
        file.close(); file.remove(); return false;
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    // bonates-qt-style-alt by default; BONATES_STYLE=bonates-qt-style|-mint|-phosphor picks another variant.
    BonatesQtStyle::apply(BonatesQtStyle::variantFromEnvironment(BonatesQtStyle::Variant::Alt)); QApplication::setApplicationName("Room Viewer");
    QCommandLineParser parser; parser.addHelpOption();
    parser.addOption({"open", "Arquivo GGPack ou Wimpy", "arquivo"});
    parser.addOption({"room", "Sala a selecionar", "sala"});
    parser.addOption({"export", "Exportar PNG e encerrar", "arquivo"});
    parser.addOption({"hide-layer", "Ocultar uma camada antes da exportação", "nome"});
    parser.process(app); Viewer viewer;
    if (parser.isSet("open") && !viewer.openPath(parser.value("open"))) return 1;
    if (parser.isSet("room") && !viewer.loadRoom(parser.value("room"))) return 2;
    if (parser.isSet("hide-layer") && !viewer.hideLayer(parser.value("hide-layer"))) return 4;
    if (parser.isSet("export")) return viewer.exportPng(parser.value("export")) ? 0 : 3;
    viewer.show(); return app.exec();
}
