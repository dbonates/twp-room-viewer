#include "backend.h"
#include <QCoreApplication>
#include <QDebug>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 4) { qCritical() << "usage: test_open_transaction PACK INVALID_PATH ROOM"; return 2; }
    RoomViewer::Backend backend;
    QString error;
    if (!backend.open(argv[1], &error)) { qCritical() << "initial open:" << error; return 1; }
    const auto originalRooms = backend.rooms();
    const QString roomName = argv[3];
    RoomViewer::Room before, after;
    if (!originalRooms.contains(roomName) || !backend.loadRoom(roomName, &before, &error)) {
        qCritical() << "initial room:" << error; return 1;
    }
    if (backend.open(argv[2], &error) || error.isEmpty()) {
        qCritical() << "invalid open did not report an error"; return 1;
    }
    if (backend.rooms() != originalRooms) { qCritical() << "room list changed"; return 1; }
    error.clear();
    if (!backend.loadRoom(roomName, &after, &error) || after.name != before.name ||
        after.size != before.size || after.layers.size() != before.layers.size()) {
        qCritical() << "previous source could not reload room:" << error; return 1;
    }
    qInfo() << "Previous list and room preserved after failed open:" << after.name << after.size;
    return 0;
}
