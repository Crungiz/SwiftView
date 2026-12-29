#include "SwiftViewer.h"
#include "ExplorerHelper.h"
#include "MediaLoader.h"
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCollator>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageReader>
#include <QKeyEvent>
#include <QMediaMetaData>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QProcess>
#include <QRandomGenerator>
#include <QScreen>
#include <QTransform>
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>
#include <QBuffer>
#include <QPointer>
#include <QtConcurrent>
#include <atomic>
#include <thread>
#include <vector>
#include <algorithm>
#include <climits>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>
#include <shlwapi.h>
#endif

static constexpr qsizetype MAX_CACHE_BYTES = 1024LL * 1024 * 1024;
static constexpr qsizetype MAX_ANIM_CACHE_BYTES = 384LL * 1024 * 1024;

SwiftViewer::SwiftViewer(const QString& initialPath, const QImage& predecodedFirst)
    : m_settings("SwiftView", "SwiftViewApp"), m_imageCache(MAX_CACHE_BYTES), m_animCache(MAX_ANIM_CACHE_BYTES) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAcceptDrops(true);
    setMouseTracking(true);
    setMinimumSize(460, 300);
    setStyleSheet("SwiftViewer { background-color: #0b0b0d; } QWidget { color: #f4f4f5; font-family: 'Segoe UI Variable Text', 'Segoe UI', 'Inter', sans-serif; }");

    loadPreferences();

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(0, m_titlebarVisible ? 30 : 0, 0, 0);
    m_rootLayout->setSpacing(0);

    m_viewport = new MediaViewport(this);
    applyBackgroundTheme();
    m_rootLayout->addWidget(m_viewport);



    setupChrome();
    applyAccentTheme();
    setupConnections();
    m_flipThrottle.start();

    QByteArray savedGeom = m_settings.value("lockedWindowGeometry").toByteArray();
    if (!m_smoothResizeWindow && !savedGeom.isEmpty() && restoreGeometry(savedGeom) && width() >= 460 && height() >= 300) {
        if (!QGuiApplication::screenAt(frameGeometry().center())) {
            resize(960, 600);
            centerOnScreen();
        }
    } else {
        resize(960, 600);
        centerOnScreen();
    }

    if (!initialPath.isEmpty() && QFileInfo::exists(initialPath)) {
        if (!predecodedFirst.isNull()) {
            QString absFirst = QFileInfo(initialPath).absoluteFilePath();
            QPixmap pm = QPixmap::fromImage(predecodedFirst);
            m_imageCache.insert(absFirst, new QPixmap(pm), std::max<qsizetype>(1, qsizetype(pm.width()) * pm.height() * 4));
        }
        loadFile(initialPath, true);
    }

    if (m_titlebarVisible) {
        m_topAlpha = 1.0;
        updateTopBarStyle();
        m_topBar->show();
    } else {
        m_topAlpha = 0.0;
        m_topBar->hide();
    }
}
void SwiftViewer::loadPreferences() {
    m_titlebarVisible = m_settings.value("titlebarVisible", true).toBool();
    m_smoothResizeWindow = m_settings.value("smoothResizeWindow", false).toBool();
    m_loopVideo = m_settings.value("loopVideo", true).toBool();
    m_autoNextVideo = m_settings.value("autoNextVideo", false).toBool();
    if (m_autoNextVideo) m_loopVideo = false;
    m_slideshowEnabled = m_settings.value("slideshowEnabled", false).toBool();
    m_slideshowMs = m_settings.value("slideshowMs", 10000).toInt();
    m_slideshowDir = m_settings.value("slideshowDir", 1).toInt();
    m_shuffleEnabled = m_settings.value("shuffleEnabled", false).toBool();
    m_alwaysOnTop = m_settings.value("alwaysOnTop", false).toBool();
    m_autoHideCursor = m_settings.value("autoHideCursor", false).toBool();
    m_volume = m_settings.value("volume", 0.85).toFloat();
    m_seekStepMs = m_settings.value("seekStepMs", 1000).toInt();
    m_hudTimeoutMs = m_settings.value("hudTimeoutMs", 1500).toInt();
    m_bgTheme = m_settings.value("bgTheme", "obsidian").toString();
    m_accentTheme = m_settings.value("accentTheme", "white").toString();
    m_mediaFilter = m_settings.value("mediaFilter", "all").toString();
    if (m_alwaysOnTop) setWindowFlag(Qt::WindowStaysOnTopHint, true);
}

QColor SwiftViewer::accentColor() const {
    if (m_accentTheme == "gray")   return QColor(212, 212, 216);
    if (m_accentTheme == "pink")   return QColor(255, 126, 182);
    if (m_accentTheme == "violet") return QColor(167, 139, 250);
    if (m_accentTheme == "purple") return QColor(192, 132, 252);
    if (m_accentTheme == "cyan")   return QColor(56, 189, 248);
    return QColor(255, 255, 255);
}

void SwiftViewer::applyBackgroundTheme() {
    QColor c(11, 11, 13);
    if (m_bgTheme == "pureblack") c = QColor(0, 0, 0);
    else if (m_bgTheme == "slate") c = QColor(22, 23, 28);
    m_viewport->setCanvasColor(c);
}

void SwiftViewer::updateTopBarStyle() {
    int bgA = int(225 * m_topAlpha);
    int borderA = int(14 * m_topAlpha);
    int textA = int(235 * m_topAlpha);
    QString borderCss = (borderA > 2) ? QString("1px solid rgba(255, 255, 255, %1)").arg(borderA) : QString("none");
    m_topBar->setStyleSheet(QString("QWidget { background-color: rgba(14, 14, 17, %1); border-bottom: %2; }").arg(bgA).arg(borderCss));
    m_titleLabel->setStyleSheet(QString("background: transparent; border: none; color: rgba(236, 236, 240, %1);").arg(textA));
}

void SwiftViewer::updateHudStyle() {
    int bgA = int(234 * m_hudAlpha);
    int borderA = int(28 * m_hudAlpha);
    int textA = int(235 * m_hudAlpha);
    int trackA = int(42 * m_hudAlpha);
    QColor ac = accentColor();
    QString acRgba = QString("rgba(%1, %2, %3, %4)").arg(ac.red()).arg(ac.green()).arg(ac.blue()).arg(int(255 * m_hudAlpha));

    m_videoHud->setColors(QColor(18, 18, 22, bgA), QColor(255, 255, 255, borderA));
    m_videoHud->setStyleSheet(QString(
        "QSlider::groove:horizontal { height: 6px; background: rgba(255, 255, 255, %1); border: none; border-radius: 3px; }"
        "QSlider::sub-page:horizontal { background: %2; border: none; border-radius: 3px; }"
        "QSlider::add-page:horizontal { background: rgba(255, 255, 255, %1); border: none; border-radius: 3px; }"
        "QSlider::handle:horizontal { width: 12px; height: 12px; margin: -3px 0; background: %2; border: none; border-radius: 6px; }"
    ).arg(trackA).arg(acRgba));

    m_timeLabel->setStyleSheet(QString("background: transparent; border: none; color: rgba(236, 236, 240, %1);").arg(textA));
}

