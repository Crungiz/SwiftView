#pragma once

#include <QDialog>
#include <QSlider>
#include <QString>
#include <QVariantAnimation>
#include <QWidget>

class ScrubSlider : public QSlider {
    Q_OBJECT
public:
    explicit ScrubSlider(Qt::Orientation orientation, QWidget* parent = nullptr);
    void setAccentColor(const QColor& c) { m_accent = c; update(); }
    void setLoopMarkers(int startMs, int endMs) { m_loopStart = startMs; m_loopEnd = endMs; update(); }

signals:
    void scrubStarted(int value);
    void scrubDragging(int value);
    void scrubFinished(int value);
    void loopMarkersChanged(int startMs, int endMs);

protected:
    int posToVal(const QPoint& pos) const;
    int valToX(int v) const;
    int hitTestMarker(int x) const;
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    QColor m_accent{80, 175, 255};
    int m_loopStart = -1, m_loopEnd = -1;
    int m_dragMarker = 0;
    bool m_dragging = false;
};
class CaptionButton : public QWidget {
    Q_OBJECT
public:
    enum Kind { Minimize, Maximize, Close };

    CaptionButton(Kind kind, QWidget* parent = nullptr);
    void setMaximizedState(bool max);

signals:
    void clicked();

protected:
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void paintEvent(QPaintEvent* e) override;

private:
    Kind m_kind;
    bool m_isMaximized = false;
    bool m_pressed = false;
    double m_hoverProgress = 0.0;
    QVariantAnimation* m_anim = nullptr;
};

class HudIconButton : public QWidget {
    Q_OBJECT
public:
    enum Mode { PlayPause, MuteToggle };

    HudIconButton(Mode mode, QWidget* parent = nullptr);
    void setActiveState(bool active);

signals:
    void clicked();
    void hovered();

protected:
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void paintEvent(QPaintEvent* e) override;

private:
    Mode m_mode;
    bool m_active = false;
    double m_hover = 0.0;
    QVariantAnimation* m_anim = nullptr;
};

class SpeedPillButton : public QWidget {
    Q_OBJECT
public:
    explicit SpeedPillButton(QWidget* parent = nullptr);
    void setSpeed(double rate);
    void setAccentColor(const QColor& c);

signals:
    void clicked();

protected:
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void paintEvent(QPaintEvent* e) override;

private:
    double m_rate = 1.0;
    double m_hover = 0.0;
    QColor m_accent = Qt::white;
    QVariantAnimation* m_anim = nullptr;
};

class SavePromptDialog : public QDialog {
    Q_OBJECT
public:
    SavePromptDialog(const QString& fileName, int degrees, const QColor& accent, QWidget* parent = nullptr);
};

class KeybindsDialog : public QDialog {
    Q_OBJECT
public:
    explicit KeybindsDialog(const QColor& accent, QWidget* parent = nullptr);
};

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(const QColor& accent, QWidget* parent = nullptr);
};

class PillContainer : public QWidget {

    Q_OBJECT
public:
    explicit PillContainer(double radius, QWidget* parent = nullptr);
    void setColors(const QColor& bg, const QColor& border);

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    double m_radius = 18.0;
    QColor m_bg = QColor(18, 18, 22, 234);
    QColor m_border = QColor(255, 255, 255, 28);
};
