/*
    SPDX-License-Identifier: GPL-3.0-or-later
    Smooth Cursor configuration module for KDE Plasma 6.
*/

#include <KCModule>
#include <KAbstractConfigModule>
#include <KColorButton>
#include <KConfigDialogManager>
#include <KConfigSkeleton>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QCheckBox>
#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDebug>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

namespace
{

QWidget *makeIntegerSlider(QWidget *parent, const QString &key, int minimum, int maximum, int initialValue, const QString &suffix = {})
{
    auto *container = new QWidget(parent);
    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *slider = new QSlider(Qt::Horizontal, container);
    slider->setObjectName(QStringLiteral("slider_") + key);
    slider->setRange(minimum, maximum);
    slider->setValue(initialValue);
    slider->setTracking(true);

    auto *spinBox = new QSpinBox(container);
    spinBox->setObjectName(QStringLiteral("kcfg_") + key);
    spinBox->setRange(minimum, maximum);
    spinBox->setValue(initialValue);
    spinBox->setSuffix(suffix);
    spinBox->setMinimumWidth(88);

    QObject::connect(slider, &QSlider::valueChanged, spinBox, &QSpinBox::setValue);
    QObject::connect(spinBox, &QSpinBox::valueChanged, slider, &QSlider::setValue);

    layout->addWidget(slider, 1);
    layout->addWidget(spinBox);
    return container;
}

QSpinBox *makeIntegerSpinBox(QWidget *parent, const QString &key, int minimum, int maximum, int initialValue, const QString &suffix = {})
{
    auto *spinBox = new QSpinBox(parent);
    spinBox->setObjectName(QStringLiteral("kcfg_") + key);
    spinBox->setRange(minimum, maximum);
    spinBox->setValue(initialValue);
    spinBox->setSuffix(suffix);
    spinBox->setMinimumWidth(110);
    return spinBox;
}

QDoubleSpinBox *makeDoubleSpinBox(QWidget *parent, const QString &key, double minimum, double maximum, double step, int decimals, double initialValue)
{
    auto *spinBox = new QDoubleSpinBox(parent);
    spinBox->setObjectName(QStringLiteral("kcfg_") + key);
    spinBox->setRange(minimum, maximum);
    spinBox->setSingleStep(step);
    spinBox->setDecimals(decimals);
    spinBox->setValue(initialValue);
    spinBox->setMinimumWidth(110);
    return spinBox;
}

QCheckBox *makeCheckBox(QWidget *parent, const QString &key, const QString &label)
{
    auto *checkBox = new QCheckBox(label, parent);
    checkBox->setObjectName(QStringLiteral("kcfg_") + key);
    return checkBox;
}

} // namespace

class SmoothCursorConfig final : public KCModule
{
    Q_OBJECT

public:
    explicit SmoothCursorConfig(QObject *parent, const KPluginMetaData &data) : KCModule(parent, data)
    {
        setButtons(KAbstractConfigModule::Apply | KAbstractConfigModule::Default);
        setDefaultsIndicatorsVisible(true);

        m_config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
        m_settings = new KConfigSkeleton(m_config, this);
        m_settings->setCurrentGroup(QStringLiteral("Effect-smoothcursor"));

        m_settings->addItemBool(QStringLiteral("HideNativeCursor"), m_hideNativeCursor, false);
        m_settings->addItemInt(QStringLiteral("CursorSize"), m_cursorSize, 50);
        m_settings->addItemDouble(QStringLiteral("ExtraScale"), m_extraScale, 1.0);
        m_settings->addItemString(QStringLiteral("CustomCursorPath"), m_customCursorPath, QString());

        m_settings->addItemBool(QStringLiteral("RotateOnMove"), m_rotateOnMove, true);
        m_settings->addItemBool(QStringLiteral("RotateResetOnStop"), m_rotateResetOnStop, false);
        m_settings->addItemDouble(QStringLiteral("RotationSensitivity"), m_rotationSensitivity, 0.15);

        m_settings->addItemInt(QStringLiteral("SpringStiffness"), m_springStiffness, 400);
        m_settings->addItemInt(QStringLiteral("SpringDamping"), m_springDamping, 45);
        m_settings->addItemInt(QStringLiteral("SpringMass"), m_springMass, 1);
        m_settings->addItemInt(QStringLiteral("BounceStiffness"), m_bounceStiffness, 500);
        m_settings->addItemInt(QStringLiteral("BounceDamping"), m_bounceDamping, 25);
        m_settings->addItemInt(QStringLiteral("BounceMass"), m_bounceMass, 1);

        m_settings->addItemInt(QStringLiteral("SparkCount"), m_sparkCount, 8);
        m_settings->addItemColor(QStringLiteral("SparkColor"), m_sparkColor, QColor(QStringLiteral("#ffffff")));
        m_settings->addItemInt(QStringLiteral("SparkSize"), m_sparkSize, 25);
        m_settings->addItemInt(QStringLiteral("SparkRadius"), m_sparkRadius, 45);
        m_settings->addItemInt(QStringLiteral("SparkDuration"), m_sparkDuration, 400);

        buildUi();
        m_configManager = addConfig(m_settings, widget());
        m_configManager->setDefaultsIndicatorsVisible(true);
        connect(m_configManager, &KConfigDialogManager::widgetModified, this, [this] {
            setNeedsSave(true);
            setRepresentsDefaults(m_configManager->isDefault());
        });

        load();
    }

