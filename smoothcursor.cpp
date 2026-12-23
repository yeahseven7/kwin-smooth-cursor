/*
    SPDX-License-Identifier: GPL-3.0-or-later
    Port of danMoksh/smooth-cursor to the KWin scene graph.
*/

#include "smoothcursor.h"

#include "effect/effecthandler.h"
#include "input.h"
#include "input_event.h"
#include "scene/imageitem.h"
#include "scene/item.h"
#include "scene/workspacescene.h"

#include <KConfigGroup>

#include <QDebug>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTransform>

#include <algorithm>
#include <cmath>

#ifndef SMOOTH_CURSOR_DATA_DIR
#define SMOOTH_CURSOR_DATA_DIR "."
#endif
#ifndef SMOOTH_CURSOR_SOURCE_CURSOR
#define SMOOTH_CURSOR_SOURCE_CURSOR "cursor.svg"
#endif

namespace KWin
{

namespace
{
constexpr qreal Pi = 3.14159265358979323846;
constexpr qreal DegreesPerRadian = 180.0 / Pi;
constexpr int TickIntervalMs = 7;
constexpr qreal CursorZ = 2.0;
constexpr qreal SparkZ = 1.0;
constexpr int MovementResetDelayMs = 150;
constexpr int DefaultSpringDamping = 45;
constexpr int DefaultSpringStiffness = 400;
constexpr int DefaultSpringMass = 1;
constexpr int DefaultBounceDamping = 25;
constexpr int DefaultBounceStiffness = 500;
constexpr int DefaultBounceMass = 1;
}

void SmoothCursorEffect::Spring::configure(qreal newDamping, qreal newStiffness, qreal newMass)
{
    damping = std::max<qreal>(0.0, newDamping);
    stiffness = std::max<qreal>(0.0, newStiffness);
    mass = std::max<qreal>(0.001, newMass);
}

void SmoothCursorEffect::Spring::set(qreal newTarget)
{
    target = newTarget;
}

qreal SmoothCursorEffect::Spring::update(qreal dt)
{
    // Same explicit spring integration used by the upstream GNOME extension.
    const qreal force = -stiffness * (value - target) - damping * velocity;
    const qreal acceleration = force / mass;
    velocity += acceleration * dt;
    value += velocity * dt;
    return value;
}

bool SmoothCursorEffect::Spring::moving(qreal valueEpsilon, qreal velocityEpsilon) const
{
    return std::abs(value - target) > valueEpsilon || std::abs(velocity) > velocityEpsilon;
}

void SmoothCursorEffect::Spring::settle()
{
    value = target;
    velocity = 0.0;
}

SmoothCursorEffect::SmoothCursorEffect()
{
    if (!effects || !effects->scene() || !input()) {
        qWarning() << "SmoothCursor: KWin scene or input subsystem is unavailable.";
        return;
    }

    m_clock.start();
    readSettings();

    const QPointF initialPosition = input()->globalPointer();
    m_lastPointerPosition = initialPosition;
    m_targetPosition = initialPosition;

    m_x.value = m_x.target = initialPosition.x();
    m_y.value = m_y.target = initialPosition.y();
    m_rotation.value = m_rotation.target = 0.0;
    m_scale.value = m_scale.target = 1.0;

    // Use KWin's own scene overlay. ImageItem uploads and paints through the
    // compositor's normal scene renderer; no private GL shader path is needed.
    m_cursorRoot = std::make_unique<Item>(effects->scene()->overlayItem());
    m_cursorRoot->setZ(CursorZ);
    m_cursorImage = std::make_unique<ImageItem>(m_cursorRoot.get());
    refreshCursorImage();

    if (m_cursorImage->image().isNull()) {
        qWarning() << "SmoothCursor: Cursor image could not be loaded; native cursor remains visible.";
        m_cursorImage.reset();
        m_cursorRoot.reset();
        return;
    }

    m_cursorRoot->setPosition(initialPosition);
    m_cursorRoot->setSize(QSizeF(m_cursorSize, m_cursorSize));
    updateCursorItem();

    m_tickTimer.setTimerType(Qt::PreciseTimer);
    m_tickTimer.setInterval(TickIntervalMs);
    connect(&m_tickTimer, &QTimer::timeout, this, &SmoothCursorEffect::tick);

    input()->installInputEventSpy(this);
    m_ready = true;

    // Safe first-run default: the custom overlay is visible alongside the
    // native pointer. Set HideNativeCursor=true in kwinrc after verifying it.
    setNativeCursorHidden(m_hideNativeCursor);

}

SmoothCursorEffect::~SmoothCursorEffect()
{
    m_tickTimer.stop();
    if (input()) {
        input()->uninstallInputEventSpy(this);
    }
    m_sparks.clear();
    m_cursorImage.reset();
    m_cursorRoot.reset();
    setNativeCursorHidden(false);
}

bool SmoothCursorEffect::isActive() const
{
    return m_ready;
}

bool SmoothCursorEffect::blocksDirectScanout() const
{
    return m_ready;
}

void SmoothCursorEffect::readSettings()
{
    effects->config()->reparseConfiguration();

    const KConfigGroup config = effects->config()->group(QStringLiteral("Effect-smoothcursor"));

    const int springDamping = std::clamp(config.readEntry("SpringDamping", DefaultSpringDamping), 0, 2000);
    const int springStiffness = std::clamp(config.readEntry("SpringStiffness", DefaultSpringStiffness), 0, 5000);
    const int springMass = std::clamp(config.readEntry("SpringMass", DefaultSpringMass), 1, 500);
    const int bounceDamping = std::clamp(config.readEntry("BounceDamping", DefaultBounceDamping), 0, 2000);
    const int bounceStiffness = std::clamp(config.readEntry("BounceStiffness", DefaultBounceStiffness), 0, 5000);
    const int bounceMass = std::clamp(config.readEntry("BounceMass", DefaultBounceMass), 1, 500);

    m_x.configure(springDamping, springStiffness, springMass);
    m_y.configure(springDamping, springStiffness, springMass);
    m_rotation.configure(60.0, 300.0, 1.0);
    m_scale.configure(bounceDamping, bounceStiffness, bounceMass);

    m_rotateOnMove = config.readEntry("RotateOnMove", true);
    m_rotateResetOnStop = config.readEntry("RotateResetOnStop", false);
    m_rotationSensitivity = std::clamp(config.readEntry("RotationSensitivity", 0.15), 0.01, 10.0);
    m_cursorSize = std::clamp(config.readEntry("CursorSize", 50), 20, 200);
    m_extraScale = std::clamp(config.readEntry("ExtraScale", 1.0), 0.0, 2.0);

    m_sparkColor = QColor(config.readEntry("SparkColor", QStringLiteral("#ffffff")));
    if (!m_sparkColor.isValid()) {
        m_sparkColor = Qt::white;
    }
    m_sparkSize = std::clamp(config.readEntry("SparkSize", 25), 1, 100);
    m_sparkRadius = std::clamp(config.readEntry("SparkRadius", 45), 1, 500);
    m_sparkCount = std::clamp(config.readEntry("SparkCount", 8), 0, 30);
    m_sparkDurationMs = std::clamp(config.readEntry("SparkDuration", 400), 50, 5000);
    m_customCursorPath = config.readEntry("CustomCursorPath", QString());
    m_hideNativeCursor = config.readEntry("HideNativeCursor", false);
}

void SmoothCursorEffect::setNativeCursorHidden(bool hidden)
{
    if (!effects || hidden == m_nativeCursorHidden) {
        return;
    }

    if (hidden) {
        effects->hideCursor();
        m_nativeCursorHidden = true;
    } else {
        effects->showCursor();
        m_nativeCursorHidden = false;
    }
}

QImage SmoothCursorEffect::loadCursorImage() const
{
    QString path;
    if (!m_customCursorPath.isEmpty() && QFileInfo::exists(m_customCursorPath)) {
        path = m_customCursorPath;
    }

    if (path.isEmpty()) {
        path = QStandardPaths::locate(
            QStandardPaths::GenericDataLocation,
            QStringLiteral("kwin/effects/smoothcursor/cursor.svg")
        );
    }
    if (path.isEmpty() && QFileInfo::exists(QString::fromUtf8(SMOOTH_CURSOR_SOURCE_CURSOR))) {
        path = QString::fromUtf8(SMOOTH_CURSOR_SOURCE_CURSOR);
    }
    if (path.isEmpty()) {
        path = QStringLiteral(SMOOTH_CURSOR_DATA_DIR "/cursor.svg");
    }

    const int physicalSize = m_cursorSize * 2;
    QImage image(physicalSize, physicalSize, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);

    QSvgRenderer svg(path);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    if (svg.isValid()) {
        svg.render(&painter, QRectF(0, 0, physicalSize, physicalSize));
        painter.end();
        return image;
    }

    painter.end();
    QImageReader reader(path);
    const QImage source = reader.read();
    if (source.isNull()) {
        qWarning() << "SmoothCursor: Failed to read cursor image" << path << reader.errorString();
        return {};
    }

    const QImage scaled = source.scaled(
        QSize(physicalSize, physicalSize),
        Qt::KeepAspectRatio,
        Qt::SmoothTransformation
    );
    QPainter imagePainter(&image);
    imagePainter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    imagePainter.drawImage(
        QPoint((physicalSize - scaled.width()) / 2, (physicalSize - scaled.height()) / 2),
        scaled
    );
    imagePainter.end();
    return image;
}

QImage SmoothCursorEffect::makeSparkImage() const
{
    QImage image(1, 2, QImage::Format_ARGB32_Premultiplied);
    image.fill(m_sparkColor);
    return image;
}

void SmoothCursorEffect::refreshCursorImage()
{
    if (!m_cursorImage) {
        return;
    }

    bool usingBundledCursor = m_customCursorPath.isEmpty();
    QImage image = loadCursorImage();
    if (image.isNull() && !m_customCursorPath.isEmpty()) {
        qWarning() << "SmoothCursor: Custom cursor failed; falling back to bundled cursor.svg.";
        const QString customPath = m_customCursorPath;
        m_customCursorPath.clear();
        image = loadCursorImage();
        m_customCursorPath = customPath;
        usingBundledCursor = true;
    }
    m_cursorImage->setImage(image);
    m_cursorImage->setSize(QSizeF(m_cursorSize, m_cursorSize));
    m_cursorHotspot = usingBundledCursor
        ? QPointF(m_cursorSize * (5.0 / 32.0), m_cursorSize * (3.0 / 32.0))
        : QPointF(0.0, 0.0);
    m_cursorImage->setPosition(-m_cursorHotspot);
    if (m_cursorRoot) {
        m_cursorRoot->setSize(QSizeF(m_cursorSize, m_cursorSize));
    }
}

void SmoothCursorEffect::reconfigure(ReconfigureFlags)
{
    if (!effects || !m_ready) {
        return;
    }

    const int oldCursorSize = m_cursorSize;
    const QString oldCursorPath = m_customCursorPath;
    const bool oldHideCursor = m_hideNativeCursor;

    readSettings();

    if (oldCursorSize != m_cursorSize || oldCursorPath != m_customCursorPath) {
        refreshCursorImage();
    }

    if (oldHideCursor != m_hideNativeCursor) {
        setNativeCursorHidden(m_hideNativeCursor);
    }
    if (!m_rotateResetOnStop) {
        m_rotationResetDeadlineMs = -1;
    }

    m_sparkImage = makeSparkImage();
    for (Spark &spark : m_sparks) {
        if (spark.item) {
            spark.item->setImage(m_sparkImage);
        }
    }
}

void SmoothCursorEffect::pointerMotion(PointerMotionEvent *event)
{
    if (!m_ready || !event) {
        return;
    }
    processPointerState(event->position, event->buttons, event->timestamp);
}

void SmoothCursorEffect::pointerButton(PointerButtonEvent *event)
{
    if (!m_ready || !event) {
        return;
    }
    processPointerState(event->position, event->buttons, event->timestamp);
}

void SmoothCursorEffect::processPointerState(
    const QPointF &position,
    Qt::MouseButtons buttons,
    std::chrono::microseconds timestamp
)
{
    m_targetPosition = position;
    m_x.set(position.x());
    m_y.set(position.y());

    const qint64 timestampMs = timestamp.count() / 1000;
    qreal speed = 0.0;
    qreal vx = 0.0;
    qreal vy = 0.0;

    if (m_lastPointerTimestampMs >= 0 && timestampMs > m_lastPointerTimestampMs) {
        const qreal deltaTimeMs = timestampMs - m_lastPointerTimestampMs;
        vx = (position.x() - m_lastPointerPosition.x()) / deltaTimeMs;
        vy = (position.y() - m_lastPointerPosition.y()) / deltaTimeMs;
        speed = std::hypot(vx, vy);
    }

    const qint64 nowMs = m_clock.elapsed();
    if (speed > m_rotationSensitivity) {
        if (m_rotateOnMove) {
            const qreal currentAngle = std::atan2(vy, vx) * DegreesPerRadian + 90.0;
            qreal angleDiff = std::fmod(currentAngle - m_previousAngle, 360.0);
            if (angleDiff > 180.0) {
                angleDiff -= 360.0;
            }
            if (angleDiff < -180.0) {
                angleDiff += 360.0;
            }

            m_accumulatedRotation += angleDiff;
            m_rotation.set(m_accumulatedRotation);
            m_previousAngle = currentAngle;

            if (m_rotateResetOnStop) {
                m_rotationResetDeadlineMs = nowMs + MovementResetDelayMs;
            }
        } else {
            m_rotation.set(0.0);
            m_accumulatedRotation = 0.0;
            m_previousAngle = 0.0;
        }

        if (!m_leftButtonDown) {
            m_scale.set(0.95);
            m_scaleResetDeadlineMs = nowMs + MovementResetDelayMs;
        }
    }

    const bool leftDown = buttons.testFlag(Qt::LeftButton);
    if (leftDown && !m_leftButtonDown) {
        m_scale.set(0.7 * m_extraScale);
        m_scaleResetDeadlineMs = -1;
        spawnSparks();
    } else if (!leftDown && m_leftButtonDown) {
        m_scale.set(1.0);
        m_scaleResetDeadlineMs = -1;
    }
    m_leftButtonDown = leftDown;

    m_lastPointerPosition = position;
    m_lastPointerTimestampMs = timestampMs;
    startAnimation();
}

void SmoothCursorEffect::spawnSparks()
{
    if (!m_cursorRoot || m_sparkCount <= 0) {
        return;
    }

    if (m_sparkImage.isNull()) {
        m_sparkImage = makeSparkImage();
    }

    const qreal startX = m_x.value;
    const qreal startY = m_y.value;
    const qint64 nowMs = m_clock.elapsed();

    for (int i = 0; i < m_sparkCount; ++i) {
        const qreal angle = (2.0 * Pi * i) / m_sparkCount;
        Spark spark;
        spark.item = std::make_unique<ImageItem>(effects->scene()->overlayItem());
        spark.item->setImage(m_sparkImage);
        spark.item->setZ(SparkZ);
        spark.item->setSize(QSizeF(m_sparkSize, 2.0));
        spark.item->setPosition(QPointF(startX, startY - 1.0));
        spark.item->setTransform(QTransform().rotate(angle * DegreesPerRadian));
        spark.angle = angle;
        spark.startX = startX;
        spark.startY = startY;
        spark.startTimeMs = nowMs;
        m_sparks.push_back(std::move(spark));
    }
}

void SmoothCursorEffect::startAnimation()
{
    if (!m_ready || m_tickTimer.isActive()) {
        return;
    }
    m_lastFrameTimeMs = m_clock.elapsed();
    m_tickTimer.start();
}

void SmoothCursorEffect::tick()
{
    if (!m_ready || !m_cursorRoot) {
        m_tickTimer.stop();
        return;
    }

    const qint64 nowMs = m_clock.elapsed();
    qreal dt = 1.0 / 60.0;
    if (m_lastFrameTimeMs >= 0) {
        dt = (nowMs - m_lastFrameTimeMs) / 1000.0;
    }
    // Keep the upstream extension's long-stall fallback.
    if (dt > 0.1 || dt <= 0.0) {
        dt = 0.016;
    }
    m_lastFrameTimeMs = nowMs;

    if (m_rotateResetOnStop && m_rotationResetDeadlineMs >= 0 && nowMs >= m_rotationResetDeadlineMs) {
        const qreal nearestUpright = std::round(m_accumulatedRotation / 360.0) * 360.0;
        m_rotation.set(nearestUpright);
        m_accumulatedRotation = nearestUpright;
        m_previousAngle = std::fmod(nearestUpright, 360.0);
        m_rotationResetDeadlineMs = -1;
    }

    if (m_scaleResetDeadlineMs >= 0 && nowMs >= m_scaleResetDeadlineMs) {
        if (!m_leftButtonDown) {
            m_scale.set(1.0);
        }
        m_scaleResetDeadlineMs = -1;
    }

    m_x.update(dt);
    m_y.update(dt);
    m_rotation.update(dt);
    m_scale.update(dt);

    updateCursorItem();
    updateSparks(nowMs);

    if (!animationsRunning()) {
        m_x.settle();
        m_y.settle();
        m_rotation.settle();
        m_scale.settle();
        updateCursorItem();
        m_lastFrameTimeMs = -1;
        m_tickTimer.stop();
    }
}

void SmoothCursorEffect::updateCursorItem()
{
    if (!m_cursorRoot) {
        return;
    }

    m_cursorRoot->setPosition(QPointF(m_x.value, m_y.value));
    QTransform transform;
    transform.rotate(m_rotation.value);
    transform.scale(m_scale.value, m_scale.value);
    m_cursorRoot->setTransform(transform);
}

void SmoothCursorEffect::updateSparks(qint64 nowMs)
{
    auto it = m_sparks.begin();
    while (it != m_sparks.end()) {
        const qint64 elapsed = nowMs - it->startTimeMs;
        if (elapsed >= m_sparkDurationMs) {
            it = m_sparks.erase(it);
            continue;
        }

        const qreal progress = std::clamp<qreal>(
            static_cast<qreal>(elapsed) / m_sparkDurationMs,
            0.0,
            1.0
        );
        const qreal eased = progress * (2.0 - progress);
        const qreal distance = eased * m_sparkRadius;
        const qreal lineLength = std::max<qreal>(0.0, m_sparkSize * (1.0 - eased));

        const qreal x = it->startX + distance * std::cos(it->angle);
        const qreal y = it->startY + distance * std::sin(it->angle);

        it->item->setPosition(QPointF(x, y - 1.0));
        it->item->setSize(QSizeF(lineLength, 2.0));
        it->item->setOpacity(1.0 - eased);
        ++it;
    }
}

bool SmoothCursorEffect::animationsRunning() const
{
    return m_x.moving() || m_y.moving() || m_rotation.moving() || m_scale.moving()
        || !m_sparks.empty() || m_rotationResetDeadlineMs >= 0 || m_scaleResetDeadlineMs >= 0;
}

} // namespace KWin