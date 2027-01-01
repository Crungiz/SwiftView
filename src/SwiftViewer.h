#pragma once

#include "CustomWidgets.h"
#include "MediaViewport.h"
#include <QAudioOutput>
#include <QCache>
#include <QElapsedTimer>
#include <QHash>
#include <QLabel>
#include <QMediaPlayer>
#include <QPropertyAnimation>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

class SwiftViewer : public QWidget {
    Q_OBJECT
public:
    explicit SwiftViewer(const QString& initialPath = QString(), const QImage& predecodedFirst = QImage());

protected:
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void closeEvent(QCloseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void keyReleaseEvent(QKeyEvent* e) override;

private:
    void loadPreferences();
    QColor accentColor() const;
    void applyBackgroundTheme();
    void updateTopBarStyle();
    void updateHudStyle();
    void applyAccentTheme();
    void setupChrome();
    void updateVolPctLabel();
    void adjustVolumeBy(int deltaPct);

    void beginLiveScrub(int initialTarget);
    void pumpLiveScrub();
    void endLiveScrub();

    void ensureMediaPlayer();
    void setupConnections();
    bool matchesFilter(const QString& path) const;
    void setMediaFilter(const QString& id);
    void rebuildFilteredPlaylist();
    void scanFolderAsync(const QString& folderPath, const QString& targetFile);
    void preloadNeighbors();

    bool confirmSaveRotationIfNeeded();
    void loadFile(const QString& path, bool firstLaunch = false, bool skipRotatePrompt = false);
    void applyLoadedImage(const QImage& img, bool firstLaunch);
    void snapWindowToMedia(const QSize& mediaSize, bool animated);
    void centerOnScreen();
    void scheduleSaveGeometry();

    void stepFile(int delta);
    void jumpRandomFile();
    void togglePlay();
    void cyclePlaybackSpeed();
    void toggleTitlebarVisible();
    void toggleMaximize();
    void toggleFullscreen();

    void syncViewportTopMargin();
    void revealChrome(bool allowVideoHud);
    void fadeOutChrome();
    void positionVolPopup();
    void showContextMenu(const QPoint& globalPos);

    static QString formatMs(qint64 ms);
    void updateTimeLabel(qint64 pos, qint64 dur);

    QSettings m_settings;
    struct AnimPreload { QByteArray data; QPixmap f0; };
    QCache<QString, QPixmap> m_imageCache;
    QCache<QString, AnimPreload> m_animCache;
    QSet<QString> m_inflight;
        QString m_cachedFolder;
    bool m_usingExplorerView = false;
    int m_lastStepDir = 1;
    bool m_isFiltering = false;
    quint64 m_folderGeneration = 0;
    quint64 m_filterGeneration = 0;

    MediaViewport* m_viewport = nullptr;
    QMediaPlayer* m_player = nullptr;
    QAudioOutput* m_audio = nullptr;

    QVBoxLayout* m_rootLayout = nullptr;
    QWidget* m_topBar = nullptr;
    QLabel* m_titleLabel = nullptr;
    CaptionButton *m_btnMin = nullptr, *m_btnMax = nullptr, *m_btnClose = nullptr;
    double m_topAlpha = 1.0, m_hudAlpha = 1.0;
    QVariantAnimation *m_topFadeAnim = nullptr, *m_hudFadeAnim = nullptr;

    PillContainer *m_videoHud = nullptr, *m_volPopup = nullptr;
    HudIconButton *m_playBtn = nullptr, *m_muteBtn = nullptr;
    SpeedPillButton* m_speedBtn = nullptr;
    ScrubSlider *m_seekSlider = nullptr, *m_volSlider = nullptr;
    QLabel *m_timeLabel = nullptr, *m_volPctLabel = nullptr;

    QTimer *m_volHideTimer = nullptr, *m_keyHoldTimer = nullptr, *m_scrubPumpTimer = nullptr;
    QTimer *m_slideshowTimer = nullptr, *m_hideTimer = nullptr, *m_geomSaveTimer = nullptr;
    QTimer *m_cursorIdleTimer = nullptr;
    QTimer *m_preloadDebounceTimer = nullptr;

    qint64 m_scrubTargetPos = -1, m_lastSeekSent = -1, m_loopStartMs = -1, m_loopEndMs = -1;
    int m_keyScrubDir = 0, m_currentIndex = -1, m_seekStepMs = 1000, m_hudTimeoutMs = 1500;
    int m_slideshowMs = 10000, m_slideshowDir = 1;
    double m_playbackRate = 1.0;
    QElapsedTimer m_flipThrottle;
    QPropertyAnimation* m_resizeAnim = nullptr;

    QStringList m_allFiles, m_playlist;
    QString m_currentFile, m_bgTheme = "obsidian", m_accentTheme = "white", m_mediaFilter = "all";
    bool m_isVideo = false, m_globalVideoPaused = false, m_seeking = false, m_wasPlayingBeforeScrub = false, m_wasMutedBeforeScrub = false;
    bool m_pendingFirstResize = false, m_windowDragging = false;
    bool m_titlebarVisible = true, m_smoothResizeWindow = false;
    bool m_loopVideo = true, m_autoNextVideo = false, m_slideshowEnabled = false, m_shuffleEnabled = false;
    bool m_alwaysOnTop = false, m_autoHideCursor = false;
    QPoint m_dragOffset;
    float m_volume = 0.85f;
};









