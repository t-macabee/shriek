#include "ui/EqualizerDialog.h"

#include <QAbstractButton>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kCapWidth = 26;
constexpr int kCapHeight = 14;
constexpr int kTrackPad = kCapHeight / 2 + 2;

int sliderValueForDb(double db)
{
    return static_cast<int>(std::lround(std::clamp(db, -12.0, 12.0) * 2.0));
}

QString formatDb(int sliderValue)
{
    const double db = sliderValue / 2.0;
    if (sliderValue == 0)
        return QStringLiteral("0.0");
    if (db > 0.0)
        return QStringLiteral("+") + QString::number(db, 'f', 1);
    return QString::number(db, 'f', 1);
}

QFont makeMonoFont(qreal pointSize, QFont::Weight weight = QFont::Normal)
{
    QFont font;
    font.setFamilies({QStringLiteral("JetBrains Mono"), QStringLiteral("Liberation Mono"), QStringLiteral("Monospace")});
    font.setPointSizeF(pointSize);
    font.setWeight(weight);
    return font;
}

class PowerToggle final : public QAbstractButton
{
public:
    explicit PowerToggle(QWidget *parent = nullptr)
        : QAbstractButton(parent)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(44, 24);
        setToolTip(tr("Toggle Equalizer"));
        setAccessibleName(tr("Enable Equalizer"));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool on = isChecked();
        const bool hovered = underMouse();
        const QRectF track(1.0, 1.0, width() - 2.0, height() - 2.0);

        if (on) {
            painter.setPen(QPen(QColor(hovered ? QStringLiteral("#f08062")
                                               : QStringLiteral("#e06c4e")), 1.0));
            painter.setBrush(QColor(hovered ? QStringLiteral("#e87556")
                                            : QStringLiteral("#e06c4e")));
        } else {
            painter.setPen(QPen(QColor(hovered ? QStringLiteral("#464f61")
                                               : QStringLiteral("#313847")), 1.0));
            painter.setBrush(QColor(hovered ? QStringLiteral("#232833")
                                            : QStringLiteral("#1c2029")));
        }
        painter.drawRoundedRect(track, track.height() / 2.0, track.height() / 2.0);

        const qreal knobSize = 18.0;
        const qreal knobX = on ? (width() - knobSize - 3.0) : 3.0;
        const qreal knobY = (height() - knobSize) / 2.0;

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 70));
        painter.drawEllipse(QRectF(knobX, knobY + 1.0, knobSize, knobSize));

        painter.setBrush(QColor(on ? QStringLiteral("#f8f9fc")
                                   : QStringLiteral("#8891a3")));
        painter.drawEllipse(QRectF(knobX, knobY, knobSize, knobSize));
    }
};

class FaderSlider final : public QSlider
{
public:
    explicit FaderSlider(QWidget *parent = nullptr)
        : QSlider(Qt::Vertical, parent)
    {
        setRange(-24, 24);
        setSingleStep(1);
        setPageStep(2);
        setFixedWidth(kCapWidth + 10);
        setMinimumHeight(172);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
    }

    void setActiveVisual(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        update();
    }

    qreal centerYForValue(int val) const
    {
        const qreal usable = std::max(1, height() - 2 * kTrackPad);
        const qreal t = (maximum() - val) / static_cast<qreal>(maximum() - minimum());
        return kTrackPad + t * usable;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const qreal cx = width() / 2.0;
        const qreal trackTop = kTrackPad;
        const qreal trackBottom = height() - kTrackPad;
        const qreal trackH = std::max(1.0, trackBottom - trackTop);
        const qreal zeroY = centerYForValue(0);
        const qreal handleY = centerYForValue(value());

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(QStringLiteral("#1f242e")));
        painter.drawRoundedRect(QRectF(cx - 2.0, trackTop, 4.0, trackH), 2.0, 2.0);

        painter.setBrush(QColor(QStringLiteral("#313847")));
        painter.drawRect(QRectF(cx - 6.0, zeroY - 0.5, 12.0, 1.0));