void SwiftViewer::applyAccentTheme() {
    QColor ac = accentColor();
    m_speedBtn->setAccentColor(ac);
    m_volPopup->setColors(QColor(18, 18, 22, 242), QColor(255, 255, 255, 28));
    m_volPopup->setStyleSheet(QString(
        "QSlider::groove:vertical { width: 6px; background: rgba(255, 255, 255, 42); border: none; border-radius: 3px; }"
        "QSlider::sub-page:vertical { background: rgba(255, 255, 255, 42); border: none; border-radius: 3px; }"
        "QSlider::add-page:vertical { background: %1; border: none; border-radius: 3px; }"
        "QSlider::handle:vertical { width: 12px; height: 12px; margin: 0 -3px; background: %1; border: none; border-radius: 6px; }"
    ).arg(ac.name()));
    updateHudStyle();
    updateVolPctLabel();
}
void SwiftViewer::setupChrome() {
    m_topBar = new QWidget(this);
    m_topBar->setFixedHeight(30);
    m_topBar->setMouseTracking(true);

    m_topFadeAnim = new QVariantAnimation(this);
    m_topFadeAnim->setDuration(150);
    m_topFadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_topFadeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_topAlpha = v.toDouble();
        if (m_topAlpha <= 0.05 && (!m_titlebarVisible || isFullScreen())) {
            m_topBar->hide();
            return;
        }
        updateTopBarStyle();
    });

    auto* topLayout = new QHBoxLayout(m_topBar);
    topLayout->setContentsMargins(10, 0, 0, 0);
    topLayout->setSpacing(0);

    auto* appIconLabel = new QLabel(m_topBar);
    appIconLabel->setFixedSize(15, 15);
    appIconLabel->setPixmap(QIcon(":/icon.ico").pixmap(15, 15));
    appIconLabel->setStyleSheet("background: transparent; border: none;");
    appIconLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    topLayout->addWidget(appIconLabel);
    topLayout->addSpacing(9);

    QFont sleekUiFont("Segoe UI Variable Text", 9);
    sleekUiFont.setWeight(QFont::Medium);
    sleekUiFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.3);

    m_titleLabel = new QLabel("", m_topBar);
    m_titleLabel->setFont(sleekUiFont);
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    topLayout->addWidget(m_titleLabel);
    topLayout->addStretch();

    m_btnMin = new CaptionButton(CaptionButton::Minimize, m_topBar);
    m_btnMax = new CaptionButton(CaptionButton::Maximize, m_topBar);
    m_btnClose = new CaptionButton(CaptionButton::Close, m_topBar);
    topLayout->addWidget(m_btnMin);
    topLayout->addWidget(m_btnMax);
    topLayout->addWidget(m_btnClose);

    QFont hudTimeFont("Segoe UI Variable Text", 9);
    hudTimeFont.setWeight(QFont::Medium);
    hudTimeFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.3);

    m_videoHud = new PillContainer(21.0, this);
    m_videoHud->setFixedHeight(42);
    m_videoHud->setMouseTracking(true);

    m_hudFadeAnim = new QVariantAnimation(this);
    m_hudFadeAnim->setDuration(160);
    m_hudFadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_hudFadeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hudAlpha = v.toDouble();
        if (m_hudAlpha <= 0.05) {
            m_videoHud->hide();
            m_volPopup->hide();
            return;
        }
        updateHudStyle();
    });

    auto* hudLayout = new QHBoxLayout(m_videoHud);
    hudLayout->setContentsMargins(10, 0, 12, 0);
    hudLayout->setSpacing(9);

    m_playBtn = new HudIconButton(HudIconButton::PlayPause, m_videoHud);
    m_seekSlider = new ScrubSlider(Qt::Horizontal, m_videoHud);
    m_timeLabel = new QLabel("0:00 / 0:00", m_videoHud);
    m_timeLabel->setFont(hudTimeFont);
    m_speedBtn = new SpeedPillButton(m_videoHud);
    m_muteBtn = new HudIconButton(HudIconButton::MuteToggle, m_videoHud);

    hudLayout->addWidget(m_playBtn);
    hudLayout->addWidget(m_seekSlider, 1);
    hudLayout->addWidget(m_timeLabel);
    hudLayout->addWidget(m_speedBtn);
    hudLayout->addWidget(m_muteBtn);
    m_videoHud->hide();
    m_volPopup = new PillContainer(18.0, this);
    m_volPopup->setFixedSize(44, 134);
    m_volPopup->setMouseTracking(true);

    auto* volLayout = new QVBoxLayout(m_volPopup);
    volLayout->setContentsMargins(2, 8, 2, 10);
    volLayout->setSpacing(5);
    volLayout->setAlignment(Qt::AlignCenter);

    QFont volPctFont("Segoe UI Variable Text", 8);
    volPctFont.setWeight(QFont::Medium);
    volPctFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.3);

    m_volPctLabel = new QLabel(QString("%1%").arg(int(std::round(m_volume * 100))), m_volPopup);
    m_volPctLabel->setFont(volPctFont);
    m_volPctLabel->setAlignment(Qt::AlignCenter);

    m_volSlider = new ScrubSlider(Qt::Vertical, m_volPopup);
    m_volSlider->setRange(0, 100);
    m_volSlider->setValue(int(std::round(m_volume * 100)));
    volLayout->addWidget(m_volPctLabel);
    volLayout->addWidget(m_volSlider, 1, Qt::AlignHCenter);
    m_volPopup->hide();

    m_volHideTimer = new QTimer(this);
    m_volHideTimer->setSingleShot(true);
    m_volHideTimer->setInterval(650);
    connect(m_volHideTimer, &QTimer::timeout, this, [this]() {
        if (!m_volPopup->underMouse() && !m_muteBtn->underMouse()) m_volPopup->hide();
    });

    m_slideshowTimer = new QTimer(this);
    m_slideshowTimer->setInterval(m_slideshowMs);
    connect(m_slideshowTimer, &QTimer::timeout, this, [this]() {
        if (!m_isVideo && m_slideshowEnabled && !m_playlist.isEmpty()) stepFile(m_slideshowDir >= 0 ? 1 : -1);
    });

    m_keyHoldTimer = new QTimer(this);
    m_keyHoldTimer->setSingleShot(true);
    m_keyHoldTimer->setInterval(160);
    connect(m_keyHoldTimer, &QTimer::timeout, this, [this]() {
        if (m_isVideo && m_keyScrubDir != 0) beginLiveScrub(m_seekSlider->value());
    });

    m_scrubPumpTimer = new QTimer(this);
    m_scrubPumpTimer->setInterval(42);
    connect(m_scrubPumpTimer, &QTimer::timeout, this, &SwiftViewer::pumpLiveScrub);

    m_resizeAnim = new QPropertyAnimation(this, "geometry", this);
    m_resizeAnim->setDuration(180);
    m_resizeAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(m_hudTimeoutMs);
    connect(m_hideTimer, &QTimer::timeout, this, &SwiftViewer::fadeOutChrome);

    m_cursorIdleTimer = new QTimer(this);
    m_cursorIdleTimer->setSingleShot(true);
    m_cursorIdleTimer->setInterval(1500);
    connect(m_cursorIdleTimer, &QTimer::timeout, this, [this]() {
        if (m_autoHideCursor && !QApplication::activePopupWidget() && !m_topBar->underMouse() && !m_videoHud->underMouse() && !m_volPopup->underMouse()) {
            setCursor(Qt::BlankCursor);
        }
    });

    m_preloadDebounceTimer = new QTimer(this);
    m_preloadDebounceTimer->setSingleShot(true);
    m_preloadDebounceTimer->setInterval(0);
    connect(m_preloadDebounceTimer, &QTimer::timeout, this, &SwiftViewer::preloadNeighbors);

    m_geomSaveTimer = new QTimer(this);
    m_geomSaveTimer->setSingleShot(true);
    m_geomSaveTimer->setInterval(300);
    connect(m_geomSaveTimer, &QTimer::timeout, this, [this]() {
        if (!m_smoothResizeWindow && !isMaximized() && !isFullScreen() && isVisible()) {
            m_settings.setValue("lockedWindowGeometry", saveGeometry());
        }
    });
}
void SwiftViewer::scheduleSaveGeometry() {
    if (!m_smoothResizeWindow && !isMaximized() && !isFullScreen() && isVisible()) {
        m_geomSaveTimer->start();
    }
}

void SwiftViewer::updateVolPctLabel() {
    QColor ac = accentColor();
    if (!m_audio || m_audio->isMuted() || int(std::round(m_volume * 100)) == 0) {
        m_volPctLabel->setText("MUTE");
        m_volPctLabel->setStyleSheet("background: transparent; border: none; color: rgba(236, 236, 240, 165);");
    } else {
        m_volPctLabel->setText(QString("%1%").arg(int(std::round(m_volume * 100))));
        m_volPctLabel->setStyleSheet(QString("background: transparent; border: none; color: %1;").arg(ac.name()));
    }
}

void SwiftViewer::adjustVolumeBy(int deltaPct) {
    if (!m_isVideo) return;
    int curPct = int(std::round(m_volume * 100));
    int nextPct = std::clamp(curPct + deltaPct, 0, 100);
    m_volSlider->setValue(nextPct);
    revealChrome(true);
    positionVolPopup();
    m_volPopup->show();
    m_volPopup->raise();
    m_volHideTimer->start();
}

void SwiftViewer::beginLiveScrub(int initialTarget) {
    if (!m_isVideo) return;
    if (!m_seeking) {
        m_seeking = true;
        m_wasPlayingBeforeScrub = (m_player->playbackState() == QMediaPlayer::PlayingState);
        m_wasMutedBeforeScrub = m_audio->isMuted();
        if (m_wasPlayingBeforeScrub) {
            m_audio->setMuted(true);
        }
    }
    m_scrubTargetPos = initialTarget;
    m_lastSeekSent = initialTarget;
    m_player->setPosition(initialTarget);
    updateTimeLabel(initialTarget, m_player->duration());
    if (!m_scrubPumpTimer->isActive()) m_scrubPumpTimer->start();
}

void SwiftViewer::pumpLiveScrub() {
    if (!m_isVideo || !m_seeking) return;
    if (m_keyScrubDir != 0) {
        qint64 dur = m_player->duration();
        qint64 base = (m_scrubTargetPos >= 0) ? m_scrubTargetPos : m_player->position();
        qint64 step = std::max<qint64>(120, m_seekStepMs / 4);
        m_scrubTargetPos = (dur > 0) ? std::clamp(base + m_keyScrubDir * step, qint64(0), dur) : std::max<qint64>(0, base + m_keyScrubDir * step);
        m_seekSlider->blockSignals(true);
        m_seekSlider->setValue(static_cast<int>(std::min<qint64>(m_scrubTargetPos, INT_MAX)));
        m_seekSlider->blockSignals(false);
        updateTimeLabel(m_scrubTargetPos, dur);
    } else {
        m_scrubTargetPos = m_seekSlider->value();
    }
    if (m_scrubTargetPos >= 0 && m_scrubTargetPos != m_lastSeekSent) {
        m_lastSeekSent = m_scrubTargetPos;
        m_player->setPosition(m_scrubTargetPos);
    }
}

