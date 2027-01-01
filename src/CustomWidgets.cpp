#include "CustomWidgets.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QVBoxLayout>
#include <algorithm>
#include <QFrame>
#include <QGridLayout>
#include <QIcon>

// --- ScrubSlider ---

ScrubSlider::ScrubSlider(Qt::Orientation orientation, QWidget* parent)
    : QSlider(orientation, parent) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setMouseTracking(true);
    setAttribute(Qt::WA_TranslucentBackground);
}

int ScrubSlider::posToVal(const QPoint& pos) const {
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    QRect gr = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
    QRect sr = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
    if (orientation() == Qt::Horizontal) {
        int len = sr.width(), sMin = gr.x(), sMax = gr.right() - len + 1;
        int p = std::clamp(pos.x() - len / 2, sMin, std::max(sMin, sMax));
        return QStyle::sliderValueFromPosition(minimum(), maximum(), p - sMin, std::max(1, sMax - sMin), opt.upsideDown);
    } else {
        int len = sr.height(), sMin = gr.y(), sMax = gr.bottom() - len + 1;
        int p = std::clamp(pos.y() - len / 2, sMin, std::max(sMin, sMax));
        return QStyle::sliderValueFromPosition(minimum(), maximum(), p - sMin, std::max(1, sMax - sMin), opt.upsideDown);
    }
}

int ScrubSlider::valToX(int v) const {
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    QRect gr = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
    QRect sr = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);
    int len = sr.width(), sMin = gr.x(), sMax = gr.right() - len + 1;
    int pos = QStyle::sliderPositionFromValue(minimum(), maximum(), std::clamp(v, minimum(), maximum()), std::max(1, sMax - sMin), opt.upsideDown);
    return sMin + pos + len / 2;
}

int ScrubSlider::hitTestMarker(int x) const {
    if (orientation() != Qt::Horizontal || maximum() <= minimum()) return 0;
    int dA = (m_loopStart >= 0) ? std::abs(x - valToX(m_loopStart)) : 999;
    int dB = (m_loopEnd >= 0) ? std::abs(x - valToX(m_loopEnd)) : 999;
    if (dA <= 6 && dA <= dB) return 1;
    if (dB <= 6) return 2;
    return 0;
}

void ScrubSlider::paintEvent(QPaintEvent* e) {
    QSlider::paintEvent(e);
    if (orientation() != Qt::Horizontal || maximum() <= minimum()) return;
    if (m_loopStart < 0 && m_loopEnd < 0) return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    QStyleOptionSlider opt;
    initStyleOption(&opt);
    QRect gr = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, this);
    int cy = gr.center().y();

    int h = 0, s = 0, v = 0, a = 255;
    m_accent.getHsv(&h, &s, &v, &a);
    QColor markerCol = (h >= 0)
        ? QColor::fromHsv((h + 42) % 360, std::max(180, s), std::max(230, v))
        : QColor(255, 210, 90);

    if (m_loopStart >= 0 && m_loopEnd > m_loopStart) {
        int xA = valToX(m_loopStart);
        int xB = valToX(m_loopEnd);
        QColor spanCol = markerCol;
        spanCol.setAlpha(105);
        p.setBrush(spanCol);
        p.drawRoundedRect(xA, cy - 3, std::max(2, xB - xA), 6, 2.0, 2.0);
    }

    auto drawMarker = [&](int ms, bool active) {
        if (ms < 0) return;
        int mx = valToX(ms);
        int halfH = active ? 8 : 6;
        QColor lineCol = active ? markerCol.lighter(125) : markerCol;
        p.setBrush(lineCol);
        p.drawRoundedRect(mx - 1, cy - halfH, 2, halfH * 2, 1.0, 1.0);
        p.drawRect(mx - 2, cy - halfH, 4, 1);
        p.drawRect(mx - 2, cy + halfH - 1, 4, 1);
    };
    drawMarker(m_loopStart, m_dragMarker == 1);
    drawMarker(m_loopEnd, m_dragMarker == 2);
}

