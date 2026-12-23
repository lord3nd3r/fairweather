#include "weather_map_widget.h"
#include "weather_utils.h"
#include <QFutureWatcher>
#include <QPainter>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>

namespace fw {
namespace {
const QString archive = QStringLiteral("https://unidata-nexrad-level2.s3.amazonaws.com/");
constexpr int volumeLimit = 32 * 1024 * 1024;

QNetworkRequest radarRequest(const QString& path) {
    QNetworkRequest request(QUrl(archive + path));
    request.setTransferTimeout(30000);
    request.setHeader(QNetworkRequest::UserAgentHeader, appNameAndVersion());
    return request;
}

QImage decode(const QByteArray& data, const radar::Station* station, int options) {
    auto decoded = radar::render(reinterpret_cast<const uint8_t*>(data.constData()), data.size(),
                                 *station, radar::Product(options & 3), options & 4, options & 8, options & 16);
    if (decoded.indices.empty()) return {};
    QImage image(decoded.indices.data(), radar::side, radar::side, radar::side, QImage::Format_Indexed8);
    for (int i=0; i<256; ++i) image.setColor(i, decoded.colors[i]);
    return image.copy();
}

QString timestamp(const QDateTime& time) {
    return time.toString("HH:mm 'UTC'") + QString(" · %1m ago").arg(qMax<qint64>(0, time.secsTo(QDateTime::currentDateTimeUtc())/60));
}
}

int WeatherMapWidget::frameCount() const {
    if (!m_radarVisible) return 0;
    switch (effectiveRadarSource()) {
        case RadarSource::Local: return m_scans.size();
        case RadarSource::Future: return 6;
        case RadarSource::IemNexrad: return m_iemFrames.size();
        default: return 1;
    }
}

QString WeatherMapWidget::forecastTime() const {
    return m_reference.addSecs((m_radarFrameIdx+1)*3600).toString("yyyy-MM-dd'T'HH:00:00'Z'");
}

QString WeatherMapWidget::currentRadarFrameLabel() const {
    if (!m_radarVisible) return "Radar off";
    switch (effectiveRadarSource()) {
        case RadarSource::Local: {
            if (!m_station) return "No WSR-88D within 245 km";
            const QString id = (m_autoStation ? QString("Auto HD · ") : QString()) + QString::fromLatin1(m_station->id);
            if (!m_scanStatus.isEmpty()) return id + " · " + m_scanStatus;
            if (m_scans.isEmpty()) return id + " · No recent scans";
            return id + " · " + timestamp(m_scans.at(m_radarFrameIdx).timestamp);
        }
        case RadarSource::Future:
            return "Forecast · " + forecastTime().mid(11,5) + " UTC · GDPS 15 km";
        case RadarSource::EcccWms: return "ECCC radar";
        case RadarSource::DwdWms: return "DWD radar";
        case RadarSource::RainViewer:
            return m_rainViewer.valid ? "RainViewer · " + timestamp(QDateTime::fromSecsSinceEpoch(m_rainViewer.timestamp).toUTC())
                                      : "Waiting for RainViewer";
        default: {
            static const char* offsets[] = {"−50m","−40m","−30m","−20m","−10m","−5m","latest"};
            return QString("IEM · %1").arg(offsets[m_radarFrameIdx]);
        }
    }
}

void WeatherMapWidget::settleAuto(bool force) {
    m_settle.stop();
    const bool automatic=m_radarVisible && m_radarSource==RadarSource::Auto;
    m_closeZoom=automatic && m_zoom>=(m_closeZoom?8:9);
    const radar::Station* next=nullptr;
    if (m_closeZoom) {
        double best=1e6;
        int rank=0;
        for (const auto& candidate:radar::nearby(m_centerLat,m_centerLon)) {
            if (++rank>3) break;
            if (m_failedSites.value(candidate.site->id)>m_tileClock.elapsed()) continue;
            const double score=candidate.km-(candidate.site==m_autoStation?15.:0.);
            if (score<best) { next=candidate.site; best=score; }
        }
    }
    if (!force && next==m_autoStation) return;
    m_fade.stop();
    m_blend=1;
    if (next && m_autoStation && !m_image.isNull()) {
        m_previous=m_image;
        m_previousSite=m_autoStation;
    } else if (!next || !m_autoStation) {
        m_previous={};
        m_previousSite=nullptr;
    }
    m_handoff=next!=nullptr;
    m_autoStation=next;
    resetTimeline();
    if (automatic && !next && effectiveRadarSource()==RadarSource::RainViewer && !m_rainViewer.valid)
        emit rainViewerRefreshNeeded();
}

bool WeatherMapWidget::tryNextStation() {
    if (!m_autoStation || m_radarFrameIdx+1<frameCount() || m_loopTimer->isActive()) return false;
    m_failedSites.insert(m_autoStation->id,m_tileClock.elapsed()+240000);
    settleAuto();
    return true;
}

void WeatherMapWidget::startFade() {
    if (!m_handoff) return;
    m_handoff=false;
    if (m_image.isNull() || m_loopTimer->isActive() || m_radarFrameIdx+1<frameCount()) {
        m_previous={};
        return;
    }
    m_blend=0;
    m_fadeTime.start();
    m_fade.start(16);
}

void WeatherMapWidget::resetTimeline() {
    const int generation = ++m_generation;
    m_loopTimer->stop();
    emit playbackStopped();
    if (m_volumeRequest) m_volumeRequest->abort();
    m_busy = false;
    m_image = {};
    m_scans.clear();
    m_reference = QDateTime::currentDateTimeUtc();
    m_radarFrameIdx = effectiveRadarSource()==RadarSource::IemNexrad ? int(m_iemFrames.size())-1 : 0;
    m_station = m_autoStation ? m_autoStation : m_hasMarker ? radar::nearest(m_markerLat, m_markerLon) : nullptr;
    m_scanStatus = "Checking scans…";
    emit radarFrameChanged(currentRadarFrameLabel());
    repaintMap();
    if (!m_station || !m_radarVisible || effectiveRadarSource()!=RadarSource::Local) return;

    const QString id = QString::fromLatin1(m_station->id);
    const auto earliest = m_reference.addSecs(-7200);
    QList<QDate> dates{m_reference.date()};
    if (earliest.date()!=dates.first()) dates.append(earliest.date());
    auto scans=std::make_shared<QVector<Scan>>();
    auto remaining = std::make_shared<int>(dates.size());
    for (const auto& day:dates) {
        const QString prefix = day.toString("yyyy/MM/dd/") + id + "/";
        auto* reply = m_nam->get(radarRequest("?list-type=2&prefix=" + prefix));
        attachResponseSizeGuard(reply,kMaxJsonResponseBytes);
        connect(reply,&QNetworkReply::finished,this,[this,reply,generation,earliest,prefix,id,remaining,scans] {
            reply->deleteLater();
            if (generation!=m_generation) return;
            QByteArray data;
            if (!reply->error() && readBoundedReply(reply,kMaxJsonResponseBytes,data)) {
                QXmlStreamReader xml(data);
                const QRegularExpression pattern("^" + prefix + id + "([0-9]{8}_[0-9]{6})_V06$");
                while (!xml.atEnd()) {
                    xml.readNext();
                    if (!xml.isStartElement() || xml.name()!=QLatin1String("Key")) continue;
                    const auto key = xml.readElementText();
                    const auto match = pattern.match(key);
                    if (!match.hasMatch()) continue;
                    auto t = QDateTime::fromString(match.captured(1)+" UTC","yyyyMMdd_HHmmss t");
                    if (t.isValid() && t>=earliest && t<=m_reference) scans->append({t.toUTC(),key});
                }
            }
            if (--*remaining) return;
            m_scans=std::move(*scans);
            std::sort(m_scans.begin(),m_scans.end(),[](const Scan& a,const Scan& b){return a.timestamp<b.timestamp;});
            m_scanStatus.clear();
            if (m_autoStation && (m_scans.isEmpty() || m_scans.last().timestamp.secsTo(QDateTime::currentDateTimeUtc())>1800)
                && tryNextStation()) return;
            if (!m_scans.isEmpty()) seek(int(m_scans.size())-1);
            else emit radarFrameChanged(currentRadarFrameLabel());
        });
    }
}

void WeatherMapWidget::setLocalOptions(int options) {
    if (m_options==options) return;
    m_options=options;
    // Product changes must never crossfade different physical quantities.
    m_previous={};
    m_fade.stop();
    m_blend=1;
    m_handoff=false;
    if (effectiveRadarSource()==RadarSource::Local && !m_scans.isEmpty()) {
        m_image={};
        seek(m_radarFrameIdx);
    }
}

void WeatherMapWidget::seek(int index) {
    if (index<0 || index>=frameCount()) return;
    m_radarFrameIdx=index;
    if (effectiveRadarSource()==RadarSource::Local) loadScan();
    emit radarFrameChanged(currentRadarFrameLabel());
    repaintMap();
}

void WeatherMapWidget::advanceRadarFrame() {
    if (!isVisible() || m_busy || frameCount()<2) return;
    if (effectiveRadarSource()==RadarSource::Future || effectiveRadarSource()==RadarSource::IemNexrad) {
        const auto prefix=effectiveRadarSource()==RadarSource::Future ? "future_"+forecastTime() : m_iemFrames.at(m_radarFrameIdx);
        for (const auto& key:m_inFlight) if (key.startsWith(prefix+"_")) return;
    }
    seek((m_radarFrameIdx+1)%frameCount());
}

void WeatherMapWidget::loadScan() {
    const int generation=++m_generation;
    if (m_volumeRequest) m_volumeRequest->abort();
    const QString key=m_scans.at(m_radarFrameIdx).key;
    const QString cacheKey=key+QString::number(m_options);
    m_scanStatus.clear();
    m_busy=false;
    if (auto* image=m_rendered.object(cacheKey)) {
        m_image=*image;
        startFade();
        return;
    }
    m_busy=true;
    if (!m_loopTimer->isActive()) m_image={};
    m_scanStatus="Loading "+m_scans.at(m_radarFrameIdx).timestamp.toString("HH:mm 'UTC'")+"…";
    auto render=[this,cacheKey,generation](QByteArray bytes) {
        auto* watcher=new QFutureWatcher<QImage>(this);
        connect(watcher,&QFutureWatcher<QImage>::finished,this,[this,generation,cacheKey,watcher] {
            watcher->deleteLater();
            if (generation!=m_generation) return;
            m_image=watcher->result();
            m_busy=false;
            m_scanStatus.clear();
            if (m_image.isNull()) {
                if (tryNextStation()) return;
                m_scanStatus="Product unavailable";
            }
            else {
                m_rendered.insert(cacheKey,new QImage(m_image));
                startFade();
            }
            emit radarFrameChanged(currentRadarFrameLabel());
            repaintMap();
        });
        watcher->setFuture(QtConcurrent::run([bytes,site=m_station,options=m_options] {
            return decode(bytes,site,options);
        }));
    };
    if (auto* data=m_volumes.object(key)) return render(*data);
    auto* reply=m_nam->get(radarRequest(key));
    m_volumeRequest=reply;
    attachResponseSizeGuard(reply,volumeLimit);
    connect(reply,&QNetworkReply::finished,this,[this,generation,key,reply,render] {
        reply->deleteLater();
        if (generation!=m_generation) return;
        QByteArray bytes;
        if (reply->error() || !readBoundedReply(reply,volumeLimit,bytes)) {
            if (tryNextStation()) return;
            m_scanStatus="Scan unavailable";
            m_image={};
            m_busy=false;
            emit radarFrameChanged(currentRadarFrameLabel());
            repaintMap();
            return;
        }
        m_volumes.insert(key,new QByteArray(bytes),int(bytes.size()/1024)+1);
        render(bytes);
    });
}

void WeatherMapWidget::drawLocal(QPainter& p) {
    auto draw=[&](const radar::Station* station,const QImage& image,double opacity) {
        if (!station || image.isNull() || opacity<=0) return;
        auto center=lonLatToScreen(station->lon,station->lat);
        const double world=256.*(1<<m_zoom);
        center.setX(width()/2.+std::remainder(center.x()-width()/2.,world));
        double r=world*radar::halfWidth(station->lat)/(2*M_PI);
        p.save();
        p.setOpacity(m_opacity*opacity);
        p.setRenderHint(QPainter::SmoothPixmapTransform, m_options&8);
        p.drawImage(QRectF(center.x()-r,center.y()-r,2*r,2*r),image);
        p.restore();
    };
    draw(m_previousSite,m_previous,m_image.isNull()?1.:1.-m_blend);
    draw(m_station,m_image,m_blend);
}

void WeatherMapWidget::drawForecast(QPainter& p) {
    const auto time=forecastTime();
    drawTileLayer(p,"future_"+time,qMin(m_zoom,6),m_opacity,false,[time](int z,int x,int y) {
        const auto b=tileToWebMercatorBbox(z,x,y);
        return QUrl(QString("https://geo.weather.gc.ca/geomet?service=WMS&version=1.3.0&request=GetMap"
                            "&layers=GDPS_15km_PrecipRate&styles=PRECIPPRTMMH&format=image/png&transparent=true"
                            "&crs=EPSG:3857&width=256&height=256&time=%1&bbox=%2,%3,%4,%5")
                        .arg(time).arg(b.minX,0,'f',3).arg(b.minY,0,'f',3).arg(b.maxX,0,'f',3).arg(b.maxY,0,'f',3));
    });
}

void WeatherMapWidget::drawLegend(QPainter& p) {
    const bool forecast=effectiveRadarSource()==RadarSource::Future;
    if (!forecast && (effectiveRadarSource()!=RadarSource::Local || m_image.isNull())) return;
    const QString labels[]={"−5     10     25     40     55     70 dBZ","−30  Toward      0      Away  +30 m/s",
                           "≤0.70      0.80      0.90      1.00 CC","−4       −2       0       2       4       6       8 dB"};
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10,22,38,235));
    p.drawRoundedRect(10,10,284,48,8,8);
    QLinearGradient ramp(20,0,284,0);
    if (forecast) {
        const int colors[]={0x00007e,0x0000e5,0x0081ff,0x23f7db,0xa0fa59,0xffef00,0xff6700,0xed0000,0x7e0000};
        for (int i=0;i<9;++i) ramp.setColorAt(i/8.,QColor::fromRgb(colors[i]));
    } else {
        for (int i=1;i<=255;++i) ramp.setColorAt((i-1)/254.,QColor::fromRgb(m_image.color(i)));
    }
    p.fillRect(20,19,264,9,ramp);
    p.setPen(Qt::white);
    auto f=font(); f.setPixelSize(12); p.setFont(f);
    p.drawText(QRect(14,30,276,22),Qt::AlignCenter,forecast ?
        QString(".01    .05    .1    .5    1    5    10    20    50 mm/h") : labels[m_options&3]);
    p.restore();
}
}
