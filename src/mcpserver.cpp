#include "i18n.h"
#include "mcpserver.h"
#include <QClipboard>
#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>
#include <QPainter>
#include <QTimer>
#include <QUuid>

static QJsonObject rpcError(const QJsonValue &id,int code,const QString &message) {
    return {{"jsonrpc","2.0"},{"id",id},{"error",QJsonObject{{"code",code},{"message",message}}}};
}
static QJsonObject tool(const QString &name,const QString &description,const QJsonObject &properties,const QJsonArray &required) {
    return {{"name",name},{"description",description},{"inputSchema",QJsonObject{{"type","object"},{"properties",properties},{"required",required},{"additionalProperties",false}}}};
}
static QJsonArray availableTools() {
    QJsonObject str{{"type","string"}}, obj{{"type","object"}}, number{{"type","number"}}, integer{{"type","integer"}};
    return {
        tool("get_document","Read the live GUI document including unsaved text, shared header/footer and character spans; returns revision, dirty and path",{},{}),
        tool("check_layout","Measure live text with the native renderer. Returns zero-based page/scope/frame ids, available and required height in mm, glyph bounds and overflow warnings. Read-only; use set_document with expectedRevision to apply adjustments.",{{"expectedRevision",str}},{}),
        tool("preview_page","See the live page as an inline PNG, including unsaved changes. Defaults to the current page at 120 dpi (72–180). Includes revision, layout warnings and font resolution. Does not save or change selection; overflow is rendered for inspection.",{{"page",integer},{"dpi",integer},{"expectedRevision",str}},{}),
        tool("preview_image","See an image referenced by the live document, from its assets/ relative source. Returns an inline PNG, original dimensions and revision. maxDimension defaults to 1280 (128–2048). Does not write files.",{{"source",str},{"maxDimension",integer},{"expectedRevision",str}},{"source"}),
        tool("list_templates","Get the editable XRift learning book, cover, contents, chapter, procedure and video guide templates",{},{}),
        tool("list_template_catalog","Read lightweight template metadata with categories, purposes and bilingual tags",{},{}),
        tool("get_template","Read one editable template document by id",{{"id",str}},{"id"}),
        tool("list_blocks","Read reusable technical-book blocks and their editable frames",{},{}),
        tool("list_assets","Read original icon ids, bilingual tags and external brand material sources",{},{}),
        tool("place_block","Insert a reusable block as one undoable edit on a zero-based page",{{"id",str},{"page",integer},{"x",number},{"y",number},{"expectedRevision",str}},{"id","page","x","y","expectedRevision"}),
        tool("place_asset","Insert an original vector icon or bundled screenshot as one undoable edit on a zero-based page",{{"id",str},{"page",integer},{"x",number},{"y",number},{"expectedRevision",str}},{"id","page","x","y","expectedRevision"}),
        tool("set_document","Replace the live document as one undoable edit. Does not save to disk. expectedRevision must match get_document.",{{"document",obj},{"expectedRevision",str}},{"document","expectedRevision"}),
        tool("save_document","Save the live document; path is required for the first save (absolute .hon.json path). Refuses to overwrite unrelated existing files.",{{"path",str},{"expectedRevision",str}},{"expectedRevision"}),
        tool("place_image","Import and place a local image in page/header/footer. page is zero-based. GUI and MCP share the edit immediately.",{{"path",str},{"scope",str},{"page",integer},{"x",number},{"y",number},{"expectedRevision",str}},{"path","scope","page","x","y","expectedRevision"}),
        tool("replace_image","Replace an existing image frame with a local image, preserving its position, size and style. The frame ID comes from get_document; page is zero-based. Does not change the current page or selection.",{{"path",str},{"scope",str},{"page",integer},{"frameId",str},{"expectedRevision",str}},{"path","scope","page","frameId","expectedRevision"}),
        tool("export_pdf","Export the live document to a PDF in the saved project's directory; fails on overflow or missing assets",{{"filename",str}},{"filename"}),
        tool("export_png","Export the live document page (zero-based) at 72–600 dpi to the saved project's directory",{{"filename",str},{"page",integer},{"dpi",integer}},{"filename","page","dpi"})
    };
}