void ScrubSlider::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::RightButton && orientation() == Qt::Horizontal && maximum() > minimum()) {
        int v = posToVal(e->pos());
        if (m_loopStart < 0) {
            m_loopStart = v;
            m_loopEnd = -1;
        } else if (m_loopEnd < 0) {
            if (v < m_loopStart) {
                m_loopEnd = m_loopStart;
                m_loopStart = v;
            } else if (v > m_loopStart) {
                m_loopEnd = v;
            } else {
                m_loopEnd = std::min(maximum(), m_loopStart + 100);
            }
        } else {
            m_loopStart = -1;
            m_loopEnd = -1;
        }
        update();
        emit loopMarkersChanged(m_loopStart, m_loopEnd);
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton) {
        int hit = hitTestMarker(int(e->position().x()));
        if (hit != 0) {
            m_dragMarker = hit;
            update();
            e->accept();
            return;
        }
        m_dragging = true;
        int v = posToVal(e->pos());
        setValue(v);
        emit scrubStarted(v);
        e->accept();
        return;
    }
    QSlider::mousePressEvent(e);
}

void ScrubSlider::mouseMoveEvent(QMouseEvent* e) {
    if (m_dragMarker != 0) {
        int v = posToVal(e->pos());
        if (m_dragMarker == 1) {
            int maxA = (m_loopEnd >= 0) ? std::max(minimum(), m_loopEnd - 50) : maximum();
            m_loopStart = std::min(v, maxA);
        } else {
            int minB = (m_loopStart >= 0) ? std::min(maximum(), m_loopStart + 50) : minimum();
            m_loopEnd = std::max(v, minB);
        }
        update();
        emit loopMarkersChanged(m_loopStart, m_loopEnd);
        e->accept();
        return;
    }
    if (m_dragging) {
        int v = posToVal(e->pos());
        setValue(v);
        emit scrubDragging(v);
        e->accept();
        return;
    }
    setCursor(hitTestMarker(int(e->position().x())) != 0 ? Qt::SizeHorCursor : Qt::PointingHandCursor);
    QSlider::mouseMoveEvent(e);
}

void ScrubSlider::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::RightButton) {
        e->accept();
        return;
    }
    if (e->button() == Qt::LeftButton) {
        if (m_dragMarker != 0) {
            m_dragMarker = 0;
            update();
            e->accept();
            return;
        }
        if (m_dragging) {
            m_dragging = false;
            int v = posToVal(e->pos());
            setValue(v);
            emit scrubFinished(v);
            e->accept();
            return;
        }
    }
    QSlider::mouseReleaseEvent(e);
}
// --- CaptionButton ---

CaptionButton::CaptionButton(Kind kind, QWidget* parent)
    : QWidget(parent), m_kind(kind) {
    setFixedSize(46, 30);
    setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
    setAttribute(Qt::WA_TranslucentBackground);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(110);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hoverProgress = v.toDouble();
        update();
    });
}

void CaptionButton::setMaximizedState(bool max) { m_isMaximized = max; update(); }
void CaptionButton::enterEvent(QEnterEvent*) { m_anim->stop(); m_anim->setStartValue(m_hoverProgress); m_anim->setEndValue(1.0); m_anim->start(); }
void CaptionButton::leaveEvent(QEvent*) { m_anim->stop(); m_anim->setStartValue(m_hoverProgress); m_anim->setEndValue(0.0); m_anim->start(); }
void CaptionButton::mousePressEvent(QMouseEvent* e) { if (e->button() == Qt::LeftButton) { m_pressed = true; update(); } }
void CaptionButton::mouseReleaseEvent(QMouseEvent* e) {
    bool inside = rect().contains(e->position().toPoint());
    m_pressed = false;
    update();
    if (e->button() == Qt::LeftButton && inside) emit clicked();
}

void CaptionButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (m_hoverProgress > 0.001) {
        QColor bg = (m_kind == Close)
            ? QColor(232, 17, 35, int(235 * m_hoverProgress))
            : QColor(255, 255, 255, int((m_pressed ? 36 : 20) * m_hoverProgress));
        p.fillRect(rect(), bg);
    }
    int alpha = int(165 + 90 * m_hoverProgress);
    QPen pen(QColor(255, 255, 255, alpha), 1.15);
    pen.setCapStyle(Qt::FlatCap);
    pen.setJoinStyle(Qt::MiterJoin);
    p.setPen(pen);
    QPointF c = rect().center();

    if (m_kind == Minimize) {
        p.drawLine(QPointF(c.x() - 5.0, c.y()), QPointF(c.x() + 5.0, c.y()));
    } else if (m_kind == Maximize) {
        if (!m_isMaximized) {
            p.drawRect(QRectF(c.x() - 4.5, c.y() - 4.5, 9.0, 9.0));
        } else {
            p.drawRect(QRectF(c.x() - 4.5, c.y() - 2.5, 7.0, 7.0));
            p.drawLine(QPointF(c.x() - 2.5, c.y() - 4.5), QPointF(c.x() + 4.5, c.y() - 4.5));
            p.drawLine(QPointF(c.x() + 4.5, c.y() - 4.5), QPointF(c.x() + 4.5, c.y() + 2.5));
        }
    } else if (m_kind == Close) {
        p.drawLine(QPointF(c.x() - 4.5, c.y() - 4.5), QPointF(c.x() + 4.5, c.y() + 4.5));
        p.drawLine(QPointF(c.x() + 4.5, c.y() - 4.5), QPointF(c.x() - 4.5, c.y() + 4.5));
    }
}
// --- HudIconButton ---

HudIconButton::HudIconButton(Mode mode, QWidget* parent)
    : QWidget(parent), m_mode(mode) {
    setFixedSize(30, 30);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_TranslucentBackground);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(110);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_hover = v.toDouble(); update(); });
}

void HudIconButton::setActiveState(bool active) { m_active = active; update(); }
void HudIconButton::enterEvent(QEnterEvent*) { m_anim->stop(); m_anim->setStartValue(m_hover); m_anim->setEndValue(1.0); m_anim->start(); emit hovered(); }
void HudIconButton::leaveEvent(QEvent*) { m_anim->stop(); m_anim->setStartValue(m_hover); m_anim->setEndValue(0.0); m_anim->start(); }
void HudIconButton::mouseReleaseEvent(QMouseEvent* e) { if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) emit clicked(); }

void HudIconButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (m_hover > 0.01) {
        p.setBrush(QColor(255, 255, 255, int(24 * m_hover)));
        p.setPen(Qt::NoPen);
        p.drawEllipse(rect().adjusted(2, 2, -2, -2));
    }
    QColor fg(255, 255, 255, int(205 + 50 * m_hover));
    p.setPen(Qt::NoPen);
    p.setBrush(fg);
    QPointF c = rect().center();

    if (m_mode == PlayPause) {
        if (m_active) {
            p.drawRoundedRect(QRectF(c.x() - 4.5, c.y() - 5.5, 3.0, 11.0), 1.0, 1.0);
            p.drawRoundedRect(QRectF(c.x() + 1.5, c.y() - 5.5, 3.0, 11.0), 1.0, 1.0);
        } else {
            QPainterPath tri;
            tri.moveTo(c.x() - 3.5, c.y() - 5.5);
            tri.lineTo(c.x() + 5.5, c.y());
            tri.lineTo(c.x() - 3.5, c.y() + 5.5);
            tri.closeSubpath();
            p.drawPath(tri);
        }
    } else {
        QPainterPath spk;
        spk.moveTo(c.x() - 6.0, c.y() - 2.5);
        spk.lineTo(c.x() - 3.0, c.y() - 2.5);
        spk.lineTo(c.x() + 0.5, c.y() - 5.5);
        spk.lineTo(c.x() + 0.5, c.y() + 5.5);
        spk.lineTo(c.x() - 3.0, c.y() + 2.5);
        spk.lineTo(c.x() - 6.0, c.y() + 2.5);
        spk.closeSubpath();
        p.drawPath(spk);
        p.setPen(QPen(fg, 1.4, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        if (m_active) {
            p.drawLine(QPointF(c.x() + 3.0, c.y() - 2.5), QPointF(c.x() + 6.5, c.y() + 2.5));
            p.drawLine(QPointF(c.x() + 6.5, c.y() - 2.5), QPointF(c.x() + 3.0, c.y() + 2.5));
        } else {
            p.drawArc(QRectF(c.x() - 1.0, c.y() - 3.5, 5.0, 7.0), -55 * 16, 110 * 16);
            p.drawArc(QRectF(c.x() - 2.5, c.y() - 6.0, 9.5, 12.0), -55 * 16, 110 * 16);
        }
    }
}

// --- SpeedPillButton ---

SpeedPillButton::SpeedPillButton(QWidget* parent)
    : QWidget(parent) {
    setFixedSize(42, 22);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_TranslucentBackground);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(110);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { m_hover = v.toDouble(); update(); });
}