        if (value() != 0) {
            const qreal fillTop = std::min(zeroY, handleY);
            const qreal fillH = std::abs(handleY - zeroY);
            painter.setBrush(QColor(m_active ? QStringLiteral("#e06c4e")
                                             : QStringLiteral("#4c5568")));
            painter.drawRoundedRect(QRectF(cx - 2.0, fillTop, 4.0, fillH), 2.0, 2.0);
        }

        const QRectF cap(cx - kCapWidth / 2.0, handleY - kCapHeight / 2.0, kCapWidth, kCapHeight);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 90));
        painter.drawRoundedRect(cap.translated(0.0, 2.0), 4.0, 4.0);

        QLinearGradient grad(cap.topLeft(), cap.bottomLeft());
        if (m_hovered || isSliderDown()) {
            grad.setColorAt(0.0, QColor(QStringLiteral("#3a4252")));
            grad.setColorAt(1.0, QColor(QStringLiteral("#232833")));
        } else {
            grad.setColorAt(0.0, QColor(QStringLiteral("#313846")));
            grad.setColorAt(1.0, QColor(QStringLiteral("#1d222c")));
        }
        painter.setBrush(grad);
        painter.setPen(QPen(QColor(m_active && value() != 0
                                       ? QStringLiteral("#e06c4e")
                                       : (m_hovered ? QStringLiteral("#566075")
                                                    : QStringLiteral("#3d4556"))), 1.0));
        painter.drawRoundedRect(cap, 4.0, 4.0);

        const qreal grooveW = 14.0;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(m_active && value() != 0
                                    ? QStringLiteral("#e06c4e")
                                    : (m_active ? QStringLiteral("#c8ceda")
                                                : QStringLiteral("#555e70"))));
        painter.drawRoundedRect(QRectF(cx - grooveW / 2.0, handleY - 1.0, grooveW, 2.0), 1.0, 1.0);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            setSliderDown(true);
            setValue(valueForY(event->position().y()));
            event->accept();
            return;
        }
        QSlider::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (isSliderDown()) {
            setValue(valueForY(event->position().y()));
            event->accept();
            return;
        }
        QSlider::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            setSliderDown(false);
            event->accept();
            return;
        }
        QSlider::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            setValue(0);
            event->accept();
            return;
        }
        QSlider::mouseDoubleClickEvent(event);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        const int delta = event->angleDelta().y();
        if (delta != 0)
            setValue(value() + (delta > 0 ? 1 : -1));
        event->accept();
    }

    void enterEvent(QEnterEvent *event) override
    {
        m_hovered = true;
        update();
        QSlider::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hovered = false;
        update();
        QSlider::leaveEvent(event);
    }

private:
    int valueForY(qreal y) const
    {
        const qreal usable = std::max(1, height() - 2 * kTrackPad);
        const qreal t = std::clamp((y - kTrackPad) / usable, 0.0, 1.0);
        const int raw = static_cast<int>(std::lround(maximum() - t * (maximum() - minimum())));
        return std::clamp(raw, minimum(), maximum());
    }

    bool m_active = false;
    bool m_hovered = false;
};

class EqRackPanel final : public QFrame
{
public:
    explicit EqRackPanel(QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setObjectName(QStringLiteral("eqRackPanel"));
    }

    void setBandSliders(const std::array<FaderSlider *, 10> &sliders)
    {
        m_sliders = sliders;
        update();
    }