void SwiftViewer::endLiveScrub() {
    if (!m_seeking) return;
    m_scrubPumpTimer->stop();
    m_keyScrubDir = 0;
    qint64 finalPos = (m_scrubTargetPos >= 0) ? m_scrubTargetPos : m_seekSlider->value();
    m_seeking = false;
    m_scrubTargetPos = -1;
    m_lastSeekSent = -1;

    m_player->setPosition(finalPos);
    m_seekSlider->blockSignals(true);
    m_seekSlider->setValue(static_cast<int>(std::min<qint64>(finalPos, INT_MAX)));
    m_seekSlider->blockSignals(false);
    updateTimeLabel(finalPos, m_player->duration());

    if (m_wasPlayingBeforeScrub) {
        m_audio->setMuted(m_wasMutedBeforeScrub);
    }
}
void SwiftViewer::ensureMediaPlayer() {
    if (m_player) return;
    m_player = new QMediaPlayer(this);
    m_audio = new QAudioOutput(this);
    if (m_audio) m_audio->setVolume(m_volume);
    m_player->setAudioOutput(m_audio);
    m_player->setVideoOutput(m_viewport->videoItem());
    if (m_player) m_player->setLoops(m_loopVideo ? QMediaPlayer::Infinite : 1);

    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 dur) {
        m_seekSlider->setRange(0, static_cast<int>(std::min<qint64>(dur, INT_MAX)));
        updateTimeLabel(m_player->position(), dur);
    });
    connect(m_player, &QMediaPlayer::metaDataChanged, this, [this]() {
        if (!m_isVideo) return;
        QSize res = m_player->metaData().value(QMediaMetaData::Resolution).toSize();
        if (res.width() >= 16 && res.height() >= 16) m_viewport->applyVideoResolution(res);
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus st) {
        if (!m_isVideo) return;
        if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) {
            QSizeF nat = m_viewport->videoItem()->nativeSize();
            if (nat.width() >= 16 && nat.height() >= 16) m_viewport->applyVideoResolution(nat);
            else { QSize res = m_player->metaData().value(QMediaMetaData::Resolution).toSize(); if (res.width() >= 16 && res.height() >= 16) m_viewport->applyVideoResolution(res); }
            if (m_globalVideoPaused && st == QMediaPlayer::BufferedMedia && m_player->playbackState() == QMediaPlayer::PlayingState) {
                m_player->pause();
            }
        } else if (st == QMediaPlayer::EndOfMedia && !m_seeking) {
            if (m_autoNextVideo && !m_loopVideo) stepFile(1);
        }
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (!m_seeking) {
            if (m_loopStartMs >= 0 && m_loopEndMs > m_loopStartMs && pos >= m_loopEndMs) {
                m_player->setPosition(m_loopStartMs);
                return;
            }
            m_seekSlider->blockSignals(true);
            m_seekSlider->setValue(static_cast<int>(std::min<qint64>(pos, INT_MAX)));
            m_seekSlider->blockSignals(false);
            updateTimeLabel(pos, m_player->duration());
        }
    });
        connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) { m_playBtn->setActiveState(s == QMediaPlayer::PlayingState); });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& err) {
        if (!m_isVideo || m_currentFile.isEmpty()) return;
        m_titleLabel->setText(QFileInfo(m_currentFile).fileName() + "  (Playback error: " + err + ")");
    });
}


void SwiftViewer::setupConnections() {
    connect(m_btnMin, &CaptionButton::clicked, this, &QWidget::showMinimized);
    connect(m_btnMax, &CaptionButton::clicked, this, &SwiftViewer::toggleMaximize);
    connect(m_btnClose, &CaptionButton::clicked, this, &QWidget::close);

    connect(m_playBtn, &HudIconButton::clicked, this, &SwiftViewer::togglePlay);
    connect(m_speedBtn, &SpeedPillButton::clicked, this, &SwiftViewer::cyclePlaybackSpeed);
    connect(m_muteBtn, &HudIconButton::clicked, this, [this]() {
        if (!m_audio) return;
        bool muted = !m_audio->isMuted();
        m_audio->setMuted(muted);
        m_muteBtn->setActiveState(muted);
        updateVolPctLabel();
    });
    connect(m_muteBtn, &HudIconButton::hovered, this, [this]() {
        updateVolPctLabel();
        positionVolPopup();
        m_volPopup->show();
        m_volPopup->raise();
        m_volHideTimer->start();
    });

    auto onVolChange = [this](int val) {
        m_volume = val / 100.0f;
        if (m_audio) m_audio->setVolume(m_volume);
        m_settings.setValue("volume", m_volume);
        if (val > 0 && m_audio && m_audio->isMuted()) {
            m_audio->setMuted(false);
            m_muteBtn->setActiveState(false);
        }
        updateVolPctLabel();
        m_hideTimer->start();
    };
    connect(m_volSlider, &QSlider::valueChanged, this, onVolChange);
    connect(m_volSlider, &ScrubSlider::scrubDragging, this, onVolChange);



    connect(m_seekSlider, &ScrubSlider::loopMarkersChanged, this, [this](int startMs, int endMs) {
        m_loopStartMs = startMs;
        m_loopEndMs = endMs;
        if (m_player && m_loopStartMs >= 0 && m_loopEndMs > m_loopStartMs && m_player->position() >= m_loopEndMs) {
            m_player->setPosition(m_loopStartMs);
        }
    });
    connect(m_seekSlider, &ScrubSlider::scrubStarted, this, [this](int val) { beginLiveScrub(val); });
    connect(m_seekSlider, &ScrubSlider::scrubDragging, this, [this](int val) {
        m_scrubTargetPos = val;
        updateTimeLabel(val, m_player->duration());
    });
    connect(m_seekSlider, &ScrubSlider::scrubFinished, this, [this](int val) {
        m_scrubTargetPos = val;
        endLiveScrub();
    });

    connect(m_viewport, &MediaViewport::videoNativeSizeReady, this, [this](const QSize& sz) {
        if (m_smoothResizeWindow && !isMaximized() && !isFullScreen()) snapWindowToMedia(sz, !m_pendingFirstResize);
        m_pendingFirstResize = false;
    });
    connect(m_viewport, &MediaViewport::viewportMouseMoved, this, [this](const QPoint& pos) {
        unsetCursor();
        if (m_autoHideCursor) m_cursorIdleTimer->start();
        revealChrome((pos.y() >= height() - 105) || m_seeking || m_volPopup->isVisible());
        if (m_volPopup->isVisible() && !m_volPopup->underMouse() && !m_muteBtn->underMouse()) m_volHideTimer->start();
    });
    connect(m_viewport, &MediaViewport::viewportDoubleClicked, this, [this]() {
        if (m_isVideo) toggleFullscreen();
        else m_viewport->toggleDoubleClickZoom();
    });
    connect(m_viewport, &MediaViewport::viewportRightClicked, this, &SwiftViewer::showContextMenu);
    connect(m_viewport, &MediaViewport::viewportLeftClicked, this, [this](const QPointF& pos) {
        if (!m_titlebarVisible && pos.x() >= width() - 46 && pos.y() <= 30) { close(); return; }
        if (pos.x() < width() * 0.14 && pos.y() > 30) stepFile(-1);
        else if (pos.x() > width() * 0.86 && pos.y() > 30) stepFile(1);
        else if (m_isVideo) togglePlay();
        else if (m_viewport->isMovieActive()) m_viewport->toggleMoviePause();
        else revealChrome(false);
    });
}
bool SwiftViewer::matchesFilter(const QString& path) const {
    QString ext = QFileInfo(path).suffix().toLower();
    if (m_mediaFilter == "images") {
        return MediaLoader::IMAGE_SET.contains(ext) && !MediaLoader::isAnimatedFile(path);
    }
    if (m_mediaFilter == "animated") {
        return MediaLoader::isAnimatedFile(path);
    }
    if (m_mediaFilter == "videos") {
        return MediaLoader::VIDEO_SET.contains(ext);
    }
    return MediaLoader::IMAGE_SET.contains(ext) || MediaLoader::ANIM_SET.contains(ext) || MediaLoader::VIDEO_SET.contains(ext);
}

void SwiftViewer::setMediaFilter(const QString& id) {
    if (m_mediaFilter == id) return;
    m_mediaFilter = id;
    m_settings.setValue("mediaFilter", id);
    rebuildFilteredPlaylist();
}

void SwiftViewer::syncViewportTopMargin() {
    if (!m_rootLayout) return;
    int topPad = m_titlebarVisible ? 30 : 0;
    if (m_rootLayout->contentsMargins().top() != topPad) m_rootLayout->setContentsMargins(0, topPad, 0, 0);
}