void SpeedPillButton::setSpeed(double rate) { m_rate = rate; update(); }
void SpeedPillButton::setAccentColor(const QColor& c) { m_accent = c; update(); }
void SpeedPillButton::enterEvent(QEnterEvent*) { m_anim->stop(); m_anim->setStartValue(m_hover); m_anim->setEndValue(1.0); m_anim->start(); }
void SpeedPillButton::leaveEvent(QEvent*) { m_anim->stop(); m_anim->setStartValue(m_hover); m_anim->setEndValue(0.0); m_anim->start(); }
void SpeedPillButton::mouseReleaseEvent(QMouseEvent* e) { if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) emit clicked(); }

void SpeedPillButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    bool boosted = (m_rate > 1.01);
    QColor bg = boosted ? QColor(m_accent.red(), m_accent.green(), m_accent.blue(), int(36 + 24 * m_hover))
                        : QColor(255, 255, 255, int(14 + 22 * m_hover));
    QColor border = boosted ? QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 110)
                            : QColor(255, 255, 255, 28);

    p.setBrush(bg);
    p.setPen(QPen(border, 1.0));
    p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 10.0, 10.0);

    QFont f("Segoe UI Variable Text", 8);
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(boosted ? m_accent : QColor(236, 236, 240, 215));
    QString label = (qFuzzyCompare(m_rate, 1.25)) ? "1.25x" : QString("%1x").arg(m_rate, 0, 'f', 1);
    p.drawText(rect(), Qt::AlignCenter, label);
}

// --- SavePromptDialog ---

SavePromptDialog::SavePromptDialog(const QString& fileName, int degrees, const QColor& accent, QWidget* parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setModal(true);
    setFixedSize(330, 134);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QWidget(this);
    card->setObjectName("promptCard");
    card->setStyleSheet(QString(
        "QWidget#promptCard { background-color: rgba(18, 18, 22, 246); border: 1px solid rgba(255, 255, 255, 34); border-radius: 16px; }"
        "QLabel { background: transparent; border: none; color: #f4f4f5; font-family: 'Segoe UI Variable Text', 'Segoe UI', sans-serif; }"
        "QPushButton { border-radius: 8px; padding: 6px 18px; font-family: 'Segoe UI Variable Text', 'Segoe UI', sans-serif; font-size: 12px; font-weight: 600; }"
        "QPushButton#btnYes { background-color: %1; color: #0b0b0d; border: none; }"
        "QPushButton#btnYes:hover { background-color: rgba(%2, %3, %4, 220); }"
        "QPushButton#btnNo { background-color: rgba(255, 255, 255, 18); color: #e4e4e7; border: 1px solid rgba(255, 255, 255, 24); }"
        "QPushButton#btnNo:hover { background-color: rgba(255, 255, 255, 32); }"
    ).arg(accent.name()).arg(accent.red()).arg(accent.green()).arg(accent.blue()));

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 18, 20, 16);
    layout->setSpacing(6);

    auto* title = new QLabel(QString("Save rotation (%1\u00B0)?").arg(degrees), card);
    QFont tf("Segoe UI Variable Text", 10);
    tf.setWeight(QFont::DemiBold);
    title->setFont(tf);

    auto* sub = new QLabel(fileName, card);
    sub->setStyleSheet("color: rgba(236, 236, 240, 155); font-size: 11px;");
    sub->setWordWrap(false);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);
    btnRow->addStretch();

    auto* btnNo = new QPushButton("No", card);
    btnNo->setObjectName("btnNo");
    btnNo->setCursor(Qt::PointingHandCursor);

    auto* btnYes = new QPushButton("Yes", card);
    btnYes->setObjectName("btnYes");
    btnYes->setCursor(Qt::PointingHandCursor);
    btnYes->setDefault(true);

    connect(btnYes, &QPushButton::clicked, this, &QDialog::accept);
    connect(btnNo, &QPushButton::clicked, this, &QDialog::reject);

    btnRow->addWidget(btnNo);
    btnRow->addWidget(btnYes);

    layout->addWidget(title);
    layout->addWidget(sub);
    layout->addStretch();
    layout->addLayout(btnRow);
    outer->addWidget(card);

    if (parent) {
        QPoint center = parent->mapToGlobal(parent->rect().center());
        move(center.x() - width() / 2, center.y() - height() / 2);
    }
}

