#pragma once

#include <QDialog>

#include <array>

class QCheckBox;
class QLabel;
class QSlider;
class QTimer;

class EqualizerDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit EqualizerDialog(bool enabled,
                             double preampDb,
                             const std::array<double, 10> &gainsDb,
                             QWidget *parent = nullptr);

signals:
    void equalizerChanged(bool enabled, double preampDb, const std::array<double, 10> &gainsDb);

private:
    void updateValueLabel(QLabel *label, int sliderValue);
    void emitEqualizerChanged();
    void resetEqualizer();

    QCheckBox *m_enableCheck = nullptr;
    QSlider *m_preampSlider = nullptr;
    QLabel *m_preampValueLabel = nullptr;
    std::array<QSlider *, 10> m_bandSliders{};
    std::array<QLabel *, 10> m_bandValueLabels{};
    QTimer *m_emitTimer = nullptr;
};
