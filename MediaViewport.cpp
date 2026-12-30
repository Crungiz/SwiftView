#include "MediaViewport.h"
#include <QImageReader>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QScrollBar>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

MediaViewport::MediaViewport(QWidget* parent) : QGraphicsView(parent) {
    m_scene = new QGraphicsScene(this);
    setScene(m_scene);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundBrush(QColor(11, 11, 13));
    setRenderHints(QPainter::SmoothPixmapTransform);
    setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    setOptimizationFlags(QGraphicsView::DontAdjustForAntialiasing);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setMouseTracking(true);

    m_pixmapItem = new QGraphicsPixmapItem();
    m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);
    m_pixmapItem->setCacheMode(QGraphicsItem::NoCache);
    m_scene->addItem(m_pixmapItem);

    m_videoItem = new QGraphicsVideoItem();
    m_videoItem->setPos(0, 0);
    m_videoItem->setSize(QSizeF(960, 540));
    m_scene->addItem(m_videoItem);
    m_videoItem->hide();

    m_inertiaTimer = new QTimer(this);
    m_inertiaTimer->setInterval(16);
    connect(m_inertiaTimer, &QTimer::timeout, this, [this]() {
        if (m_panVelocity.manhattanLength() < 0.35) {
            m_panVelocity = QPointF(0, 0);
            m_inertiaTimer->stop();
            return;
        }
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - int(std::round(m_panVelocity.x())));
        verticalScrollBar()->setValue(verticalScrollBar()->value() - int(std::round(m_panVelocity.y())));
        m_panVelocity *= 0.84;
    });

    connect(m_videoItem, &QGraphicsVideoItem::nativeSizeChanged, this, [this](const QSizeF& sz) {
        applyVideoResolution(sz);
    });
}

void MediaViewport::applyVideoResolution(const QSizeF& sz) {
    if (sz.width() >= 16 && sz.height() >= 16) {
        m_videoItem->setPos(0, 0);
        m_videoItem->setSize(sz);
        m_mediaSize = sz;
        m_rotationDeg = 0;
        m_flippedH = false;
        m_scene->setSceneRect(QRectF(QPointF(0, 0), sz));
        resetFit();
        QTimer::singleShot(0, this, [this]() { if (!m_userZoomed) resetFit(); });
        emit videoNativeSizeReady(sz.toSize());
    }
}

void MediaViewport::setCanvasColor(const QColor& c) {
    setBackgroundBrush(c);
}

void MediaViewport::showPixmap(const QPixmap& pix) {
    stopMovie();
    m_videoItem->hide();
    m_pixmapItem->show();
    m_rotationDeg = 0;
    m_flippedH = false;
    m_pixmapItem->setTransform(QTransform());
    m_pixmapItem->setRotation(0);
    m_pixmapItem->setPos(0, 0);
    m_pixmapItem->setPixmap(pix);
    m_pixmapItem->setTransformOriginPoint(pix.width() / 2.0, pix.height() / 2.0);
    m_mediaSize = pix.size();
    m_scene->setSceneRect(QRectF(QPointF(0, 0), m_mediaSize));
    resetFit();
}
void MediaViewport::showMovie(const QString& path, const QByteArray& bytes, const QPixmap& f0) {
    stopMovie(); m_videoItem->hide();
    m_rotationDeg = 0; m_flippedH = false; m_pixmapItem->setTransform(QTransform()); m_pixmapItem->setRotation(0); m_pixmapItem->setPos(0, 0); m_mediaSize = QSizeF();
    if (!f0.isNull()) { m_pixmapItem->setPixmap(f0); m_pixmapItem->setTransformOriginPoint(f0.width()/2.0, f0.height()/2.0); m_mediaSize = f0.size(); m_scene->setSceneRect(QRectF(QPointF(0,0), m_mediaSize)); m_pixmapItem->show(); resetFit(); }
    else { m_pixmapItem->setPixmap(QPixmap()); m_pixmapItem->show(); }
    QSize sz;
    if (!bytes.isEmpty()) { m_mData = bytes; m_buf = new QBuffer(&m_mData, this); m_buf->open(QIODevice::ReadOnly); QImageReader p(m_buf); if (!p.canRead()) { stopMovie(); return; } sz = p.size(); m_buf->seek(0); m_movie = new QMovie(m_buf, QByteArray(), this); }
    else { QImageReader p(path); if (!p.canRead()) { stopMovie(); return; } sz = p.size(); m_movie = new QMovie(path, QByteArray(), this); }
    m_movie->setCacheMode(QMovie::CacheNone);
    if (sz.isValid() && (sz.width() > 2560 || sz.height() > 2560)) m_movie->setScaledSize(sz.scaled(2560, 2560, Qt::KeepAspectRatio));
    connect(m_movie, &QMovie::error, this, [this](QImageReader::ImageReaderError){ stopMovie(); });
    connect(m_movie, &QMovie::frameChanged, this, [this](){ if (!m_movie) return; QPixmap fr = m_movie->currentPixmap(); if (fr.isNull()) return; m_pixmapItem->setPixmap(fr); if (m_mediaSize.isEmpty()) { m_pixmapItem->setTransformOriginPoint(fr.width()/2.0, fr.height()/2.0); m_mediaSize = fr.size(); m_scene->setSceneRect(QRectF(QPointF(0,0), m_mediaSize)); resetFit(); } });
    if (m_movie->isValid()) m_movie->start(); else stopMovie();
}void MediaViewport::toggleMoviePause() {
    if (!m_movie) return;
    if (m_movie->state() == QMovie::Running) m_movie->setPaused(true);
    else m_movie->setPaused(false);
}

