#pragma once
#include <QImage>
#include <QList>
#include <QPointF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QStringList>
namespace RoomViewer {
struct Sprite { QString name; QImage image; QPointF position; QSizeF size; };
struct Layer { QString name; QList<Sprite> sprites; };
struct Room { QString name; QSize size; QList<Layer> layers; };
class Backend {
public:
 bool open(const QString &path, QString *error = nullptr);
 QStringList rooms() const { return m_rooms; }
 bool loadRoom(const QString &name, Room *room, QString *error = nullptr) const;
private:
 QByteArray resource(const QString &op, const QString &name, QString *error) const;
 QString m_path; QStringList m_rooms;
};
}