    void setActiveVisual(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QFrame::paintEvent(event);
        if (!m_sliders[0])
            return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const FaderSlider *first = m_sliders[0];
        const FaderSlider *last = m_sliders[9];
        const qreal leftX = first->mapTo(this, QPoint(0, 0)).x() - 10.0;
        const qreal rightX = last->mapTo(this, QPoint(last->width(), 0)).x() + 10.0;
        const int levels[5] = {24, 12, 0, -12, -24};
        const QFont scaleFont = makeMonoFont(7.25, QFont::Normal);
        painter.setFont(scaleFont);

        for (const int level : levels) {
            const qreal y = first->mapTo(this, QPoint(0, 0)).y() + first->centerYForValue(level);
            const bool isZero = (level == 0);
            QPen pen(QColor(isZero ? QStringLiteral("#2c3342")
                                   : QStringLiteral("#1b2029")),
                     isZero ? 1.0 : 1.0,
                     isZero ? Qt::SolidLine : Qt::DotLine);
            painter.setPen(pen);
            painter.drawLine(QPointF(leftX, y), QPointF(rightX, y));

            if (level == 24 || level == 0 || level == -24) {
                const QString label = level == 24 ? QStringLiteral("+12")
                    : (level == 0 ? QStringLiteral("0") : QStringLiteral("-12"));
                painter.setPen(QColor(QStringLiteral("#4c5568")));
                painter.drawText(QRectF(8.0, y - 8.0, 26.0, 16.0),
                                 Qt::AlignRight | Qt::AlignVCenter,
                                 label);
            }
        }

        std::array<QPointF, 10> pts{};
        for (int i = 0; i < 10; ++i) {
            const FaderSlider *slider = m_sliders[static_cast<size_t>(i)];
            const QPoint origin = slider->mapTo(this, QPoint(0, 0));
            pts[static_cast<size_t>(i)] = QPointF(origin.x() + slider->width() / 2.0,
                                                  origin.y() + slider->centerYForValue(slider->value()));
        }

        const qreal zeroY = first->mapTo(this, QPoint(0, 0)).y() + first->centerYForValue(0);

        QPainterPath curve;
        curve.moveTo(pts[0]);
        for (int i = 0; i < 9; ++i) {
            const QPointF p0 = pts[static_cast<size_t>(i)];
            const QPointF p1 = pts[static_cast<size_t>(i + 1)];
            const qreal midX = (p0.x() + p1.x()) / 2.0;
            curve.cubicTo(QPointF(midX, p0.y()), QPointF(midX, p1.y()), p1);
        }

        QPainterPath fillPath = curve;
        fillPath.lineTo(pts[9].x(), zeroY);
        fillPath.lineTo(pts[0].x(), zeroY);
        fillPath.closeSubpath();

        painter.setPen(Qt::NoPen);
        painter.setBrush(m_active ? QColor(224, 108, 78, 30) : QColor(110, 120, 140, 22));
        painter.drawPath(fillPath);

        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(m_active ? QColor(224, 108, 78, 170)
                                     : QColor(110, 120, 140, 110),
                            1.8,
                            Qt::SolidLine,
                            Qt::RoundCap,
                            Qt::RoundJoin));
        painter.drawPath(curve);
    }

private:
    std::array<FaderSlider *, 10> m_sliders{};
    bool m_active = false;
};

}