// --- KeybindsDialog ---

KeybindsDialog::KeybindsDialog(const QColor& accent, QWidget* parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setModal(true);
    setFixedSize(560, 420);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    auto* box = new QWidget(this);
    box->setObjectName("kbCard");
    box->setStyleSheet(QString(
        "QWidget#kbCard { background-color: rgba(18, 18, 22, 246); border: 1px solid rgba(255, 255, 255, 34); border-radius: 16px; }"
        "QLabel { background: transparent; border: none; color: #f4f4f5; font-family: 'Segoe UI Variable Text', 'Segoe UI', sans-serif; }"
        "QPushButton { background-color: %1; color: #0b0b0d; border: none; border-radius: 8px; padding: 6px 20px; font-weight: 600; font-size: 12px; }"
    ).arg(accent.name()));

    auto* vbox = new QVBoxLayout(box);
    vbox->setContentsMargins(22, 18, 22, 16);
    vbox->setSpacing(10);

    auto* hdr = new QLabel("Keyboard Shortcuts", box);
    hdr->setStyleSheet(QString("color: %1; font-size: 14px; font-weight: 700;").arg(accent.name()));
    vbox->addWidget(hdr);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(6);

    const std::vector<std::pair<QString, QString>> items = {
        {"A / D  |  Left / Right", "Previous / Next file"},
        {"W / S  |  Up / Down", "Seek forward / back (hold to scrub)"},
        {"Q / E", "Step 1 frame back / forward"},
        {"Space", "Play / Pause video or GIF"},
        {"[ / ] / \\", "Set / clear A-B loop"},
        {"C / M / L", "Speed (1x-2x) / Mute / Loop"},
        {"1 / 2 / 3 / 4", "All / Images / Animated / Videos"},
        {"X  |  U / P", "Random file  |  Shuffle / Re-shuffle"},
        {"R / H", "Rotate 90° / Mirror horizontal"},
        {"Z  |  LShift / 0", "1:1 zoom  |  Reset fit"},
        {"Tab  |  F / F11", "Toggle titlebar  |  Window modes"},
        {"O  |  ? / F1  |  Esc", "Open  |  Shortcuts  |  Exit / Quit"}
    };

    for (int i = 0; i < int(items.size()); ++i) {
        auto* k = new QLabel(items[i].first, box);
        k->setStyleSheet(QString("color: %1; font-weight: 600; font-size: 11px;").arg(accent.name()));
        auto* v = new QLabel(items[i].second, box);
        v->setStyleSheet("color: rgba(236, 236, 240, 210); font-size: 11px;");
        grid->addWidget(k, i, 0);
        grid->addWidget(v, i, 1);
    }

    vbox->addLayout(grid);
    vbox->addStretch();

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* closeBtn = new QPushButton("Close", box);
    closeBtn->setCursor(Qt::PointingHandCursor);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    btnRow->addWidget(closeBtn);
    vbox->addLayout(btnRow);

    root->addWidget(box);
    if (parent) {
        QPoint c = parent->mapToGlobal(parent->rect().center());
        move(c.x() - width() / 2, c.y() - height() / 2);
    }
}

