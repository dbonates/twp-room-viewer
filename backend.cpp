#include "backend.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QTransform>
#include <algorithm>
using namespace RoomViewer;
namespace {
QString bridge() { auto p=qEnvironmentVariable("ROOM_VIEWER_BRIDGE"); return p.isEmpty()?QCoreApplication::applicationDirPath()+"/room-viewer-bridge":p; }
QPointF point(QString s) { static QRegularExpression rx("-?\\d+(?:\\.\\d+)?"); auto m=rx.globalMatch(s); double a=0,b=0; if(m.hasNext())a=m.next().captured().toDouble(); if(m.hasNext())b=m.next().captured().toDouble(); return {a,b}; }
QStringList strings(QJsonValue v) { QStringList out; if(v.isString())out<<v.toString(); else for(auto x:v.toArray())if(x.isString())out<<x.toString(); return out; }
}
QByteArray Backend::resource(const QString &op,const QString &name,QString *error) const {
 QProcess p; QStringList args{op,m_path}; if(!name.isEmpty())args<<name; p.start(bridge(),args); if(!p.waitForStarted()||!p.waitForFinished(120000)||p.exitStatus()!=QProcess::NormalExit||p.exitCode()!=0){if(error)*error=QString::fromUtf8(p.readAllStandardError())+p.errorString();return {}; } return p.readAllStandardOutput();
}
bool Backend::open(const QString &path,QString *error) {
 if (error) error->clear();
 Backend candidate; candidate.m_path=path;
 auto bytes=candidate.resource("list",{},error); QJsonParseError e;
 auto d=QJsonDocument::fromJson(bytes,&e);
 if(!d.isArray()){if(error && error->isEmpty())*error=e.errorString();return false;}
 for(auto x:d.array())candidate.m_rooms<<x.toString();
 m_path=std::move(candidate.m_path); m_rooms=std::move(candidate.m_rooms);
 return true;
}
bool Backend::loadRoom(const QString &name,Room *room,QString *error) const {
 if(!room){if(error)*error="Room output is null";return false;} auto parse=[&](QString op,QString file){return QJsonDocument::fromJson(resource(op,file,error)).object();};
 auto layout=parse("dict",name); if(layout.isEmpty()){if(error && error->isEmpty())*error="Invalid room dictionary: "+name;return false;}
 auto sheet=layout.value("sheet").toString(); if(sheet.isEmpty()){if(error)*error="Room has no sheet: "+name;return false;}
 auto atlas=parse("dict",sheet+".json"); auto frames=atlas.value("frames").toObject(); auto imageName=atlas.value("meta").toObject().value("image").toString(sheet+".png"); QImage texture=QImage::fromData(resource("read",imageName,error));
 if(frames.isEmpty()||texture.isNull()){if(error && error->isEmpty())*error="Cannot load atlas: "+sheet;return false;}
 Room out; out.name=layout.value("name").toString(name); auto dim=point(layout.value("roomsize").toString(layout.value("room_size").toString())); out.size=QSize(qRound(dim.x()),qRound(dim.y())); if(out.size.isEmpty()){if(error)*error="Invalid room size: "+name;return false;}
 auto sprite=[&](QString frame,QPointF origin, bool object)->Sprite { auto f=frames.value(frame).toObject(); auto r=f.value("frame").toObject(), trim=f.value("spriteSourceSize").toObject(), canvas=f.value("sourceSize").toObject(); int x=r.value("x").toInt(),y=r.value("y").toInt(),w=r.value("w").toInt(),h=r.value("h").toInt(); QImage img=texture.copy(x,y,w,h); if(f.value("rotated").toBool())img=img.transformed(QTransform().rotate(-90)); QPointF p=origin+QPointF(trim.value("x").toDouble(),trim.value("y").toDouble()); if(object)p-=QPointF(qFloor(canvas.value("w").toDouble()/2),qCeil(canvas.value("h").toDouble()/2)); return {frame,img,p,QSizeF(img.size())}; };
 auto strip=[&](QStringList names,QString label){Layer l; l.name=label; double x=0; for(auto frame:names){auto f=frames.value(frame).toObject(); if(f.isEmpty())continue; auto c=f.value("sourceSize").toObject(); auto s=sprite(frame,{x,out.size.height()-c.value("h").toDouble()},false); l.sprites<<s; x+=c.value("w").toDouble();} if(!l.sprites.isEmpty())out.layers<<l;};
 struct Entry{double depth; QStringList names; QString label;}; QList<Entry> entries; entries<<Entry{0,strings(layout.value("background")),"Background"}; for(auto v:layout.value("layers").toArray()){auto o=v.toObject();auto names=strings(o.value("name"));entries<<Entry{o.value("zsort").toDouble(),names,names.join(", ")};} std::stable_sort(entries.begin(),entries.end(),[](const Entry&a,const Entry&b){return a.depth>b.depth;}); for(auto e:entries)strip(e.names,e.label);
 Layer objects;objects.name="Objects"; for(auto v:layout.value("objects").toArray()){auto o=v.toObject(); auto frame=o.value("image").toString(); if(frame.isEmpty()){auto anim=o.value("animations").toArray(); if(!anim.isEmpty()){auto list=anim.first().toObject().value("frames").toArray();if(!list.isEmpty())frame=list.first().toString();}} if(frame.isEmpty()||!frames.contains(frame))continue; auto pos=point(o.value("pos").toString()); pos.setY(out.size.height()-pos.y()); auto s=sprite(frame,pos,true);s.name=o.value("name").toString(frame);objects.sprites<<s;} if(!objects.sprites.isEmpty())out.layers<<objects;
 *room=out;return true;
}