EqualizerDialog::EqualizerDialog(bool enabled,
                                 double preampDb,
                                 const std::array<double, 10> &gainsDb,
                                 QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("equalizerDialog"));
    setWindowTitle(tr("Equalizer"));
    setFixedSize(700, 382);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *headerRow = new QHBoxLayout;
    headerRow->setSpacing(10);

    auto *titleStack = new QVBoxLayout;
    titleStack->setSpacing(1);

    auto *titleLabel = new QLabel(QStringLiteral("EQUALIZER"), this);
    titleLabel->setObjectName(QStringLiteral("eqTitleLabel"));
    auto *subtitleLabel = new QLabel(tr("10-band octave  \u00b7  double-click a fader to zero"), this);
    subtitleLabel->setObjectName(QStringLiteral("eqSubtitleLabel"));
    titleStack->addWidget(titleLabel);
    titleStack->addWidget(subtitleLabel);

    headerRow->addLayout(titleStack);
    headerRow->addStretch();

    m_statusBadge = new QLabel(this);
    m_statusBadge->setObjectName(QStringLiteral("eqStatusBadge"));
    headerRow->addWidget(m_statusBadge, 0, Qt::AlignVCenter);

    m_enableToggle = new PowerToggle(this);
    m_enableToggle->setChecked(enabled);
    headerRow->addWidget(m_enableToggle, 0, Qt::AlignVCenter);
    layout->addLayout(headerRow);

    auto *racksRow = new QHBoxLayout;
    racksRow->setSpacing(12);

    auto *preampPanel = new QFrame(this);
    preampPanel->setObjectName(QStringLiteral("eqPreampPanel"));
    preampPanel->setFixedWidth(82);
    auto *preampColumn = new QVBoxLayout(preampPanel);
    preampColumn->setContentsMargins(10, 14, 10, 12);
    preampColumn->setSpacing(6);

    m_preampValueLabel = new QLabel(formatDb(sliderValueForDb(preampDb)), preampPanel);
    m_preampValueLabel->setObjectName(QStringLiteral("eqValueLabel"));
    m_preampValueLabel->setAlignment(Qt::AlignCenter);

    auto *preampSlider = new FaderSlider(preampPanel);
    preampSlider->setValue(sliderValueForDb(preampDb));
    preampSlider->setToolTip(tr("Preamp (double-click to zero)"));
    preampSlider->setAccessibleName(tr("Preamp"));
    m_preampSlider = preampSlider;

    auto *preampLabel = new QLabel(QStringLiteral("PRE"), preampPanel);
    preampLabel->setObjectName(QStringLiteral("eqFreqLabel"));
    preampLabel->setAlignment(Qt::AlignCenter);

    preampColumn->addWidget(m_preampValueLabel, 0, Qt::AlignHCenter);
    preampColumn->addWidget(m_preampSlider, 1, Qt::AlignHCenter);
    preampColumn->addWidget(preampLabel, 0, Qt::AlignHCenter);
    racksRow->addWidget(preampPanel);

    auto *rackPanel = new EqRackPanel(this);
    m_rackPanel = rackPanel;
    auto *bandsLayout = new QHBoxLayout(rackPanel);
    bandsLayout->setContentsMargins(40, 14, 16, 12);
    bandsLayout->setSpacing(6);

    static const std::array<const char *, 10> kBandLabels = {
        "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"
    };

    std::array<FaderSlider *, 10> faderPtrs{};
    for (int i = 0; i < 10; ++i) {
        const size_t index = static_cast<size_t>(i);
        auto *column = new QVBoxLayout;
        column->setSpacing(6);

        auto *valueLabel = new QLabel(formatDb(sliderValueForDb(gainsDb[index])), rackPanel);
        valueLabel->setObjectName(QStringLiteral("eqValueLabel"));
        valueLabel->setAlignment(Qt::AlignCenter);
        valueLabel->setMinimumWidth(38);

        auto *slider = new FaderSlider(rackPanel);
        slider->setValue(sliderValueForDb(gainsDb[index]));
        const QString bandLabel = QString::fromLatin1(kBandLabels[index]);
        slider->setToolTip(tr("%1 Hz (double-click to zero)").arg(bandLabel));
        slider->setAccessibleName(tr("Band %1").arg(bandLabel));

        auto *freqLabel = new QLabel(bandLabel, rackPanel);
        freqLabel->setObjectName(QStringLiteral("eqFreqLabel"));
        freqLabel->setAlignment(Qt::AlignCenter);

        column->addWidget(valueLabel, 0, Qt::AlignHCenter);
        column->addWidget(slider, 1, Qt::AlignHCenter);
        column->addWidget(freqLabel, 0, Qt::AlignHCenter);
        bandsLayout->addLayout(column, 1);

        m_bandSliders[index] = slider;
        m_bandValueLabels[index] = valueLabel;
        faderPtrs[index] = slider;
    }
    rackPanel->setBandSliders(faderPtrs);
    racksRow->addWidget(rackPanel, 1);
    layout->addLayout(racksRow, 1);

    auto *footerRow = new QHBoxLayout;
    footerRow->setSpacing(10);

    auto *resetButton = new QPushButton(tr("Reset to Flat"), this);
    resetButton->setObjectName(QStringLiteral("eqResetButton"));

    auto *rangeHint = new QLabel(tr("\u00b112.0 dB  \u00b7  0.5 dB step"), this);
    rangeHint->setObjectName(QStringLiteral("eqRangeHint"));

    auto *doneButton = new QPushButton(tr("Done"), this);
    doneButton->setObjectName(QStringLiteral("eqDoneButton"));
    doneButton->setDefault(true);

    footerRow->addWidget(resetButton);
    footerRow->addWidget(rangeHint);
    footerRow->addStretch();
    footerRow->addWidget(doneButton);
    layout->addLayout(footerRow);

    m_emitTimer = new QTimer(this);
    m_emitTimer->setSingleShot(true);
    m_emitTimer->setInterval(50);

    connect(m_emitTimer, &QTimer::timeout, this, &EqualizerDialog::emitEqualizerChanged);
    connect(doneButton, &QPushButton::clicked, this, &QDialog::accept);

    connect(m_enableToggle, &QAbstractButton::toggled, this, [this]() {
        updateVisualState();
        m_emitTimer->stop();
        emitEqualizerChanged();
    });
    connect(resetButton, &QPushButton::clicked, this, &EqualizerDialog::resetEqualizer);
    connect(m_preampSlider, &QSlider::valueChanged, this, [this](int value) {
        updateValueLabel(m_preampValueLabel, value);
        m_emitTimer->start();
    });
    for (int i = 0; i < 10; ++i) {
        const size_t index = static_cast<size_t>(i);
        connect(m_bandSliders[index], &QSlider::valueChanged, this, [this, index](int value) {
            updateValueLabel(m_bandValueLabels[index], value);
            if (m_rackPanel)
                m_rackPanel->update();
            m_emitTimer->start();
        });
    }
    connect(this, &QDialog::finished, this, [this]() {
        if (m_emitTimer->isActive()) {
            m_emitTimer->stop();
            emitEqualizerChanged();
        }
    });

    updateVisualState();
}