// QSettings uses the user's registry on Windows, but its Unix configuration
// file can be readable by other users. Keep the bearer token in a private file.
static QString loadMcpToken(QString *error) {
    QSettings settings;
#ifdef Q_OS_UNIX
    const QString directory=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if(directory.isEmpty() || !QDir().mkpath(directory)) {
        *error=Hon::msg("mcp.error.tokenDir"); return {};
    }
    const QString path=QDir(directory).filePath("mcp-token");
    QLockFile lock(path+".lock");
    if(!lock.tryLock(5000)) { *error=Hon::msg("mcp.error.tokenLock"); return {}; }
    QString token;
    const auto privatePermissions=QFileDevice::ReadOwner|QFileDevice::WriteOwner;
    if(QFileInfo::exists(path) || QFileInfo(path).isSymLink()) {
        QFile file(path);
        if(QFileInfo(path).isSymLink() || !file.setPermissions(privatePermissions)
                || !file.open(QIODevice::ReadOnly) || file.size()>1024) {
            *error=Hon::msg("mcp.error.tokenRead"); return {};
        }
        token=QString::fromUtf8(file.readAll());
        if(token.size()<32) { *error=Hon::msg("mcp.error.tokenInvalid"); return {}; }
    } else {
        token=settings.value("mcp/token").toString();
        if(token.size()<32) token=QUuid::createUuid().toString(QUuid::WithoutBraces)+QUuid::createUuid().toString(QUuid::WithoutBraces);
        QSaveFile file(path);
        const QByteArray bytes=token.toUtf8();
        if(!file.open(QIODevice::WriteOnly) || !file.setPermissions(privatePermissions)
                || file.write(bytes)!=bytes.size() || !file.commit()) {
            *error=Hon::msg("mcp.error.tokenWriteSafe"); return {};
        }
    }
    // Preserve previously distributed client configurations while removing the
    // copy in the potentially world-readable QSettings file.
    if(settings.contains("mcp/token")) {
        settings.remove("mcp/token"); settings.sync();
        if(settings.status()!=QSettings::NoError) {
            *error=Hon::msg("mcp.error.tokenRemoveOld"); return {};
        }
    }
    return token;
#else
    QString token=settings.value("mcp/token").toString();
    if(token.size()<32) {
        token=QUuid::createUuid().toString(QUuid::WithoutBraces)+QUuid::createUuid().toString(QUuid::WithoutBraces);
        settings.setValue("mcp/token",token); settings.sync();
        if(settings.status()!=QSettings::NoError) { *error=Hon::msg("mcp.error.tokenWrite"); return {}; }
    }
    return token;
#endif
}
McpServer::McpServer(Editor *editor,QObject *parent):QObject(parent),m_editor(editor) {
    m_token=loadMcpToken(&m_error);
    m_server.setMaxPendingConnections(16);
    connect(&m_server,&QTcpServer::newConnection,this,[this] {
        while(m_server.hasPendingConnections()) {
            auto socket=m_server.nextPendingConnection();
            if(m_sockets.size()>=16) { socket->abort(); socket->deleteLater(); continue; }
            m_sockets.append(socket); socket->setReadBufferSize(8*1024*1024+16384);
            connect(socket,&QTcpSocket::readyRead,this,[this,socket]{receive(socket);});
            connect(socket,&QTcpSocket::disconnected,this,[this,socket]{m_sockets.removeAll(socket); socket->deleteLater();});
            QTimer::singleShot(15000,socket,[socket]{socket->abort();});
        }
    });
}
QString McpServer::endpoint() const { return running()?QString("http://127.0.0.1:%1/mcp").arg(m_server.serverPort()):QString(); }
QString McpServer::configuration() const {
    return QString::fromUtf8(QJsonDocument(QJsonObject{{"mcpServers",QJsonObject{{"hon",QJsonObject{{"url",endpoint()},{"headers",QJsonObject{{"Authorization","Bearer "+m_token}}}}}}}}).toJson(QJsonDocument::Indented));
}
bool McpServer::start(int port) {
    if(running()) return true;
    if(m_token.isEmpty()) { qWarning("%s",qPrintable(m_error)); emit changed(); return false; }
    if(port<0 || port>65535 || !m_server.listen(QHostAddress::LocalHost,quint16(port))) { m_error=Hon::msg("mcp.error.cannotStart").arg(m_server.errorString()); emit changed(); return false; }
    m_error.clear(); emit changed(); return true;
}
void McpServer::stop() { m_server.close(); auto sockets=m_sockets; for(auto socket:sockets) socket->abort(); emit changed(); }
void McpServer::copyConfiguration() { QGuiApplication::clipboard()->setText(configuration()); }
void McpServer::respond(QTcpSocket *socket,int status,const QByteArray &body) {
    if(socket->property("responded").toBool()) return;
    socket->setProperty("responded",true);
    const QMap<int,QByteArray> reasons{{200,"OK"},{202,"Accepted"},{400,"Bad Request"},{401,"Unauthorized"},{403,"Forbidden"},{404,"Not Found"},{405,"Method Not Allowed"},{406,"Not Acceptable"},{413,"Payload Too Large"},{415,"Unsupported Media Type"}};
    QByteArray response="HTTP/1.1 "+QByteArray::number(status)+' '+reasons.value(status,"Error")+"\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+QByteArray::number(body.size())+"\r\n";
    if(status==405) response+="Allow: POST\r\n";
    socket->write(response+"\r\n"+body); socket->disconnectFromHost();
}
void McpServer::receive(QTcpSocket *socket) {
    if(socket->property("responded").toBool()) return;
    auto buffer=socket->property("buffer").toByteArray()+socket->readAll();
    if(buffer.size()>8*1024*1024+16384) { respond(socket,413); return; }
    int headerEnd=buffer.indexOf("\r\n\r\n");
    if(headerEnd<0) { if(buffer.size()>16384) respond(socket,413); else socket->setProperty("buffer",buffer); return; }
    if(headerEnd>16384) { respond(socket,413); return; }
    auto lines=buffer.left(headerEnd).split('\n'); auto first=lines.takeFirst().trimmed().split(' ');
    if(first.size()!=3 || first[2]!="HTTP/1.1") { respond(socket,400); return; }
    QMap<QByteArray,QByteArray> headers;
    for(auto line:lines) {
        int pos=line.indexOf(':'); if(pos<=0) { respond(socket,400); return; }
        auto key=line.left(pos).trimmed().toLower();
        if(headers.contains(key)) { respond(socket,400); return; }
        headers[key]=line.mid(pos+1).trimmed();
    }
    const auto authority=QByteArray("127.0.0.1:")+QByteArray::number(m_server.serverPort());
    if(headers.value("host")!=authority || (headers.contains("origin") && headers["origin"]!="http://"+authority)) { respond(socket,403); return; }
    if(headers.value("authorization")!="Bearer "+m_token.toUtf8()) { respond(socket,401); return; }
    if(first[1]!="/mcp") { respond(socket,404); return; }
    if(first[0]!="POST") { respond(socket,405); return; }
    if(!headers.value("content-type").startsWith("application/json")) { respond(socket,415); return; }
    if(!headers.value("accept").contains("application/json") || !headers.value("accept").contains("text/event-stream")) { respond(socket,406); return; }
    if(headers.contains("mcp-protocol-version") && headers["mcp-protocol-version"]!="2025-03-26") { respond(socket,400); return; }
    bool validLength=false; qint64 length=headers.value("content-length").toLongLong(&validLength);
    if(!validLength || length<0 || headers.contains("transfer-encoding")) { respond(socket,400); return; }
    if(length>8*1024*1024) { respond(socket,413); return; }
    if(buffer.size()<headerEnd+4+length) { socket->setProperty("buffer",buffer); return; }
    QJsonParseError parse; auto input=QJsonDocument::fromJson(buffer.mid(headerEnd+4,length),&parse);
    if(parse.error!=QJsonParseError::NoError) { respond(socket,400,QJsonDocument(rpcError(QJsonValue::Null,-32700,"Parse error")).toJson(QJsonDocument::Compact)); return; }
    QJsonDocument output;
    if(input.isArray()) {
        QJsonArray responses;
        for(auto item:input.array()) { auto response=dispatch(item); if(!response.isUndefined()) responses.append(response); }
        if(input.array().isEmpty()) output=QJsonDocument(rpcError(QJsonValue::Null,-32600,"Invalid Request"));
        else if(!responses.isEmpty()) output=QJsonDocument(responses);
    } else { auto result=dispatch(input.object()); if(!result.isUndefined()) output=QJsonDocument(result.toObject()); }
    respond(socket,output.isNull()?202:200,output.isNull()?QByteArray():output.toJson(QJsonDocument::Compact));
}
QJsonValue McpServer::dispatch(const QJsonValue &value) {
    if(!value.isObject()) return rpcError(QJsonValue::Null,-32600,"Invalid Request");
    auto request=value.toObject(); auto id=request.value("id"); auto method=request["method"].toString();
    if(request["jsonrpc"]!="2.0" || method.isEmpty() || (request.contains("id") && !id.isString() && !id.isDouble()) || (request.contains("params") && !request["params"].isObject())) return rpcError(QJsonValue::Null,-32600,"Invalid Request");
    if(!request.contains("id")) return QJsonValue(QJsonValue::Undefined);
    auto params=request["params"].toObject(); QJsonObject result;
    if(method=="initialize") result={{"protocolVersion","2025-03-26"},{"capabilities",QJsonObject{{"tools",QJsonObject{}}}},{"serverInfo",QJsonObject{{"name","hon"},{"version","0.4.0"}}}};
    else if(method=="ping") result={};
    else if(method=="tools/list") result={{"tools",availableTools()}};
    else if(method=="tools/call") {
        QJsonObject schema;
        for(auto item:availableTools()) if(item.toObject()["name"]==params["name"] && params["name"].isString()) schema=item.toObject()["inputSchema"].toObject();
        if(schema.isEmpty()) return rpcError(id,-32602,"Unknown tool");
        if(params.contains("arguments") && !params["arguments"].isObject()) return rpcError(id,-32602,"arguments must be an object");
        const auto args=params["arguments"].toObject(); auto properties=schema["properties"].toObject();
        for(auto required:schema["required"].toArray()) if(!args.contains(required.toString())) return rpcError(id,-32602,"Missing argument: "+required.toString());
        for(auto it=args.begin();it!=args.end();++it) {
            auto type=properties[it.key()].toObject()["type"].toString(); auto v=it.value();
            if(type.isEmpty() || (type=="string" && !v.isString()) || (type=="object" && !v.isObject()) || ((type=="number" || type=="integer") && !v.isDouble()) || (type=="integer" && v.toDouble()!=v.toInt(-1))) return rpcError(id,-32602,"Invalid argument: "+it.key());
        }
        result=call(params["name"].toString(),args);
    } else return rpcError(id,-32601,"Method not found");
    return QJsonObject{{"jsonrpc","2.0"},{"id",id},{"result",result}};
}
QJsonObject McpServer::call(const QString &name,const QJsonObject &args) {
    QString message; QJsonObject result; bool ok=true;
    if(name=="preview_page" || name=="preview_image") {
        QImage image;
        const auto doc=m_editor->document();
        result={{"revision",m_editor->liveRevision()},{"dirty",m_editor->dirty()}};
        if(args.contains("expectedRevision") && args["expectedRevision"].toString()!=m_editor->liveRevision()) {
            ok=false; message="The editor changed. Read get_document again.";
        } else if(name=="preview_page") {
            const int page=args["page"].toInt(m_editor->page()),dpi=args["dpi"].toInt(120);
            if(page<0 || page>=m_editor->pageCount() || dpi<72 || dpi>180) { ok=false; message="Invalid page or preview DPI (72–180)"; }
            else {
                image=QImage(qRound(210/25.4*dpi),qRound(297/25.4*dpi),QImage::Format_RGB32);
                if(image.isNull()) { ok=false; message="Cannot allocate page preview"; }
                else {
                    QPainter painter(&image); painter.scale(dpi/72.0,dpi/72.0);
                    Hon::paintPage(&painter,doc,page,m_editor->root()); painter.end();
                    const auto p=doc["pages"].toArray()[page].toObject();
                    result["page"]=page; result["dpi"]=dpi; result["title"]=p["title"];
                    result["warnings"]=QJsonArray::fromStringList(m_editor->issues());
                    QJsonArray frames=p["frames"].toArray(),fonts;
                    if(page+1>=doc["masterStartPage"].toInt(1)) for(auto region:{"header","footer"}) for(auto f:doc[region].toArray()) frames.append(f);
                    QSet<QString> seen;
                    for(auto v:frames) {
                        const auto f=v.toObject(); if(f["type"]!="text" && f["type"]!="code") continue;
                        const auto family=f["fontFamily"].toString(Hon::defaultFont());
                        if(seen.contains(family)) continue;
                        seen.insert(family);
                        fonts.append(QJsonObject{{"requestedFamily",family},{"resolvedFamily",QFontInfo(QFont(family)).family()},{"available",QFontDatabase::families().contains(family)}});
                    }
                    result["fonts"]=fonts;
                }
            }
        } else {
            const auto source=args["source"].toString();
            const int limit=args["maxDimension"].toInt(1280);
            bool referenced=false;
            for(auto a:doc["assets"].toArray()) if(a.toObject()["source"]==source) referenced=true;
            auto scan=[&](const QJsonArray &frames) { for(auto v:frames) for(auto key:{"source","floatImage"}) if(v.toObject()[key]==source) referenced=true; };
            for(auto p:doc["pages"].toArray()) scan(p.toObject()["frames"].toArray());
            scan(doc["header"].toArray()); scan(doc["footer"].toArray());
            const auto path=Hon::assetPath(m_editor->root(),source);
            if(limit<128 || limit>2048) { ok=false; message="maxDimension must be 128–2048"; }
            else if(!referenced || path.isEmpty()) { ok=false; message="source must be an assets/ image referenced by the live document"; }
            else if(QFileInfo(path).size()>64*1024*1024) { ok=false; message="Image exceeds 64 MiB"; }
            else {
                QImageReader reader(path); reader.setAutoTransform(true);
                const auto original=reader.size();
                if(!original.isValid() || qint64(original.width())*original.height()>100000000) { ok=false; message="Cannot preview image dimensions"; }
                else {
                    if(original.width()>limit || original.height()>limit) reader.setScaledSize(original.scaled(QSize(limit,limit),Qt::KeepAspectRatio));
                    image=reader.read();
                    if(image.isNull()) { ok=false; message=reader.errorString(); }
                    else { result["source"]=source; result["originalWidth"]=original.width(); result["originalHeight"]=original.height(); }
                }
            }
        }
        if(ok) {
            QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly);
            if(!image.save(&buffer,"PNG")) { ok=false; message="Cannot encode preview"; }
            else {
                result["width"]=image.width(); result["height"]=image.height();
                return {{"content",QJsonArray{
                    QJsonObject{{"type","text"},{"text",QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact))}},
                    QJsonObject{{"type","image"},{"mimeType","image/png"},{"data",QString::fromLatin1(png.toBase64())}}}},
                    {"structuredContent",result},{"isError",false}};
            }
        }
    }
    else if(name=="get_document") result={{"document",m_editor->document()},{"revision",m_editor->liveRevision()},{"dirty",m_editor->dirty()},{"path",m_editor->filePath()},{"page",m_editor->page()},{"scope",m_editor->scope()},{"selection",m_editor->selection()},{"warnings",QJsonArray::fromStringList(m_editor->issues())}};
    else if(name=="list_templates") {
        for(auto templateName:Hon::templateNames()) result[templateName]=Hon::makeTemplate(templateName);
    }
    else if(name=="list_template_catalog") result["templates"]=QJsonArray::fromVariantList(Hon::templateCatalog());
    else if(name=="get_template") {
        const auto id=args["id"].toString();
        if(!Hon::templateNames().contains(id)) { ok=false; message="Unknown template id"; }
        else result["document"]=Hon::makeTemplate(id);
    }
    else if(name=="list_assets") result["assets"]=QJsonArray::fromVariantList(Hon::assetCatalog());
    else if(name=="list_blocks") {
        auto blocks=QJsonArray::fromVariantList(Hon::blockCatalog());
        for(int i=0;i<blocks.size();++i) { auto b=blocks[i].toObject(); b["frames"]=Hon::makeBlock(b["id"].toString()); blocks[i]=b; }
        result["blocks"]=blocks;
    }
    else if(name=="place_block" || name=="place_asset") {
        const auto id=args["id"].toString(); const int page=args["page"].toInt(-1);
        const double x=args["x"].toDouble(),y=args["y"].toDouble();
        if(args["expectedRevision"].toString()!=m_editor->liveRevision()) { ok=false; message="The editor changed. Read get_document again."; }
        else if(page<0 || page>=m_editor->pageCount() || x<0 || y<0 || x>205 || y>292) { ok=false; message="Invalid page or position"; }
        else if((name=="place_asset" && !Hon::hasVectorAsset(id) && ![&] { for(const auto &v:Hon::assetCatalog()) if(v.toMap()["id"]==id && v.toMap()["kind"]=="image") return true; return false; }()) || (name=="place_block" && Hon::makeBlock(id).isEmpty())) { ok=false; message="Unknown reusable element id"; }
        else {
            m_editor->setPage(page); m_editor->setScope("page"); const auto before=m_editor->liveRevision();
            if(name=="place_block") m_editor->addBlock(id,x,y); else m_editor->addCatalogAsset(id,x,y);
            ok=before!=m_editor->liveRevision(); if(!ok) message=m_editor->status();
        }
    }
    else if(name=="check_layout") {
        if(args.contains("expectedRevision") && args["expectedRevision"].toString()!=m_editor->liveRevision()) { ok=false; message="The editor changed. Read get_document again."; }
        else result=Hon::layoutReport(m_editor->document(),m_editor->root());
    }
    else if(name=="set_document") ok=m_editor->replaceDocument(args["document"].toObject(),args["expectedRevision"].toString(),&message);
    else if(name=="save_document") {
        if(args["expectedRevision"].toString()!=m_editor->liveRevision()) { ok=false; message="The editor changed. Read get_document again."; }
        else if(args.contains("path") && (!QDir::isAbsolutePath(args["path"].toString()) || !args["path"].toString().endsWith(".hon.json"))) { ok=false; message="path must be an absolute .hon.json path"; }
        else { ok=args.contains("path")?m_editor->saveAs(QUrl::fromLocalFile(args["path"].toString())):m_editor->save(); if(!ok) message=m_editor->status(); }
    } else if(name=="replace_image") {
        const int page=args["page"].toInt(-1); const auto scope=args["scope"].toString();
        const auto frameId=args["frameId"].toString(); const auto path=args["path"].toString();
        if(args["expectedRevision"].toString()!=m_editor->liveRevision()) { ok=false; message="The editor changed. Read get_document again."; }
        else if(page<0 || page>=m_editor->pageCount() || !QStringList{"page","header","footer"}.contains(scope) || frameId.isEmpty() || !QDir::isAbsolutePath(path)) { ok=false; message="Invalid page, scope, frame ID or absolute image path"; }
        else {
            const auto doc=m_editor->document();
            const auto frames=scope=="page"?doc["pages"].toArray()[page].toObject()["frames"].toArray():doc[scope].toArray();
            int index=-1;
            for(int i=0;i<frames.size();++i) if(frames[i].toObject()["id"].toString()==frameId) { index=i; break; }
            if(index<0 || frames[index].toObject()["type"]!="image") { ok=false; message="Image frame not found in the specified page or scope"; }
            else { ok=m_editor->replaceImageAt(page,scope,index,QUrl::fromLocalFile(path),&message); if(ok) result["frameId"]=frameId; }
        }
    } else if(name=="place_image") {
        int page=args["page"].toInt(-1); auto scope=args["scope"].toString();
        if(args["expectedRevision"].toString()!=m_editor->liveRevision()) { ok=false; message="The editor changed. Read get_document again."; }
        else if(page<0 || page>=m_editor->pageCount() || !QStringList{"page","header","footer"}.contains(scope) || args["x"].toDouble()<0 || args["y"].toDouble()<0 || args["x"].toDouble()>205 || args["y"].toDouble()>292) { ok=false; message="Invalid page, scope or position"; }
        else { m_editor->setPage(page); m_editor->setScope(scope); ok=m_editor->placeImage(args["path"].toString(),args["x"].toDouble(),args["y"].toDouble(),&message); }
    } else {
        const auto filename=args["filename"].toString(); auto extension=name=="export_pdf"?QString(".pdf"):QString(".png");
        if(m_editor->filePath().isEmpty()) { ok=false; message="Save the project before exporting through MCP"; }
        else if(filename.isEmpty() || filename.contains('/') || filename.contains('\\') || filename.contains(':') || !filename.endsWith(extension,Qt::CaseInsensitive)) { ok=false; message="filename must be a plain filename with the correct extension"; }
        else {
            auto dest=QDir(m_editor->root()).filePath(filename);
            ok=name=="export_pdf"?Hon::exportPdf(dest,m_editor->document(),m_editor->root(),&message):Hon::exportPng(dest,m_editor->document(),args["page"].toInt(-1),m_editor->root(),args["dpi"].toInt(),&message);
            result={{"path",dest}};
        }
    }
    if(ok) result["revision"]=m_editor->liveRevision();
    QString content=ok?QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)):message;
    return {{"content",QJsonArray{QJsonObject{{"type","text"},{"text",content}}}},{"isError",!ok}};
}