// --- AboutDialog ---

AboutDialog::AboutDialog(const QColor& accent, QWidget* parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setModal(true);
    setFixedSize(410, 250);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    auto* box = new QWidget(this);
    box->setObjectName("aboutCard");
    box->setStyleSheet(QString(
        "QWidget#aboutCard { background-color: rgba(18, 18, 22, 246); border: 1px solid rgba(255, 255, 255, 34); border-radius: 16px; }"
        "QLabel { background: transparent; border: none; color: #f4f4f5; font-family: 'Segoe UI Variable Text', 'Segoe UI', sans-serif; }"
        "QPushButton { background-color: %1; color: #0b0b0d; border: none; border-radius: 8px; padding: 6px 20px; font-weight: 600; font-size: 12px; }"
    ).arg(accent.name()));

    auto* vbox = new QVBoxLayout(box);
    vbox->setContentsMargins(22, 20, 22, 16);
    vbox->setSpacing(10);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(12);

    auto* iconLbl = new QLabel(box);
    iconLbl->setFixedSize(36, 36);
    iconLbl->setPixmap(QIcon(":/icon.ico").pixmap(36, 36));
    topRow->addWidget(iconLbl);

    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);
    auto* nameLbl = new QLabel("SwiftView  v1.0.1", box);
    nameLbl->setStyleSheet(QString("color: %1; font-size: 15px; font-weight: 700;").arg(accent.name()));
    auto* subLbl = new QLabel("Fast, borderless media viewer for Windows (C++17 & Qt 6)", box);
    subLbl->setStyleSheet("color: rgba(236, 236, 240, 175); font-size: 11px;");
    titleCol->addWidget(nameLbl);
    titleCol->addWidget(subLbl);
    topRow->addLayout(titleCol);
    topRow->addStretch();
    vbox->addLayout(topRow);

    auto* links = new QLabel(QString(
        "GitHub: <a href=\"https://github.com/Crungiz/SwiftView\" style=\"color:%1; text-decoration:none;\">SwiftView</a><br>"
        "App icon: <a href=\"https://www.flaticon.com/free-icons/pixel\" style=\"color:%1; text-decoration:none;\">Magnific - Flaticon</a><br>"
        "Inspired by <a href=\"https://github.com/jurplel/qview\" style=\"color:%1; text-decoration:none;\">Jurplel's qView</a>"
    ).arg(accent.name()), box);
    links->setOpenExternalLinks(true);
    links->setStyleSheet("color: rgba(236, 236, 240, 210); font-size: 11px; line-height: 150%;");
    vbox->addWidget(links);
    vbox->addStretch();

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* closeBtn = new QPushButton("Close", box);
    closeBtn->setCursor(Qt::PointingHandCursor);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    btnRow->addWidget(closeBtn);
    vbox->addLayout(btnRow);

    root->addWidget(box);
    if (parent) {
        QPoint c = parent->mapToGlobal(parent->rect().center());
        move(c.x() - width() / 2, c.y() - height() / 2);
    }
}


// --- PillContainer ---

PillContainer::PillContainer(double radius, QWidget* parent)
    : QWidget(parent), m_radius(radius) {
    setAutoFillBackground(false);
    setAttribute(Qt::WA_NoSystemBackground);
}

void PillContainer::setColors(const QColor& bg, const QColor& border) {
    m_bg = bg;
    m_border = border;
    update();
}

void PillContainer::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(m_bg);
    p.setPen(QPen(m_border, 1.0));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), m_radius, m_radius);
}


