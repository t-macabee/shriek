#include "ui/EqualizerDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

int sliderValueForDb(double db)
{
    return static_cast<int>(std::lround(std::clamp(db, -12.0, 12.0) * 2.0));
}

QString formatDb(int sliderValue)
{
    const double db = sliderValue / 2.0;
    if (db >= 0.0)
        return QStringLiteral("+") + QString::number(db, 'f', 1);
    return QString::number(db, 'f', 1);
}

}

EqualizerDialog::EqualizerDialog(bool enabled,
                                 double preampDb,
                                 const std::array<double, 10> &gainsDb,
                                 QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("equalizerDialog"));
    setWindowTitle(tr("Equalizer"));
    setFixedSize(560, 290);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(10);

    auto *topRow = new QHBoxLayout;
    topRow->setSpacing(8);

    m_enableCheck = new QCheckBox(tr("Enable Equalizer"), this);
    m_enableCheck->setObjectName(QStringLiteral("enableEqualizerCheck"));
    m_enableCheck->setChecked(enabled);

    auto *resetButton = new QPushButton(tr("Reset"), this);
    resetButton->setObjectName(QStringLiteral("equalizerResetButton"));

    topRow->addWidget(m_enableCheck);
    topRow->addStretch();
    topRow->addWidget(resetButton);
    layout->addLayout(topRow);

    auto *mainRow = new QHBoxLayout;
    mainRow->setSpacing(8);

    auto *preampColumn = new QVBoxLayout;
    preampColumn->setSpacing(4);

    m_preampValueLabel = new QLabel(formatDb(sliderValueForDb(preampDb)), this);
    m_preampValueLabel->setAlignment(Qt::AlignCenter);
    m_preampValueLabel->setFixedWidth(44);

    m_preampSlider = new QSlider(Qt::Vertical, this);
    m_preampSlider->setObjectName(QStringLiteral("preampSlider"));
    m_preampSlider->setRange(-24, 24);
    m_preampSlider->setSingleStep(1);
    m_preampSlider->setPageStep(2);
    m_preampSlider->setValue(sliderValueForDb(preampDb));
    m_preampSlider->setToolTip(tr("Preamp"));
    m_preampSlider->setAccessibleName(tr("Preamp"));

    auto *preampLabel = new QLabel(tr("Pre"), this);
    preampLabel->setAlignment(Qt::AlignCenter);

    preampColumn->addWidget(m_preampValueLabel, 0, Qt::AlignHCenter);
    preampColumn->addWidget(m_preampSlider, 1, Qt::AlignHCenter);
    preampColumn->addWidget(preampLabel, 0, Qt::AlignHCenter);
    mainRow->addLayout(preampColumn);

    auto *separator = new QFrame(this);
    separator->setObjectName(QStringLiteral("equalizerSeparator"));
    separator->setFrameShape(QFrame::VLine);
    separator->setFrameShadow(QFrame::Plain);
    separator->setFixedWidth(1);
    separator->setStyleSheet(QStringLiteral("background: #3a3a3a; border: none;"));
    mainRow->addWidget(separator);

    static const std::array<const char *, 10> kBandLabels = {
        "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"
    };

    for (int i = 0; i < 10; ++i) {
        const size_t index = static_cast<size_t>(i);
        auto *column = new QVBoxLayout;
        column->setSpacing(4);

        auto *valueLabel = new QLabel(formatDb(sliderValueForDb(gainsDb[index])), this);
        valueLabel->setAlignment(Qt::AlignCenter);

        auto *slider = new QSlider(Qt::Vertical, this);
        slider->setRange(-24, 24);
        slider->setSingleStep(1);
        slider->setPageStep(2);
        slider->setValue(sliderValueForDb(gainsDb[index]));
        const QString bandLabel = QString::fromLatin1(kBandLabels[index]);
        slider->setToolTip(tr("%1 Hz").arg(bandLabel));
        slider->setAccessibleName(tr("Band %1").arg(bandLabel));

        auto *freqLabel = new QLabel(bandLabel, this);
        freqLabel->setAlignment(Qt::AlignCenter);

        column->addWidget(valueLabel, 0, Qt::AlignHCenter);
        column->addWidget(slider, 1, Qt::AlignHCenter);
        column->addWidget(freqLabel, 0, Qt::AlignHCenter);
        mainRow->addLayout(column, 1);

        m_bandSliders[index] = slider;
        m_bandValueLabels[index] = valueLabel;
    }
    layout->addLayout(mainRow, 1);

    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    layout->addWidget(buttonBox);

    m_emitTimer = new QTimer(this);
    m_emitTimer->setSingleShot(true);
    m_emitTimer->setInterval(50);

    connect(m_emitTimer, &QTimer::timeout, this, &EqualizerDialog::emitEqualizerChanged);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_enableCheck, &QCheckBox::toggled, this, [this]() {
        m_emitTimer->stop();
        emitEqualizerChanged();
    });
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        resetEqualizer();
    });
    connect(m_preampSlider, &QSlider::valueChanged, this, [this](int value) {
        updateValueLabel(m_preampValueLabel, value);
        m_emitTimer->start();
    });
    for (int i = 0; i < 10; ++i) {
        const size_t index = static_cast<size_t>(i);
        connect(m_bandSliders[index], &QSlider::valueChanged, this, [this, index](int value) {
            updateValueLabel(m_bandValueLabels[index], value);
            m_emitTimer->start();
        });
    }
    connect(this, &QDialog::finished, this, [this]() {
        if (m_emitTimer->isActive()) {
            m_emitTimer->stop();
            emitEqualizerChanged();
        }
    });
}

void EqualizerDialog::updateValueLabel(QLabel *label, int sliderValue)
{
    label->setText(formatDb(sliderValue));
}

void EqualizerDialog::emitEqualizerChanged()
{
    std::array<double, 10> gains{};
    for (int i = 0; i < 10; ++i)
        gains[static_cast<size_t>(i)] = m_bandSliders[static_cast<size_t>(i)]->value() / 2.0;
    emit equalizerChanged(m_enableCheck->isChecked(), m_preampSlider->value() / 2.0, gains);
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

    m_emitTimer->stop();
    emitEqualizerChanged();
}