void MediaViewport::stepMovieFrame(int delta) {
    if (!m_movie) return;
    if (m_movie->state() == QMovie::Running) m_movie->setPaused(true);
    int total = m_movie->frameCount();
    if (total > 0) {
        int cur = m_movie->currentFrameNumber();
        int nxt = (cur + delta + total) % total;
        m_movie->jumpToFrame(nxt);
    } else if (delta > 0) {
        m_movie->jumpToNextFrame();
    }
}

void MediaViewport::prepareVideo() {
    stopMovie();
    m_scene->update();
    viewport()->update();
    bool wasImage = m_pixmapItem->isVisible();
    m_pixmapItem->setPixmap(QPixmap());
    m_pixmapItem->hide();
    m_rotationDeg = 0;
    m_flippedH = false;
    m_userZoomed = false;

    if (m_videoItem) {
        m_videoItem->disconnect(this);
        m_scene->removeItem(m_videoItem);
        delete m_videoItem;
        m_videoItem = nullptr;
    }
    m_videoItem = new QGraphicsVideoItem();
    m_videoItem->setPos(0, 0);
    m_videoItem->setSize(QSizeF(960, 540));
    m_scene->addItem(m_videoItem);
    connect(m_videoItem, &QGraphicsVideoItem::nativeSizeChanged, this, [this](const QSizeF& sz) {
        applyVideoResolution(sz);
    });

    if (wasImage || m_mediaSize.isEmpty()) {
        resetTransform();
        QSizeF fallback(std::max(320, width()), std::max(240, height()));
        m_videoItem->setPos(0, 0);
        m_videoItem->setSize(fallback);
        m_mediaSize = fallback;
        m_scene->setSceneRect(QRectF(QPointF(0, 0), fallback));
        resetFit();
    }
    m_videoItem->show();
}
void MediaViewport::updateItemTransforms() {
    if (!m_pixmapItem->isVisible() || m_mediaSize.isEmpty()) return;
    double cx = m_mediaSize.width() / 2.0;
    double cy = m_mediaSize.height() / 2.0;
    QTransform tr;
    tr.translate(cx, cy);
    tr.rotate(m_rotationDeg);
    if (m_flippedH) tr.scale(-1.0, 1.0);
    tr.translate(-cx, -cy);
    m_pixmapItem->setTransform(tr);
}

void MediaViewport::rotateBy(int deltaDeg) {
    if (!m_pixmapItem->isVisible() || m_mediaSize.isEmpty()) return;
    m_rotationDeg = ((m_rotationDeg + deltaDeg) % 360 + 360) % 360;
    updateItemTransforms();
    resetFit();
}

void MediaViewport::resetRotation() {
    m_rotationDeg = 0;
    updateItemTransforms();
    resetFit();
}

void MediaViewport::toggleHorizontalFlip() {
    if (!m_pixmapItem->isVisible() || m_mediaSize.isEmpty()) return;
    m_flippedH = !m_flippedH;
    updateItemTransforms();
}

void MediaViewport::setFillScreen(bool fill) { if (m_fillScreen != fill) { m_fillScreen = fill; resetFit(); } }