void SwiftViewer::rebuildFilteredPlaylist() {
    const QStringList all = m_allFiles; const QString flt = m_mediaFilter, cur = m_currentFile; const bool shuf = m_shuffleEnabled; const quint64 gen = ++m_filterGeneration;
    if (flt == "all" || flt == "videos") {
        m_playlist.clear(); m_playlist.reserve(all.size());
        for (const QString& p : all) { QString ext = QFileInfo(p).suffix().toLower(); if (flt == "videos" ? MediaLoader::VIDEO_SET.contains(ext) : (MediaLoader::IMAGE_SET.contains(ext) || MediaLoader::ANIM_SET.contains(ext) || MediaLoader::VIDEO_SET.contains(ext))) m_playlist.append(p); }
        if (shuf && m_playlist.size() > 1) { auto* rng = QRandomGenerator::global(); for (int i = m_playlist.size()-1; i > 0; --i) m_playlist.swapItemsAt(i, rng->bounded(i+1)); int pos = m_playlist.indexOf(cur); if (pos > 0) m_playlist.swapItemsAt(0, pos); }
        m_currentIndex = m_playlist.indexOf(cur); preloadNeighbors(); return;
    }
    int n = all.size(), anchor = int(std::max<qsizetype>(0, all.indexOf(cur)));
    QSet<int> qIdx; for (int d = -35; d <= 35; ++d) if (n > 0) qIdx.insert((anchor + d + n) % n);
    m_playlist.clear();
    for (int i = 0; i < n; ++i) {
        QString ext = QFileInfo(all[i]).suffix().toLower();
        if (flt == "animated" ? (MediaLoader::ANIM_SET.contains(ext) || (ext == "webp" && qIdx.contains(i) && MediaLoader::isAnimatedFile(all[i]))) : (MediaLoader::IMAGE_SET.contains(ext) && (ext != "webp" || !qIdx.contains(i) || !MediaLoader::isAnimatedFile(all[i])))) m_playlist.append(all[i]);
    }
    m_currentIndex = m_playlist.indexOf(cur); preloadNeighbors();
    QPointer<SwiftViewer> self(this);
    std::thread([self, all, flt, cur, shuf, gen, anchor]() {
#ifdef Q_OS_WIN
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
        int total = all.size(); if (total == 0) return;
        std::vector<int> order; order.reserve(total); order.push_back(anchor);
        for (int s = 1; s < total; ++s) { int f = (anchor+s)%total, b = (anchor-s+total)%total; order.push_back(f); if (b != f) order.push_back(b); }
        std::atomic<int> cursor{0}; std::vector<uint8_t> matched(total, 0); std::vector<std::thread> pool;
        for (int t = 0; t < 4; ++t) pool.emplace_back([&]() {
#ifdef Q_OS_WIN
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
            for (int k = cursor.fetch_add(1, std::memory_order_relaxed); k < total && self; k = cursor.fetch_add(1, std::memory_order_relaxed)) {
                int idx = order[k]; QString ext = QFileInfo(all[idx]).suffix().toLower();
                matched[idx] = (flt == "images" ? (MediaLoader::IMAGE_SET.contains(ext) && !MediaLoader::isAnimatedFile(all[idx])) : MediaLoader::isAnimatedFile(all[idx])) ? 1 : 0;
            }
        });
        for (auto& th : pool) th.join();
        if (!self) return;
        QStringList out; out.reserve(total); for (int i = 0; i < total; ++i) if (matched[i]) out.append(all[i]);
        if (shuf && out.size() > 1) { auto* rng = QRandomGenerator::global(); for (int i = out.size()-1; i > 0; --i) out.swapItemsAt(i, rng->bounded(i+1)); int pos = out.indexOf(cur); if (pos > 0) out.swapItemsAt(0, pos); }
        MediaLoader::saveAnimCache();
        if (self) QMetaObject::invokeMethod(self, [self, out, gen]() { if (self && self->m_filterGeneration == gen) { self->m_playlist = out; self->m_currentIndex = self->m_playlist.indexOf(self->m_currentFile); self->preloadNeighbors(); } }, Qt::QueuedConnection);
    }).detach();
}
void SwiftViewer::scanFolderAsync(const QString& folderPath, const QString& targetFile) {
    if (!m_allFiles.isEmpty() && (m_usingExplorerView || folderPath == m_cachedFolder)) {
        if (m_playlist.isEmpty()) rebuildFilteredPlaylist();
        else m_currentIndex = m_playlist.indexOf(m_currentFile);
        return;
    }

    m_cachedFolder = folderPath;
    m_usingExplorerView = false;
    ++m_folderGeneration;
    m_imageCache.clear();
    m_inflight.clear();
    quint64 gen = m_folderGeneration;

    auto* watcher = new QFutureWatcher<std::pair<bool, QStringList>>(this);
    connect(watcher, &QFutureWatcher<std::pair<bool, QStringList>>::finished, this, [this, watcher, folderPath, gen]() {
        if (m_folderGeneration == gen && m_cachedFolder == folderPath) {
            auto res = watcher->result();
            m_usingExplorerView = res.first;
            m_allFiles = res.second;
            rebuildFilteredPlaylist();
        }
        watcher->deleteLater();
    });

    watcher->setFuture(QtConcurrent::run([folderPath, targetFile]() -> std::pair<bool, QStringList> {
        QStringList explorerItems = ExplorerHelper::getActiveExplorerMediaList(targetFile);
        if (!explorerItems.isEmpty()) {
            return {true, explorerItems};
        }
        QDir dir(folderPath);
        QStringList filters;
        for (const auto& ext : MediaLoader::IMAGE_SET) filters << "*." + ext;
        for (const auto& ext : MediaLoader::ANIM_SET)  filters << "*." + ext;
        for (const auto& ext : MediaLoader::VIDEO_SET) filters << "*." + ext;
        QStringList files = dir.entryList(filters, QDir::Files, QDir::Name | QDir::IgnoreCase);
        for (int i = 0; i < files.size(); ++i) files[i] = dir.absoluteFilePath(files[i]);
        return {false, files};
    }));
}

void SwiftViewer::preloadNeighbors() {
    if (m_playlist.size() < 2) return;
    int anchorIdx = m_currentIndex;
    if (anchorIdx < 0 && !m_allFiles.isEmpty()) { int a = m_allFiles.indexOf(m_currentFile); if (a >= 0) for (int s = 1; s <= m_allFiles.size(); ++s) { int p = m_playlist.indexOf(m_allFiles[(a+s)%m_allFiles.size()]); if (p >= 0) { anchorIdx = p; break; } } }
    if (anchorIdx < 0) return;
    QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
    QSize bounds = scr->availableGeometry().size() * scr->devicePixelRatio(); quint64 gen = m_folderGeneration; int d = m_lastStepDir;
    for (int off : {d, d*2, d*3, d*4, d*5, d*6, d*7, d*8, -d, -d*2}) {
        QString p = m_playlist[(anchorIdx + off + m_playlist.size()) % m_playlist.size()];
        if (p == m_currentFile || m_inflight.contains(p)) continue;
        if (MediaLoader::isAnimatedFile(p)) {
            if (m_animCache.contains(p) || std::abs(off) > 6) continue;
            m_inflight.insert(p);
            auto* w = new QFutureWatcher<std::pair<QByteArray, QImage>>(this);
            connect(w, &QFutureWatcher<std::pair<QByteArray, QImage>>::finished, this, [this, w, p, gen]() {
                if (m_folderGeneration == gen) { m_inflight.remove(p); auto r = w->result(); if (!r.first.isEmpty()) { auto* e = new AnimPreload{r.first, r.second.isNull() ? QPixmap() : QPixmap::fromImage(r.second)}; m_animCache.insert(p, e, std::max<qsizetype>(1, r.first.size() + qsizetype(e->f0.width())*e->f0.height()*4)); } }
                w->deleteLater();
            });
            w->setFuture(QtConcurrent::run([p]() -> std::pair<QByteArray, QImage> {
                QFile f(p); if (!f.open(QIODevice::ReadOnly) || f.size() <= 0 || f.size() > 64*1024*1024) return {};
                QByteArray b = f.readAll(); QBuffer buf(&b); buf.open(QIODevice::ReadOnly); QImageReader r(&buf);
                if (r.size().width() > 2560 || r.size().height() > 2560) r.setScaledSize(r.size().scaled(2560, 2560, Qt::KeepAspectRatio));
                QImage f0 = r.read(); if (!f0.isNull() && f0.format() != QImage::Format_ARGB32_Premultiplied) f0 = f0.convertToFormat(QImage::Format_ARGB32_Premultiplied);
                return {b, f0};
            }));
        } else if (MediaLoader::IMAGE_SET.contains(QFileInfo(p).suffix().toLower()) && !m_imageCache.contains(p)) {
            m_inflight.insert(p);
            auto* w = new QFutureWatcher<QImage>(this);
            connect(w, &QFutureWatcher<QImage>::finished, this, [this, w, p, gen]() {
                if (m_folderGeneration == gen) { m_inflight.remove(p); QImage img = w->result(); if (!img.isNull()) { QPixmap pm = QPixmap::fromImage(img); m_imageCache.insert(p, new QPixmap(pm), std::max<qsizetype>(1, qsizetype(pm.width())*pm.height()*4)); } }
                w->deleteLater();
            });
            w->setFuture(QtConcurrent::run(MediaLoader::decodeImageFast, p, bounds));
        }
    }
}

