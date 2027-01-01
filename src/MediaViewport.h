#pragma once

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGraphicsVideoItem>
#include <QGraphicsView>
#include <QBuffer>
#include <QByteArray>
#include <QMovie>
#include <QTimer>
#include <QVariantAnimation>

class MediaViewport : public QGraphicsView {
    Q_OBJECT
public:
    explicit MediaViewport(QWidget* parent = nullptr);

    QGraphicsVideoItem* videoItem() const { return m_videoItem; }
    void applyVideoResolution(const QSizeF& sz);
    void setCanvasColor(const QColor& c);

    void showPixmap(const QPixmap& pix);
    void showMovie(const QString& path, const QByteArray& bytes = QByteArray(), const QPixmap& f0 = QPixmap());
    void prepareVideo();

    bool isMovieActive() const { return m_movie != nullptr; }
    void toggleMoviePause();
    void stepMovieFrame(int delta);

    void rotateBy(int deltaDeg);
    void resetRotation();
    int rotationDegrees() const { return m_rotationDeg; }

    void toggleHorizontalFlip();
    bool isHorizontallyFlipped() const { return m_flippedH; }

    void setFillScreen(bool fill);
    bool isFillScreen() const { return m_fillScreen; }
    void resetFit();
    void toggleDoubleClickZoom();
    void toggleOneToOneZoom();
    QSize currentMediaSize() const { return m_mediaSize.toSize(); }

signals:
    void videoNativeSizeReady(const QSize& size);
    void viewportMouseMoved(const QPoint& pos);
    void viewportLeftClicked(const QPointF& pos);
    void viewportDoubleClicked();
    void viewportRightClicked(const QPoint& globalPos);

protected:
    void resizeEvent(QResizeEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;

private:
    void stopMovie();
    void updateItemTransforms();

    QGraphicsScene* m_scene = nullptr;
    QGraphicsPixmapItem* m_pixmapItem = nullptr;
    QGraphicsVideoItem* m_videoItem = nullptr;
    QMovie* m_movie = nullptr;
    QBuffer* m_buf = nullptr;
    QByteArray m_mData;
    QString m_moviePath;
    int m_movieStepFrame = -1;

    QSizeF m_mediaSize;
    double m_fitScale = 1.0;
    int m_rotationDeg = 0;
    bool m_flippedH = false;
    bool m_fillScreen = false;
    bool m_userZoomed = false;
    bool m_panning = false;
    QPoint m_lastPanPos;
    QPointF m_panVelocity;
    QTimer* m_inertiaTimer = nullptr;
};