void EqualizerDialog::updateVisualState()
{
    const bool active = m_enableToggle->isChecked();
    m_statusBadge->setText(active ? QStringLiteral("ACTIVE") : QStringLiteral("BYPASS"));
    m_statusBadge->setProperty("active", active);
    m_statusBadge->style()->unpolish(m_statusBadge);
    m_statusBadge->style()->polish(m_statusBadge);

    static_cast<FaderSlider *>(m_preampSlider)->setActiveVisual(active);
    for (QSlider *slider : m_bandSliders)
        static_cast<FaderSlider *>(slider)->setActiveVisual(active);
    static_cast<EqRackPanel *>(m_rackPanel)->setActiveVisual(active);

    updateValueLabel(m_preampValueLabel, m_preampSlider->value());
    for (int i = 0; i < 10; ++i) {
        const size_t index = static_cast<size_t>(i);
        updateValueLabel(m_bandValueLabels[index], m_bandSliders[index]->value());
    }
}

void EqualizerDialog::updateValueLabel(QLabel *label, int sliderValue)
{
    const bool active = m_enableToggle && m_enableToggle->isChecked();
    label->setText(formatDb(sliderValue));
    label->setProperty("highlight", active && sliderValue != 0);
    label->setProperty("bypassed", !active);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

void EqualizerDialog::emitEqualizerChanged()
{
    std::array<double, 10> gains{};
    for (int i = 0; i < 10; ++i)
        gains[static_cast<size_t>(i)] = m_bandSliders[static_cast<size_t>(i)]->value() / 2.0;
    emit equalizerChanged(m_enableToggle->isChecked(), m_preampSlider->value() / 2.0, gains);
}

void EqualizerDialog::resetEqualizer()
{
    {
        const QSignalBlocker blocker(m_preampSlider);
        m_preampSlider->setValue(0);
    }
    updateValueLabel(m_preampValueLabel, 0);

    for (int i = 0; i < 10; ++i) {
        const size_t index = static_cast<size_t>(i);
        {
            const QSignalBlocker blocker(m_bandSliders[index]);
            m_bandSliders[index]->setValue(0);
        }
        updateValueLabel(m_bandValueLabels[index], 0);
    }

    if (m_rackPanel)
        m_rackPanel->update();

    m_emitTimer->stop();
    emitEqualizerChanged();
}