bool SwiftViewer::confirmSaveRotationIfNeeded() {
    if (m_isVideo || m_currentFile.isEmpty()) return true;
    int rot = m_viewport->rotationDegrees();
    if (rot == 0 || MediaLoader::isAnimatedFile(m_currentFile)) return true;
    SavePromptDialog dlg(QFileInfo(m_currentFile).fileName(), rot, accentColor(), this);
    if (dlg.exec() == QDialog::Accepted) {
        QImageReader r(m_currentFile); r.setAutoTransform(true); QImage fullImg = r.read();
        if (!fullImg.isNull()) { QTransform tr; tr.rotate(rot); fullImg.transformed(tr, Qt::SmoothTransformation).save(m_currentFile); m_imageCache.remove(m_currentFile); }
    }
    m_viewport->resetRotation(); return true;
}

void SwiftViewer::loadFile(const QString& path, bool firstLaunch, bool skipRotatePrompt) {
    QFileInfo info(path); if (!info.exists()) return;
    if (!firstLaunch && !skipRotatePrompt && info.absoluteFilePath() != m_currentFile) confirmSaveRotationIfNeeded();

    m_currentFile = info.absoluteFilePath(); m_titleLabel->setText(info.fileName());
    m_keyHoldTimer->stop(); m_scrubPumpTimer->stop(); m_seeking = false; m_keyScrubDir = 0; m_scrubTargetPos = -1; m_lastSeekSent = -1; m_loopStartMs = -1; m_loopEndMs = -1; if (m_seekSlider) m_seekSlider->setLoopMarkers(-1, -1); if (m_seekSlider) m_seekSlider->setLoopMarkers(-1, -1);
    if (!m_playlist.isEmpty()) m_currentIndex = m_playlist.indexOf(m_currentFile);

       QString ext = info.suffix().toLower();
    if (MediaLoader::VIDEO_SET.contains(ext)) {
        m_viewport->prepareVideo();
        ensureMediaPlayer();
        m_player->stop();
        m_isVideo = true;
        m_slideshowTimer->stop(); m_pendingFirstResize = firstLaunch;
        int targetLoops = m_loopVideo ? QMediaPlayer::Infinite : 1;
        if (m_player->loops() != targetLoops) m_player->setLoops(targetLoops);
        if (!qFuzzyCompare(m_player->playbackRate(), m_playbackRate)) m_player->setPlaybackRate(m_playbackRate);
        m_speedBtn->setSpeed(m_playbackRate);
        m_player->setSource(QUrl::fromLocalFile(m_currentFile));
        m_player->play();
        QPoint cur = mapFromGlobal(QCursor::pos()); revealChrome(firstLaunch || cur.y() >= height() - 105);
    } else {
        if (m_player && m_isVideo) { m_player->stop(); m_player->setSource(QUrl()); }
        m_isVideo = false; m_pendingFirstResize = false; m_videoHud->hide(); m_volPopup->hide();
                if (MediaLoader::isAnimatedFile(m_currentFile)) {
            QByteArray cachedData;
            QPixmap cachedF0;
            if (AnimPreload* a = m_animCache.object(m_currentFile)) {
                cachedData = a->data;
                cachedF0 = a->f0;
            }
            if (!cachedData.isEmpty()) m_viewport->showMovie(m_currentFile, cachedData, cachedF0);
            else m_viewport->showMovie(m_currentFile);
            if (m_smoothResizeWindow && !isMaximized() && !isFullScreen()) snapWindowToMedia(m_viewport->currentMediaSize(), !firstLaunch);
        } else if (QPixmap* cached = m_imageCache.object(m_currentFile)) {
            m_viewport->showPixmap(*cached); QSize sz = m_viewport->currentMediaSize();
            if (m_smoothResizeWindow && !isMaximized() && !isFullScreen()) snapWindowToMedia(sz, !firstLaunch);
        } else {
            QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
            QImage img = MediaLoader::decodeImageFast(m_currentFile, scr->availableGeometry().size() * scr->devicePixelRatio());
            if (!img.isNull()) {
                QPixmap pm = QPixmap::fromImage(img); m_imageCache.insert(m_currentFile, new QPixmap(pm), std::max<qsizetype>(1, qsizetype(pm.width())*pm.height()*4));
                m_viewport->showPixmap(pm); QSize sz = m_viewport->currentMediaSize();
                if (m_smoothResizeWindow && !isMaximized() && !isFullScreen()) snapWindowToMedia(sz, !firstLaunch);
            }
        }
        if (m_slideshowEnabled) { m_slideshowTimer->setInterval(m_slideshowMs); m_slideshowTimer->start(); } else m_slideshowTimer->stop();
        revealChrome(false);
    }
    if (m_allFiles.isEmpty() || (!m_usingExplorerView && info.absolutePath() != m_cachedFolder)) {
        QString dirPath = info.absolutePath(), curPath = m_currentFile;
        if (firstLaunch) QTimer::singleShot(0, this, [this, dirPath, curPath]() { scanFolderAsync(dirPath, curPath); });
        else scanFolderAsync(dirPath, curPath);
    }
}
void SwiftViewer::applyLoadedImage(const QImage& img, bool firstLaunch) {
    m_viewport->showPixmap(QPixmap::fromImage(img));
    QSize sz = m_viewport->currentMediaSize();
    if (m_smoothResizeWindow && !isMaximized() && !isFullScreen()) snapWindowToMedia(sz, !firstLaunch);
}

void SwiftViewer::snapWindowToMedia(const QSize& mediaSize, bool animated) {
    if (mediaSize.width() < 64 || mediaSize.height() < 64) return;
    QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
    QRect avail = scr->availableGeometry();
    QSize maxBox(int(avail.width() * 0.78), int(avail.height() * 0.82));
    QSize target = mediaSize;
    if (target.width() > maxBox.width() || target.height() > maxBox.height()) target.scale(maxBox, Qt::KeepAspectRatio);
    target.setWidth(std::max(target.width(), 480));
    target.setHeight(std::max(target.height(), 320));
    QRect targetRect(QPoint(0, 0), target);
    targetRect.moveCenter(animated ? geometry().center() : avail.center());
    if (targetRect.left() < avail.left()) targetRect.moveLeft(avail.left());
    if (targetRect.top() < avail.top()) targetRect.moveTop(avail.top());
    if (targetRect.right() > avail.right()) targetRect.moveRight(avail.right());
    if (targetRect.bottom() > avail.bottom()) targetRect.moveBottom(avail.bottom());

    if (animated) {
        m_resizeAnim->stop();
        m_resizeAnim->setStartValue(geometry());
        m_resizeAnim->setEndValue(targetRect);
        m_resizeAnim->start();
    } else {
        setGeometry(targetRect);
    }
}

void SwiftViewer::centerOnScreen() {
    QScreen* scr = screen() ? screen() : QGuiApplication::primaryScreen();
    QRect avail = scr->availableGeometry();
    move(avail.center() - rect().center());
}

void SwiftViewer::stepFile(int delta) {
    if (m_playlist.isEmpty()) return;
    int stepDir = (delta >= 0) ? 1 : -1;
    m_lastStepDir = stepDir;
    int nextIdx = m_currentIndex;
    if (m_currentIndex >= 0) {
        nextIdx = (m_currentIndex + stepDir + m_playlist.size()) % m_playlist.size();
    } else {
        int allIdx = m_allFiles.indexOf(m_currentFile);
        nextIdx = (stepDir > 0) ? 0 : (m_playlist.size() - 1);
        if (allIdx >= 0) {
            for (int s = 1; s <= m_allFiles.size(); ++s) {
                int idx = (allIdx + stepDir * s + m_allFiles.size()) % m_allFiles.size();
                int pIdx = m_playlist.indexOf(m_allFiles[idx]);
                if (pIdx >= 0) { nextIdx = pIdx; break; }
            }
        }
    }
    int n = m_playlist.size();
    for (int tries = 0; tries < n; ++tries) {
        if (QFileInfo::exists(m_playlist[nextIdx])) break;
        nextIdx = (nextIdx + stepDir + n) % n;
    }
    loadFile(m_playlist[nextIdx], false);
    m_preloadDebounceTimer->start();
}

void SwiftViewer::jumpRandomFile() {
    if (m_playlist.size() < 2) return;
    auto* rng = QRandomGenerator::global();
    int nextIdx = m_currentIndex;
    while (nextIdx == m_currentIndex) {
        nextIdx = rng->bounded(m_playlist.size());
    }
    int n = m_playlist.size();
    for (int tries = 0; tries < n; ++tries) {
        if (QFileInfo::exists(m_playlist[nextIdx])) break;
        nextIdx = (nextIdx + 1) % n;
    }
    loadFile(m_playlist[nextIdx], false);
    m_preloadDebounceTimer->start();
}