void MediaViewport::resetFit() {
    m_inertiaTimer->stop();
    m_panVelocity = QPointF(0, 0);
    m_userZoomed = false;
    resetTransform();
    if (m_mediaSize.isEmpty() || width() <= 0 || height() <= 0) return;

    bool swapped = (m_rotationDeg == 90 || m_rotationDeg == 270);
    double effW = swapped ? m_mediaSize.height() : m_mediaSize.width();
    double effH = swapped ? m_mediaSize.width() : m_mediaSize.height();

    m_scene->setSceneRect(QRectF(0, 0, m_mediaSize.width(), m_mediaSize.height()));

    double containScale = std::min(double(width()) / effW, double(height()) / effH);
    if (m_fillScreen) {
        double coverScale = std::max(double(width()) / effW, double(height()) / effH);
        // Upscale smaller media to full screen edges + gently eliminate letterbox bars (max 1.22x) without over-zooming/cropping
        m_fitScale = std::min(coverScale, containScale * 1.22);
    } else {
        m_fitScale = std::min(containScale, 1.0);
    }

    scale(m_fitScale, m_fitScale);
    centerOn(m_mediaSize.width() / 2.0, m_mediaSize.height() / 2.0);
}
void MediaViewport::toggleDoubleClickZoom() {
    if (m_mediaSize.isEmpty()) return;
    if (m_userZoomed) {
        resetFit();
    } else {
        m_userZoomed = true;
        double pad = std::max(m_mediaSize.width(), m_mediaSize.height()) * 2.0; m_scene->setSceneRect(QRectF(-pad, -pad, m_mediaSize.width() + pad*2.0, m_mediaSize.height() + pad*2.0));
        scale(2.2, 2.2);
    }
}

void MediaViewport::toggleOneToOneZoom() {
    if (m_mediaSize.isEmpty()) return;
    double cur = transform().m11();
    if (std::abs(cur - 1.0) < 0.02 && m_userZoomed) {
        resetFit();
    } else {
        resetTransform();
        m_userZoomed = true;
        double pad = std::max(m_mediaSize.width(), m_mediaSize.height()) * 2.0; m_scene->setSceneRect(QRectF(-pad, -pad, m_mediaSize.width() + pad*2.0, m_mediaSize.height() + pad*2.0));
        centerOn(m_mediaSize.width() / 2.0, m_mediaSize.height() / 2.0);
    }
}

void MediaViewport::stopMovie() {
    if (m_movie) {
        m_movie->disconnect(this);
        m_movie->stop();
        delete m_movie;
        m_movie = nullptr;
    }
    if (m_buf) {
        m_buf->close();
        delete m_buf;
        m_buf = nullptr;
    }
    m_mData.clear();
}

void MediaViewport::resizeEvent(QResizeEvent* e) {
    QGraphicsView::resizeEvent(e);
    if (!m_userZoomed) resetFit();
}

void MediaViewport::wheelEvent(QWheelEvent* e) {
    if (m_mediaSize.isEmpty()) return;
    double factor = (e->angleDelta().y() > 0) ? 1.15 : (1.0 / 1.15);
    double cur = transform().m11();
    double nxt = std::clamp(cur * factor, 0.08, 25.0);
    scale(nxt / cur, nxt / cur);
    m_userZoomed = (nxt > m_fitScale * 1.02);
    if (m_userZoomed && !m_mediaSize.isEmpty()) { double pad = std::max(m_mediaSize.width(), m_mediaSize.height()) * 2.0; m_scene->setSceneRect(QRectF(-pad, -pad, m_mediaSize.width() + pad*2.0, m_mediaSize.height() + pad*2.0)); }
}

void MediaViewport::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::MiddleButton) {
        resetFit();
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton) {
        if (e->position().x() >= width() - 46 && e->position().y() <= 30) { emit viewportLeftClicked(e->position()); e->accept(); return; }
        if (m_userZoomed) {
            m_inertiaTimer->stop();
            m_panVelocity = QPointF(0, 0);
            m_panning = true;
            m_lastPanPos = e->pos();
            setCursor(Qt::ClosedHandCursor);
        } else {
            emit viewportLeftClicked(e->position());
        }
    } else if (e->button() == Qt::RightButton) {
        emit viewportRightClicked(e->globalPosition().toPoint());
    }
    QGraphicsView::mousePressEvent(e);
}

void MediaViewport::mouseMoveEvent(QMouseEvent* e) {
    emit viewportMouseMoved(e->pos());
    if (m_panning) {
        QPoint d = e->pos() - m_lastPanPos;
        m_lastPanPos = e->pos();
        m_panVelocity = QPointF(d.x(), d.y());
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - d.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - d.y());
    }
    QGraphicsView::mouseMoveEvent(e);
}

void MediaViewport::mouseReleaseEvent(QMouseEvent* e) {
    if (m_panning && e->button() == Qt::LeftButton) {
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        if (m_panVelocity.manhattanLength() > 1.5) {
            m_inertiaTimer->start();
        }
    }
    QGraphicsView::mouseReleaseEvent(e);
}

void MediaViewport::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        if (e->position().x() >= width() - 46 && e->position().y() <= 30) { emit viewportLeftClicked(e->position()); e->accept(); return; }
        double x = e->position().x();
        double y = e->position().y();
        if ((x < width() * 0.14 || x > width() * 0.86) && y > 30) {
            emit viewportLeftClicked(e->position());
            e->accept();
            return;
        }
        emit viewportDoubleClicked();
        e->accept();
    }
}







