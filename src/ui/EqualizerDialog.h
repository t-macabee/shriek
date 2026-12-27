#pragma once

#include <QDialog>

#include <array>

class QAbstractButton;
class QLabel;
class QSlider;
class QTimer;
class QWidget;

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
    void updateVisualState();
    void updateValueLabel(QLabel *label, int sliderValue);
    void emitEqualizerChanged();
    void resetEqualizer();

    QAbstractButton *m_enableToggle = nullptr;
    QLabel *m_statusBadge = nullptr;
    QWidget *m_rackPanel = nullptr;
    QSlider *m_preampSlider = nullptr;
    QLabel *m_preampValueLabel = nullptr;
    std::array<QSlider *, 10> m_bandSliders{};
    std::array<QLabel *, 10> m_bandValueLabels{};
    QTimer *m_emitTimer = nullptr;
};