void SwiftViewer::togglePlay() {
    if (m_isVideo && m_player) {
        if (m_player->playbackState() == QMediaPlayer::PlayingState) {
            m_player->pause();
            m_globalVideoPaused = true;
        } else {
            m_player->play();
            m_globalVideoPaused = false;
        }
    } else if (m_viewport->isMovieActive()) {
        m_viewport->toggleMoviePause();
    }
}

void SwiftViewer::cyclePlaybackSpeed() {
    static const double rates[] = {1.0, 1.25, 1.5, 2.0};
    int idx = 0;
    for (int i = 0; i < 4; ++i) {
        if (std::abs(m_playbackRate - rates[i]) < 0.05) { idx = (i + 1) % 4; break; }
    }
    m_playbackRate = rates[idx];
    m_speedBtn->setSpeed(m_playbackRate);
    if (m_player) m_player->setPlaybackRate(m_playbackRate);
}

void SwiftViewer::toggleTitlebarVisible() {
    m_titlebarVisible = !m_titlebarVisible;
    m_settings.setValue("titlebarVisible", m_titlebarVisible);
    m_topFadeAnim->stop();
    syncViewportTopMargin();
    if (m_titlebarVisible) {
        m_topAlpha = 1.0;
        updateTopBarStyle();
        m_topBar->show();
        m_topBar->raise();
    } else {
        m_topAlpha = 0.0;
        m_topBar->hide();
    }
}

void SwiftViewer::toggleMaximize() {
    if (isMaximized()) { showNormal(); m_btnMax->setMaximizedState(false); }
    else { showMaximized(); m_btnMax->setMaximizedState(true); }
}

void SwiftViewer::toggleFullscreen() {
    if (!isFullScreen()) {
        m_viewport->setFillScreen(false);
        showFullScreen();
        syncViewportTopMargin();
        if (m_titlebarVisible) { m_topAlpha = 1.0; updateTopBarStyle(); m_topBar->show(); m_topBar->raise(); }
        else { m_topAlpha = 0.0; m_topBar->hide(); }
        revealChrome(true);
    } else if (!m_viewport->isFillScreen()) {
        m_viewport->setFillScreen(true);
    } else {
        m_viewport->setFillScreen(false);
        showNormal();
        syncViewportTopMargin();
        if (m_titlebarVisible) { m_topAlpha = 1.0; updateTopBarStyle(); m_topBar->show(); }
        else { m_topAlpha = 0.0; m_topBar->hide(); }
    }
}

void SwiftViewer::revealChrome(bool allowVideoHud) {
    if (!m_autoHideCursor) unsetCursor();
    if (m_isVideo && allowVideoHud) {
        m_videoHud->show();
        if (m_hudFadeAnim->endValue().toDouble() < 0.99 && m_hudAlpha < 0.99) {
            m_hudFadeAnim->stop();
            m_hudFadeAnim->setStartValue(m_hudAlpha);
            m_hudFadeAnim->setEndValue(1.0);
            m_hudFadeAnim->start();
        }
    }
    m_hideTimer->setInterval(m_hudTimeoutMs);
    m_hideTimer->start();
}

void SwiftViewer::fadeOutChrome() {
    if (m_topBar->underMouse() || m_videoHud->underMouse() || m_volPopup->underMouse() || m_seeking) return;
    if (m_isVideo && m_videoHud->isVisible()) {
        m_volPopup->hide();
        m_hudFadeAnim->stop();
        m_hudFadeAnim->setStartValue(m_hudAlpha);
        m_hudFadeAnim->setEndValue(0.0);
        m_hudFadeAnim->start();
        if (isFullScreen()) setCursor(Qt::BlankCursor);
    }
}

void SwiftViewer::positionVolPopup() {
    QPoint btnTopLeft = m_muteBtn->mapTo(this, QPoint(0, 0));
    int px = btnTopLeft.x() + (m_muteBtn->width() - m_volPopup->width()) / 2;
    int py = btnTopLeft.y() - m_volPopup->height() - 8;
    m_volPopup->move(std::clamp(px, 8, width() - m_volPopup->width() - 8), std::max(8, py));
}

QString SwiftViewer::formatMs(qint64 ms) {
    if (ms < 0) ms = 0;
    qint64 totalSec = ms / 1000;
    qint64 h = totalSec / 3600;
    qint64 m = (totalSec % 3600) / 60;
    qint64 s = totalSec % 60;
    if (h > 0) return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}

void SwiftViewer::updateTimeLabel(qint64 pos, qint64 dur) {
    m_timeLabel->setText(formatMs(pos) + " / " + formatMs(dur));
}

