/*
    SPDX-License-Identifier: GPL-3.0-or-later
    Port of danMoksh/smooth-cursor to the KWin scene graph.
*/
#pragma once

#include "effect/effect.h"
#include "input_event_spy.h"

#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QPointF>
#include <QTimer>
#include <QVector>

#include <chrono>
#include <memory>
#include <vector>

namespace KWin
{

class ImageItem;
class Item;
struct PointerButtonEvent;
struct PointerMotionEvent;

class SmoothCursorEffect final : public Effect, public InputEventSpy
{
    Q_OBJECT

public:
    SmoothCursorEffect();
    ~SmoothCursorEffect() override;

    bool isActive() const override;
    bool blocksDirectScanout() const override;
    void reconfigure(ReconfigureFlags flags) override;

    void pointerMotion(PointerMotionEvent *event) override;
    void pointerButton(PointerButtonEvent *event) override;

private:
    struct Spring {
        qreal damping = 45.0;
        qreal stiffness = 400.0;
        qreal mass = 1.0;
        qreal value = 0.0;
        qreal target = 0.0;
        qreal velocity = 0.0;

        void configure(qreal newDamping, qreal newStiffness, qreal newMass);
        void set(qreal newTarget);
        qreal update(qreal dt);
        bool moving(qreal valueEpsilon = 0.015, qreal velocityEpsilon = 0.015) const;
        void settle();
    };

    struct Spark {
        std::unique_ptr<ImageItem> item;
        qreal angle = 0.0;
        qreal startX = 0.0;
        qreal startY = 0.0;
        qint64 startTimeMs = 0;
    };

    void readSettings();
    void setNativeCursorHidden(bool hidden);
    QImage loadCursorImage() const;
    QImage makeSparkImage() const;
    void refreshCursorImage();
    void processPointerState(const QPointF &position,
                             Qt::MouseButtons buttons,
                             std::chrono::microseconds timestamp);
    void spawnSparks();
    void startAnimation();
    void tick();
    void updateCursorItem();
    void updateSparks(qint64 nowMs);
    bool animationsRunning() const;

    std::unique_ptr<Item> m_cursorRoot;
    std::unique_ptr<ImageItem> m_cursorImage;
    std::vector<Spark> m_sparks;
    QImage m_sparkImage;

    QTimer m_tickTimer;
    QElapsedTimer m_clock;
    qint64 m_lastFrameTimeMs = -1;
    qint64 m_lastPointerTimestampMs = -1;

    QPointF m_lastPointerPosition;
    QPointF m_targetPosition;
    QPointF m_cursorHotspot;

    Spring m_x;
    Spring m_y;
    Spring m_rotation;
    Spring m_scale;

    qreal m_previousAngle = 0.0;
    qreal m_accumulatedRotation = 0.0;
    qreal m_rotationSensitivity = 0.15;
    qreal m_extraScale = 1.0;

    qint64 m_rotationResetDeadlineMs = -1;
    qint64 m_scaleResetDeadlineMs = -1;

    int m_cursorSize = 50;
    int m_sparkSize = 25;
    int m_sparkRadius = 45;
    int m_sparkCount = 8;
    int m_sparkDurationMs = 400;

    QColor m_sparkColor = Qt::white;
    QString m_customCursorPath;

    bool m_rotateOnMove = true;
    bool m_rotateResetOnStop = false;
    bool m_leftButtonDown = false;
    bool m_hideNativeCursor = false;
    bool m_nativeCursorHidden = false;
    bool m_ready = false;
};

} // namespace KWin