    void load() override
    {
        m_config->reparseConfiguration();
        m_settings->load();
        m_configManager->updateWidgets();
        setNeedsSave(false);
        setRepresentsDefaults(m_settings->isDefaults());
    }

    void save() override
    {
        // Refresh the shared kwinrc object before writing, then flush it before
        // asking the running compositor to reload the effect configuration.
        m_config->reparseConfiguration();
        m_configManager->updateSettings();
        if (!m_settings->save()) {
            qWarning("Smooth Cursor: failed to save kwinrc settings.");
            setNeedsSave(true);
            return;
        }
        m_config->sync();

        QDBusMessage message = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.KWin"),
            QStringLiteral("/Effects"),
            QStringLiteral("org.kde.kwin.Effects"),
            QStringLiteral("reconfigureEffect"));
        message.setArguments({QStringLiteral("smoothcursor")});
        QDBusConnection::sessionBus().asyncCall(message);

        setNeedsSave(false);
        setRepresentsDefaults(m_settings->isDefaults());
    }

    void defaults() override
    {
        m_config->reparseConfiguration();
        m_settings->setDefaults();
        m_configManager->updateWidgetsDefault();
        setNeedsSave(true);
        setRepresentsDefaults(true);
    }

private:
    void buildUi()
    {
        auto *rootLayout = new QVBoxLayout(widget());
        rootLayout->setContentsMargins(0, 0, 0, 0);

        auto *scrollArea = new QScrollArea(widget());
        scrollArea->setWidgetResizable(true);
        scrollArea->setFrameShape(QFrame::NoFrame);

        auto *content = new QWidget(scrollArea);
        auto *contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(8, 8, 8, 8);
        contentLayout->setSpacing(12);

        auto *generalGroup = new QGroupBox(tr("General and Cursor"), content);
        auto *generalForm = new QFormLayout(generalGroup);
        generalForm->addRow(makeCheckBox(generalGroup, QStringLiteral("HideNativeCursor"), tr("Hide the native cursor")));
        generalForm->addRow(tr("Cursor size:"), makeIntegerSlider(generalGroup, QStringLiteral("CursorSize"), 20, 200, 50, tr(" px")));
        generalForm->addRow(tr("Extra scale:"), makeDoubleSpinBox(generalGroup, QStringLiteral("ExtraScale"), 0.0, 2.0, 0.05, 2, 1.0));

        auto *cursorPathRow = new QWidget(generalGroup);
        auto *cursorPathLayout = new QHBoxLayout(cursorPathRow);
        cursorPathLayout->setContentsMargins(0, 0, 0, 0);
        auto *cursorPathEdit = new QLineEdit(cursorPathRow);
        cursorPathEdit->setObjectName(QStringLiteral("kcfg_CustomCursorPath"));
        cursorPathEdit->setClearButtonEnabled(true);
        auto *browseButton = new QPushButton(tr("Browse…"), cursorPathRow);
        cursorPathLayout->addWidget(cursorPathEdit, 1);
        cursorPathLayout->addWidget(browseButton);
        connect(browseButton, &QPushButton::clicked, this, [this, cursorPathEdit] {
            const QString selectedPath = QFileDialog::getOpenFileName(
                widget(),
                tr("Select a Cursor Image"),
                cursorPathEdit->text(),
                tr("Cursor images (*.svg *.png);;All files (*)"));
            if (!selectedPath.isEmpty()) {
                cursorPathEdit->setText(selectedPath);
            }
        });
        generalForm->addRow(tr("Custom cursor image:"), cursorPathRow);
        contentLayout->addWidget(generalGroup);

        auto *movementGroup = new QGroupBox(tr("Movement and Rotation"), content);
        auto *movementForm = new QFormLayout(movementGroup);
        movementForm->addRow(makeCheckBox(movementGroup, QStringLiteral("RotateOnMove"), tr("Rotate cursor while moving")));
        movementForm->addRow(makeCheckBox(movementGroup, QStringLiteral("RotateResetOnStop"), tr("Reset rotation after movement stops")));
        movementForm->addRow(tr("Rotation sensitivity:"), makeDoubleSpinBox(movementGroup, QStringLiteral("RotationSensitivity"), 0.01, 10.0, 0.05, 2, 0.15));
        contentLayout->addWidget(movementGroup);

        auto *positionSpringGroup = new QGroupBox(tr("Position Spring"), content);
        auto *positionSpringForm = new QFormLayout(positionSpringGroup);
        positionSpringForm->addRow(tr("Stiffness:"), makeIntegerSlider(positionSpringGroup, QStringLiteral("SpringStiffness"), 0, 5000, 400));
        positionSpringForm->addRow(tr("Damping:"), makeIntegerSlider(positionSpringGroup, QStringLiteral("SpringDamping"), 0, 2000, 45));
        positionSpringForm->addRow(tr("Mass:"), makeIntegerSpinBox(positionSpringGroup, QStringLiteral("SpringMass"), 1, 500, 1));
        contentLayout->addWidget(positionSpringGroup);

        auto *bounceGroup = new QGroupBox(tr("Click Bounce Spring"), content);
        auto *bounceForm = new QFormLayout(bounceGroup);
        bounceForm->addRow(tr("Stiffness:"), makeIntegerSlider(bounceGroup, QStringLiteral("BounceStiffness"), 0, 5000, 500));
        bounceForm->addRow(tr("Damping:"), makeIntegerSlider(bounceGroup, QStringLiteral("BounceDamping"), 0, 2000, 25));
        bounceForm->addRow(tr("Mass:"), makeIntegerSpinBox(bounceGroup, QStringLiteral("BounceMass"), 1, 500, 1));
        contentLayout->addWidget(bounceGroup);

        auto *sparksGroup = new QGroupBox(tr("Click Sparks"), content);
        auto *sparksForm = new QFormLayout(sparksGroup);
        sparksForm->addRow(tr("Count:"), makeIntegerSlider(sparksGroup, QStringLiteral("SparkCount"), 0, 30, 8));
        auto *sparkColor = new KColorButton(QColor(QStringLiteral("#ffffff")), sparksGroup);
        sparkColor->setObjectName(QStringLiteral("kcfg_SparkColor"));
        sparkColor->setDefaultColor(Qt::white);
        sparksForm->addRow(tr("Color:"), sparkColor);
        sparksForm->addRow(tr("Size:"), makeIntegerSlider(sparksGroup, QStringLiteral("SparkSize"), 1, 100, 25, tr(" px")));
        sparksForm->addRow(tr("Radius:"), makeIntegerSlider(sparksGroup, QStringLiteral("SparkRadius"), 1, 500, 45, tr(" px")));
        sparksForm->addRow(tr("Duration:"), makeIntegerSpinBox(sparksGroup, QStringLiteral("SparkDuration"), 50, 5000, 400, tr(" ms")));
        contentLayout->addWidget(sparksGroup);

        contentLayout->addStretch(1);
        scrollArea->setWidget(content);
        rootLayout->addWidget(scrollArea);
    }

    KSharedConfig::Ptr m_config;
    KConfigSkeleton *m_settings = nullptr;
    KConfigDialogManager *m_configManager = nullptr;

    bool m_hideNativeCursor = false;
    int m_cursorSize = 50;
    double m_extraScale = 1.0;
    QString m_customCursorPath;

    bool m_rotateOnMove = true;
    bool m_rotateResetOnStop = false;
    double m_rotationSensitivity = 0.15;

    int m_springStiffness = 400;
    int m_springDamping = 45;
    int m_springMass = 1;
    int m_bounceStiffness = 500;
    int m_bounceDamping = 25;
    int m_bounceMass = 1;

    int m_sparkCount = 8;
    QColor m_sparkColor = Qt::white;
    int m_sparkSize = 25;
    int m_sparkRadius = 45;
    int m_sparkDuration = 400;
};

K_PLUGIN_CLASS_WITH_JSON(SmoothCursorConfig, "smoothcursor_config.json")

#include "smoothcursorconfig.moc"