void SwiftViewer::showContextMenu(const QPoint& globalPos) {
    QMenu menu(this);
    menu.setStyleSheet(
        "QMenu { background-color: rgba(20, 20, 25, 246); border: 1px solid rgba(255, 255, 255, 30); border-radius: 10px; padding: 6px; color: #f4f4f5; font-family: 'Segoe UI Variable Text', 'Segoe UI', sans-serif; font-size: 12px; }"
        "QMenu::item { padding: 6px 20px 6px 14px; border-radius: 6px; }"
        "QMenu::item:selected { background-color: rgba(255, 255, 255, 22); }"
        "QMenu::item:disabled { color: rgba(236, 236, 240, 175); }"
        "QMenu::separator { height: 1px; background: rgba(255, 255, 255, 18); margin: 5px 8px; }"
    );

    menu.addAction("Open File...  (O)", this, [this]() {
        QString startDir = m_currentFile.isEmpty() ? QDir::homePath() : QFileInfo(m_currentFile).absolutePath();
        QString file = QFileDialog::getOpenFileName(this, "Open Media", startDir);
        if (!file.isEmpty()) { m_allFiles.clear(); loadFile(file, false); }
    });
    if (!m_currentFile.isEmpty()) {
        menu.addAction("Copy File Path", this, [this]() { QApplication::clipboard()->setText(QDir::toNativeSeparators(m_currentFile)); });
        menu.addAction("Reveal in Explorer", this, [this]() { QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(m_currentFile)}); });
    }
    menu.addSeparator();

    QMenu* fltMenu = menu.addMenu("Media Filter");
    fltMenu->setStyleSheet(menu.styleSheet());
    auto* fltGrp = new QActionGroup(fltMenu);
    for (auto [id, lbl] : {std::pair{"all", "All Media  (1)"}, {"images", "Images Only  (2)"}, {"animated", "Animated / GIFs  (3)"}, {"videos", "Videos Only  (4)"}}) {
        QAction* a = fltMenu->addAction(lbl);
        a->setCheckable(true); a->setChecked(m_mediaFilter == id); fltGrp->addAction(a);
        connect(a, &QAction::triggered, this, [this, id]() { setMediaFilter(id); });
    }

    if (!m_isVideo && !m_currentFile.isEmpty()) {
        menu.addSeparator();
        menu.addAction(QString::fromUtf8("Rotate Right 90\u00B0  (R)"), this, [this]() { m_viewport->rotateBy(90); });
        menu.addAction(QString::fromUtf8("Rotate Left 90\u00B0"), this, [this]() { m_viewport->rotateBy(-90); });
        menu.addAction("Mirror Horizontally  (H)", this, [this]() { m_viewport->toggleHorizontalFlip(); });
    }
    menu.addAction("Reset Zoom / Fit to Window  (LShift / 0)", this, [this]() { m_viewport->resetFit(); });
    menu.addSeparator();

    QMenu* kbMenu = menu.addMenu("Keybinds");
    kbMenu->setStyleSheet(menu.styleSheet());
    for (const char* kb : {
        "A / D  or  Left / Right  -  Previous / Next File",
        "X  -  Jump to Random File",
        "U  -  Toggle Shuffle Order On/Off",
        "P  -  Re-Shuffle Playlist (Every Press)",
        "1 / 2 / 3 / 4  -  All / Images / Animated / Videos",
        "Space  -  Play / Pause Video or GIF",
        "Q / E  -  Step Frame Back / Forward (Video & GIF)",
        "W / S  -  Seek Video Forward / Backward",
        "[ / ] / \\  -  Set / Clear A-B Loop (Right-Click / Drag on Timeline)",
        "C  -  Cycle Playback Speed (1x-2x)",
        "M  -  Mute / Unmute Audio",
        "L  -  Toggle Loop vs Auto-Next Video",
        "R / H  -  Rotate 90\u00B0 / Mirror Horizontally",
        "Z  -  Toggle 1:1 Pixel Zoom",
        "LShift / 0 / Middle-Click  -  Reset Zoom / Fit",
        "Tab  -  Toggle Titlebar",
        "F / F11  -  Fullscreen / Fill-Screen / Windowed",
        "O  -  Open File...",
        "Esc  -  Exit Fullscreen / Quit"
    }) {
        QAction* act = kbMenu->addAction(QString::fromUtf8(kb));
        act->setEnabled(false);
    }

    QMenu* settingsMenu = menu.addMenu("Settings");
    settingsMenu->setStyleSheet(menu.styleSheet());
    QMenu* playMenu = settingsMenu->addMenu("Playback");
    playMenu->setStyleSheet(menu.styleSheet());
    QAction* actLoop = playMenu->addAction("Loop Video  (L)");
    actLoop->setCheckable(true); actLoop->setChecked(m_loopVideo);
    connect(actLoop, &QAction::toggled, this, [this](bool on) {
        m_loopVideo = on; if (on) m_autoNextVideo = false;
        m_settings.setValue("loopVideo", m_loopVideo); m_settings.setValue("autoNextVideo", m_autoNextVideo);
        if (m_player) m_player->setLoops(m_loopVideo ? QMediaPlayer::Infinite : 1);
    });
    QAction* actAutoNext = playMenu->addAction("Auto-Next Video");
    actAutoNext->setCheckable(true); actAutoNext->setChecked(m_autoNextVideo);
    connect(actAutoNext, &QAction::toggled, this, [this](bool on) {
        m_autoNextVideo = on; if (on) m_loopVideo = false;
        m_settings.setValue("autoNextVideo", m_autoNextVideo); m_settings.setValue("loopVideo", m_loopVideo);
        if (m_player) m_player->setLoops(m_loopVideo ? QMediaPlayer::Infinite : 1);
    });
    QAction* actShuf = playMenu->addAction("Shuffle Order  (U)");
    actShuf->setCheckable(true); actShuf->setChecked(m_shuffleEnabled);
    connect(actShuf, &QAction::toggled, this, [this](bool on) { m_shuffleEnabled = on; m_settings.setValue("shuffleEnabled", on); rebuildFilteredPlaylist(); });
    QAction* actSlide = playMenu->addAction("Image Slideshow");
    actSlide->setCheckable(true); actSlide->setChecked(m_slideshowEnabled);
    connect(actSlide, &QAction::toggled, this, [this](bool on) {
        m_slideshowEnabled = on; m_settings.setValue("slideshowEnabled", on);
        if (on && !m_isVideo) { m_slideshowTimer->setInterval(m_slideshowMs); m_slideshowTimer->start(); } else m_slideshowTimer->stop();
    });

    QMenu* appMenu = settingsMenu->addMenu("Appearance");
    appMenu->setStyleSheet(menu.styleSheet());
    QAction* actTb = appMenu->addAction("Show Titlebar  (Tab)");
    actTb->setCheckable(true); actTb->setChecked(m_titlebarVisible);
    connect(actTb, &QAction::triggered, this, &SwiftViewer::toggleTitlebarVisible);
    QAction* actSnap = appMenu->addAction("Auto-Resize Window to Media");
    actSnap->setCheckable(true); actSnap->setChecked(m_smoothResizeWindow);
    connect(actSnap, &QAction::toggled, this, [this](bool on) { m_smoothResizeWindow = on; m_settings.setValue("smoothResizeWindow", on); });
    QAction* actTop = appMenu->addAction("Always on Top");
    actTop->setCheckable(true); actTop->setChecked(m_alwaysOnTop);
    connect(actTop, &QAction::toggled, this, [this](bool on) { m_alwaysOnTop = on; m_settings.setValue("alwaysOnTop", on); setWindowFlag(Qt::WindowStaysOnTopHint, on); show(); });
    QAction* actCur = appMenu->addAction("Auto-Hide Idle Cursor");
    actCur->setCheckable(true); actCur->setChecked(m_autoHideCursor);
    connect(actCur, &QAction::toggled, this, [this](bool on) { m_autoHideCursor = on; m_settings.setValue("autoHideCursor", on); if (!on) unsetCursor(); });

    QMenu* bgMenu = appMenu->addMenu("Canvas Background");
    bgMenu->setStyleSheet(menu.styleSheet());
    for (auto [id, lbl] : {std::pair{"obsidian", "Obsidian"}, {"pureblack", "Pure Black"}, {"slate", "Slate"}}) {
        QAction* a = bgMenu->addAction(lbl); a->setCheckable(true); a->setChecked(m_bgTheme == id);
        connect(a, &QAction::triggered, this, [this, id]() { m_bgTheme = id; m_settings.setValue("bgTheme", id); applyBackgroundTheme(); });
    }
    QMenu* acMenu = appMenu->addMenu("Accent Color");
    acMenu->setStyleSheet(menu.styleSheet());
    for (auto [id, lbl] : {std::pair{"white", "Pure White"}, {"gray", "Silver Gray"}, {"cyan", "Electric Cyan"}, {"pink", "Neon Pink"}, {"violet", "Soft Violet"}, {"purple", "Royal Purple"}}) {
        QAction* a = acMenu->addAction(lbl); a->setCheckable(true); a->setChecked(m_accentTheme == id);
        connect(a, &QAction::triggered, this, [this, id]() { m_accentTheme = id; m_settings.setValue("accentTheme", id); applyAccentTheme(); });
    }
    QMenu* hudMenu = appMenu->addMenu("HUD Auto-Hide Delay");
    hudMenu->setStyleSheet(menu.styleSheet());
    for (auto [ms, lbl] : {std::pair{1000, "1.0s"}, {1500, "1.5s"}, {3000, "3.0s"}}) {
        QAction* a = hudMenu->addAction(lbl); a->setCheckable(true); a->setChecked(m_hudTimeoutMs == ms);
        connect(a, &QAction::triggered, this, [this, ms]() { m_hudTimeoutMs = ms; m_settings.setValue("hudTimeoutMs", ms); });
    }

    menu.addSeparator();
    menu.addAction("Quit  (Esc)", this, &QWidget::close);
    menu.exec(globalPos);
}

bool SwiftViewer::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
#ifdef Q_OS_WIN
    if (eventType == "windows_generic_MSG" && !isMaximized() && !isFullScreen()) {
        MSG* msg = static_cast<MSG*>(message);
        if (msg->message == WM_NCHITTEST) {
            RECT wr; GetWindowRect(reinterpret_cast<HWND>(winId()), &wr);
            int x = GET_X_LPARAM(msg->lParam), y = GET_Y_LPARAM(msg->lParam), b = 6;
            bool l = (x >= wr.left && x < wr.left + b), r = (x <= wr.right && x > wr.right - b);
            bool t = (y >= wr.top && y < wr.top + b), bt = (y <= wr.bottom && y > wr.bottom - b);
            if (t && l) { *result = HTTOPLEFT; return true; }
            if (t && r) { *result = HTTOPRIGHT; return true; }
            if (bt && l) { *result = HTBOTTOMLEFT; return true; }
            if (bt && r) { *result = HTBOTTOMRIGHT; return true; }
            if (l) { *result = HTLEFT; return true; }
            if (r) { *result = HTRIGHT; return true; }
            if (t) { *result = HTTOP; return true; }
            if (bt) { *result = HTBOTTOM; return true; }
        }
    }
#else
    Q_UNUSED(eventType); Q_UNUSED(message); Q_UNUSED(result);
#endif
    return QWidget::nativeEvent(eventType, message, result);
}

void SwiftViewer::closeEvent(QCloseEvent* e) {
    confirmSaveRotationIfNeeded();
    if (!m_smoothResizeWindow && !isMaximized() && !isFullScreen()) m_settings.setValue("lockedWindowGeometry", saveGeometry());
    QWidget::closeEvent(e);
}

void SwiftViewer::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    m_topBar->setGeometry(0, 0, width(), 30);
    int hudW = std::clamp(width() - 48, 300, 620);
    m_videoHud->setGeometry((width() - hudW) / 2, height() - 56, hudW, 42);
    if (m_volPopup->isVisible()) positionVolPopup();
    scheduleSaveGeometry();
}

void SwiftViewer::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && !m_titlebarVisible && e->position().x() >= width() - 46 && e->position().y() <= 30) { close(); return; }
    if (e->button() == Qt::LeftButton && e->position().y() <= 30 && m_topBar->isVisible()) {
        if (!isMaximized() && !isFullScreen()) { m_windowDragging = true; m_dragOffset = e->globalPosition().toPoint() - frameGeometry().topLeft(); }
    }
    QWidget::mousePressEvent(e);
}

void SwiftViewer::mouseMoveEvent(QMouseEvent* e) {
    if (m_windowDragging && (e->buttons() & Qt::LeftButton)) { move(e->globalPosition().toPoint() - m_dragOffset); scheduleSaveGeometry(); }
    QWidget::mouseMoveEvent(e);
}

void SwiftViewer::mouseReleaseEvent(QMouseEvent* e) { if (e->button() == Qt::LeftButton) m_windowDragging = false; QWidget::mouseReleaseEvent(e); }
void SwiftViewer::mouseDoubleClickEvent(QMouseEvent* e) { if (e->button() == Qt::LeftButton && e->position().y() <= 30 && m_topBar->isVisible()) toggleMaximize(); QWidget::mouseDoubleClickEvent(e); }
void SwiftViewer::dragEnterEvent(QDragEnterEvent* e) { if (e->mimeData()->hasUrls()) e->acceptProposedAction(); }
void SwiftViewer::dropEvent(QDropEvent* e) { const QList<QUrl> urls = e->mimeData()->urls(); if (!urls.isEmpty() && urls.first().isLocalFile()) { m_allFiles.clear(); loadFile(urls.first().toLocalFile(), false); } }

void SwiftViewer::keyPressEvent(QKeyEvent* e) {
    switch (e->key()) {
        case Qt::Key_A: case Qt::Key_Left: {
            int thr = m_isVideo ? 135 : 45;
            if (!e->isAutoRepeat() || m_flipThrottle.elapsed() >= thr) { stepFile(-1); m_flipThrottle.restart(); } break;
        }
        case Qt::Key_D: case Qt::Key_Right: {
            int thr = m_isVideo ? 135 : 45;
            if (!e->isAutoRepeat() || m_flipThrottle.elapsed() >= thr) { stepFile(1); m_flipThrottle.restart(); } break;
        }
        case Qt::Key_X: {
            int thr = m_isVideo ? 135 : 45;
            if (!e->isAutoRepeat() || m_flipThrottle.elapsed() >= thr) { jumpRandomFile(); m_flipThrottle.restart(); } break;
        }
        case Qt::Key_U: {
            m_shuffleEnabled = !m_shuffleEnabled; m_settings.setValue("shuffleEnabled", m_shuffleEnabled);
            if (!m_playlist.isEmpty()) {
                if (m_shuffleEnabled) {
                    QStringList pool = m_playlist; if (!m_currentFile.isEmpty()) pool.removeAll(m_currentFile);
                    auto* rng = QRandomGenerator::global();
                    for (int i = pool.size() - 1; i > 0; --i) pool.swapItemsAt(i, rng->bounded(i + 1));
                    if (!m_currentFile.isEmpty() && m_playlist.contains(m_currentFile)) pool.prepend(m_currentFile);
                    m_playlist = pool;
                } else { std::sort(m_playlist.begin(), m_playlist.end(), [](const QString& a, const QString& b) { return a.localeAwareCompare(b) < 0; }); }
                m_currentIndex = m_playlist.indexOf(m_currentFile); m_preloadDebounceTimer->start();
            } break;
        }
        case Qt::Key_P: {
            m_shuffleEnabled = true; m_settings.setValue("shuffleEnabled", true);
            if (!m_playlist.isEmpty()) {
                QStringList pool = m_playlist; if (!m_currentFile.isEmpty()) pool.removeAll(m_currentFile);
                auto* rng = QRandomGenerator::global();
                for (int i = pool.size() - 1; i > 0; --i) pool.swapItemsAt(i, rng->bounded(i + 1));
                if (!m_currentFile.isEmpty() && m_playlist.contains(m_currentFile)) pool.prepend(m_currentFile);
                m_playlist = pool; m_currentIndex = m_playlist.indexOf(m_currentFile); m_preloadDebounceTimer->start();
            } break;
        }
        case Qt::Key_1: setMediaFilter("all"); break;
        case Qt::Key_2: setMediaFilter("images"); break;
        case Qt::Key_3: setMediaFilter("animated"); break;
        case Qt::Key_4: setMediaFilter("videos"); break;
        case Qt::Key_Space: if (!e->isAutoRepeat()) togglePlay(); break;
        case Qt::Key_Q:
            if (m_isVideo && m_player) { if (m_player->playbackState() == QMediaPlayer::PlayingState) m_player->pause(); qint64 next = std::max<qint64>(0, m_player->position() - 40); m_player->setPosition(next); updateTimeLabel(next, m_player->duration()); }
            else if (m_viewport->isMovieActive()) m_viewport->stepMovieFrame(-1); break;
        case Qt::Key_E:
            if (m_isVideo && m_player) { if (m_player->playbackState() == QMediaPlayer::PlayingState) m_player->pause(); qint64 dur = m_player->duration(); qint64 next = (dur > 0) ? std::min(dur, m_player->position() + 40) : (m_player->position() + 40); m_player->setPosition(next); updateTimeLabel(next, dur); }
            else if (m_viewport->isMovieActive()) m_viewport->stepMovieFrame(1); break;
        case Qt::Key_W:
            if (m_isVideo && m_player && !e->isAutoRepeat()) { m_keyScrubDir = 1; qint64 dur = m_player->duration(); qint64 next = (dur > 0) ? std::min(dur, m_player->position() + m_seekStepMs) : (m_player->position() + m_seekStepMs); m_player->setPosition(next); updateTimeLabel(next, dur); m_keyHoldTimer->start(); } break;
        case Qt::Key_S:
            if (m_isVideo && m_player && !e->isAutoRepeat()) { m_keyScrubDir = -1; qint64 next = std::max<qint64>(0, m_player->position() - m_seekStepMs); m_player->setPosition(next); updateTimeLabel(next, m_player->duration()); m_keyHoldTimer->start(); } break;
        case Qt::Key_BracketLeft:
            if (m_isVideo && m_player) { m_loopStartMs = m_player->position(); if (m_loopEndMs <= m_loopStartMs) m_loopEndMs = -1; if (m_seekSlider) m_seekSlider->setLoopMarkers(static_cast<int>(std::min<qint64>(m_loopStartMs, INT_MAX)), (m_loopEndMs >= 0) ? static_cast<int>(std::min<qint64>(m_loopEndMs, INT_MAX)) : -1); revealChrome(true); } break;
        case Qt::Key_BracketRight:
            if (m_isVideo && m_player) { qint64 pos = m_player->position(); if (m_loopStartMs < 0) m_loopStartMs = 0; if (pos > m_loopStartMs) { m_loopEndMs = pos; if (m_seekSlider) m_seekSlider->setLoopMarkers(static_cast<int>(std::min<qint64>(m_loopStartMs, INT_MAX)), static_cast<int>(std::min<qint64>(m_loopEndMs, INT_MAX))); revealChrome(true); m_player->setPosition(m_loopStartMs); } } break;
        case Qt::Key_Backslash: m_loopStartMs = -1; m_loopEndMs = -1; if (m_seekSlider) m_seekSlider->setLoopMarkers(-1, -1); break;
        case Qt::Key_C: if (!e->isAutoRepeat()) cyclePlaybackSpeed(); break;
        case Qt::Key_M: if (m_isVideo && m_audio && !e->isAutoRepeat()) { bool muted = !m_audio->isMuted(); m_audio->setMuted(muted); m_muteBtn->setActiveState(muted); updateVolPctLabel(); } break;
        case Qt::Key_L: if (!e->isAutoRepeat()) { m_loopVideo = !m_loopVideo; if (m_loopVideo) m_autoNextVideo = false; m_settings.setValue("loopVideo", m_loopVideo); m_settings.setValue("autoNextVideo", m_autoNextVideo); if (m_player) m_player->setLoops(m_loopVideo ? QMediaPlayer::Infinite : 1); } break;
        case Qt::Key_R: if (!m_isVideo && !e->isAutoRepeat()) m_viewport->rotateBy(90); break;
        case Qt::Key_H: if (!m_isVideo && !e->isAutoRepeat()) m_viewport->toggleHorizontalFlip(); break;
        case Qt::Key_Z: if (!e->isAutoRepeat()) m_viewport->toggleOneToOneZoom(); break;
        case Qt::Key_Shift:
#ifdef Q_OS_WIN
            if (e->nativeVirtualKey() != VK_LSHIFT) break;
#endif
            m_viewport->resetFit(); break;
        case Qt::Key_0: m_viewport->resetFit(); break;
        case Qt::Key_Tab: if (!e->isAutoRepeat()) toggleTitlebarVisible(); break;
        case Qt::Key_F: case Qt::Key_F11: if (!e->isAutoRepeat()) toggleFullscreen(); break;
        case Qt::Key_O: { QString startDir = m_currentFile.isEmpty() ? QDir::homePath() : QFileInfo(m_currentFile).absolutePath(); QString file = QFileDialog::getOpenFileName(this, "Open Media", startDir); if (!file.isEmpty()) { m_allFiles.clear(); loadFile(file, false); } break; }
        case Qt::Key_Escape:
            if (isFullScreen()) { m_viewport->setFillScreen(false); showNormal(); syncViewportTopMargin(); if (m_titlebarVisible) { m_topAlpha = 1.0; updateTopBarStyle(); m_topBar->show(); } else { m_topAlpha = 0.0; m_topBar->hide(); } }
            else close(); break;
        default: QWidget::keyPressEvent(e);
    }
}

void SwiftViewer::keyReleaseEvent(QKeyEvent* e) {
    if ((e->key() == Qt::Key_W || e->key() == Qt::Key_S) && !e->isAutoRepeat()) { m_keyHoldTimer->stop(); m_keyScrubDir = 0; if (m_seeking) endLiveScrub(); }
    QWidget::keyReleaseEvent(e);
}



