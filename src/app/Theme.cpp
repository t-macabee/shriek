#include "app/Theme.h"

#include <QApplication>
#include <QFont>
#include <QWidget>

namespace {

const char *const kStyleSheet = R"QSS(
QMainWindow {
    background: #0d0f12;
}
#topBar {
    background: #0d0f12;
    border-bottom: 1px solid #1d2129;
}
#topMenuButton {
    background: transparent;
    border: none;
    border-radius: 6px;
    color: #c8ceda;
    font-size: 16px;
    padding: 0px 9px;
}
#topMenuButton:hover {
    background: #1b1f27;
    color: #f2f4f8;
}
#topMenuButton:pressed {
    background: #252a34;
}
#topMenuButton::menu-indicator {
    image: none;
    width: 0px;
}
#brandLabel {
    font-family: "Inter Display", "Inter", "Noto Sans", sans-serif;
    font-size: 11px;
    font-weight: 700;
    letter-spacing: 2px;
    color: #e6eaf2;
    padding: 0px 4px;
}
#searchContainer {
    background: #151820;
    border: 1px solid #232833;
    border-radius: 8px;
}
#searchContainer:hover {
    border: 1px solid #303745;
}
#searchScopeButton {
    background: transparent;
    border: none;
    border-radius: 6px;
    color: #b4bccb;
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 11px;
    font-weight: 500;
    padding: 0px 8px;
}
#searchScopeButton:hover {
    background: #1f242e;
    color: #f0f2f7;
}
#searchScopeButton::menu-indicator {
    image: none;
    width: 0px;
}
#searchDivider {
    background: #262c38;
    border: none;
}
#searchInput {
    background: transparent;
    border: none;
    color: #eceff4;
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 12px;
    selection-background-color: #e06c4e;
    selection-color: #0d0f12;
    padding: 0px 6px;
}
#statsLabel {
    font-family: "JetBrains Mono", "Liberation Mono", monospace;
    font-size: 11px;
    color: #6e7688;
    padding-right: 6px;
}
#sidebarView {
    background: #121419;
    color: #c8ceda;
    selection-background-color: transparent;
    border: none;
    outline: none;
    padding: 6px 0px 6px 10px;
}
#sidebarView::item,
#sidebarView::branch {
    background: transparent;
    border: none;
}
#sidebarView::item:hover,
#sidebarView::item:selected,
#sidebarView::branch:hover,
#sidebarView::branch:selected {
    background: transparent;
}
#mainSplitter::handle {
    background: #1d2129;
}
#trackListView, #playlistView {
    background: #16191f;
    color: #eceff4;
    border: none;
    outline: none;
}
#playlistView {
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 12px;
    padding: 10px 18px;
}
#playlistView::item {
    padding: 0px 14px;
    border-radius: 6px;
    border-bottom: 1px solid #1e222b;
}
#playlistView::item:hover {
    background: #1d212a;
}
#playlistView::item:selected {
    background: #252a35;
    color: #f5f7fa;
}
#sidebarView QScrollBar:vertical,
#trackListView QScrollBar:vertical,
#playlistView QScrollBar:vertical {
    background: transparent;
    width: 7px;
    margin: 4px 2px;
    border: none;
}
#sidebarView QScrollBar::handle:vertical,
#trackListView QScrollBar::handle:vertical,
#playlistView QScrollBar::handle:vertical {
    background: #3a4152;
    min-height: 30px;
    border-radius: 3px;
    border: none;
}
#sidebarView QScrollBar::handle:vertical:hover,
#trackListView QScrollBar::handle:vertical:hover,
#playlistView QScrollBar::handle:vertical:hover {
    background: #485163;
}
#sidebarView QScrollBar::add-line:vertical,
#sidebarView QScrollBar::sub-line:vertical,
#trackListView QScrollBar::add-line:vertical,
#trackListView QScrollBar::sub-line:vertical,
#playlistView QScrollBar::add-line:vertical,
#playlistView QScrollBar::sub-line:vertical {
    height: 0px;
    border: none;
    background: none;
}
#sidebarView QScrollBar::add-page:vertical,
#sidebarView QScrollBar::sub-page:vertical,
#trackListView QScrollBar::add-page:vertical,
#trackListView QScrollBar::sub-page:vertical,
#playlistView QScrollBar::add-page:vertical,
#playlistView QScrollBar::sub-page:vertical {
    background: none;
}
#transportBar {
    background: #0d0f12;
    border-top: 1px solid #1d2129;
}
#transportBar QPushButton {
    background: transparent;
    border: none;
    border-radius: 6px;
}
#transportBar QPushButton:hover {
    background: #1b1f27;
}
#transportBar QPushButton:pressed {
    background: #252a34;
}
#transportBar QPushButton:checked {
    background: rgba(224, 108, 78, 36);
}
#transportBar #playPauseButton {
    background: #e06c4e;
    border: none;
    border-radius: 20px;
}
#transportBar #playPauseButton:hover {
    background: #ec7b5d;
}
#transportBar #playPauseButton:pressed {
    background: #cf5d40;
}
#timeLabel {
    font-family: "JetBrains Mono", "Liberation Mono", monospace;
    font-size: 11px;
    color: #8e96a6;
    padding-left: 6px;
}
#nowPlayingLabel {
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 11px;
    color: #b4bccb;
    padding: 0px 8px 0px 4px;
}
#seekSlider::groove:horizontal,
#volumeSlider::groove:horizontal {
    height: 3px;
    background: #232833;
    border-radius: 1px;
    border: none;
}
#seekSlider::sub-page:horizontal {
    background: #e06c4e;
    border-radius: 1px;
}
#seekSlider::sub-page:horizontal:disabled {
    background: #232833;
}
#volumeSlider::sub-page:horizontal {
    background: #8e96a6;
    border-radius: 1px;
}
#volumeSlider[hovered="true"]::sub-page:horizontal {
    background: #e06c4e;
}
#seekSlider::add-page:horizontal,
#volumeSlider::add-page:horizontal {
    background: #232833;
    border-radius: 1px;
}
#seekSlider::handle:horizontal {
    width: 11px;
    height: 11px;
    margin: -4px 0;
    border-radius: 5px;
    background: #f5f7fa;
    border: 2px solid #e06c4e;
}
#volumeSlider::handle:horizontal {
    width: 11px;
    height: 11px;
    margin: -4px 0;
    border-radius: 5px;
    background: #d5dae4;
    border: 2px solid #8e96a6;
}
#seekSlider::handle:horizontal:hover,
#volumeSlider[hovered="true"]::handle:horizontal,
#volumeSlider::handle:horizontal:hover {
    background: #ffffff;
    border: 2px solid #f07d5e;
}
#seekSlider::handle:horizontal:disabled {
    width: 0px;
    height: 0px;
    margin: 0px;
    border: none;
    background: transparent;
}
QMenu {
    background: #161920;
    color: #e4e8f0;
    border: 1px solid #282e3a;
    border-radius: 8px;
    padding: 5px;
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 12px;
}
QMenu::item {
    padding: 7px 24px 7px 14px;
    border-radius: 5px;
    background: transparent;
}
QMenu::item:selected {
    background: #242935;
    color: #ffffff;
}
QMenu::separator {
    height: 1px;
    background: #232833;
    margin: 5px 8px;
}
QStatusBar {
    background: #0d0f12;
    color: #8e96a6;
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 11px;
    border-top: 1px solid #1d2129;
}
QStatusBar::item {
    border: none;
}
QProgressBar {
    max-height: 8px;
    background: #1e222b;
    border-radius: 4px;
    border: none;
    color: #e0e0e0;
    text-align: center;
}
QProgressBar::chunk {
    background: #e06c4e;
    border-radius: 4px;
}
QDialog, QMessageBox, QInputDialog {
    background: #14171d;
    color: #eceff4;
    font-family: "Inter", "Noto Sans", sans-serif;
}
QDialog QLabel {
    color: #dce0e8;
}
QDialog QListWidget {
    background: #191d25;
    color: #e4e8f0;
    border: 1px solid #262c38;
    border-radius: 6px;
    outline: none;
    padding: 4px;
}
QDialog QListWidget::item {
    padding: 6px 8px;
    border-radius: 4px;
}
QDialog QListWidget::item:selected {
    background: #252b37;
    color: #ffffff;
}
QDialog QLineEdit {
    background: #191d25;
    color: #eceff4;
    border: 1px solid #2d3340;
    border-radius: 6px;
    padding: 6px 8px;
    selection-background-color: #e06c4e;
    selection-color: #0d0f12;
}
QDialog QLineEdit:focus {
    border: 1px solid #e06c4e;
}
QDialog QPushButton {
    background: #1f242e;
    color: #e4e8f0;
    border: 1px solid #2e3442;
    border-radius: 6px;
    padding: 6px 16px;
    font-weight: 500;
}
QDialog QPushButton:hover {
    background: #282e3b;
    border-color: #3d4557;
}
QDialog QPushButton:disabled {
    color: #535a68;
    background: #171a21;
    border-color: #20242e;
}
QCheckBox {
    spacing: 8px;
    color: #e4e8f0;
}
QCheckBox::indicator {
    width: 16px;
    height: 16px;
    border-radius: 4px;
    border: 1px solid #383f4e;
    background: #191d25;
}
QCheckBox::indicator:checked {
    background: #e06c4e;
    border-color: #e06c4e;
}
#equalizerDialog {
    background: #12151b;
}
#eqTitleLabel {
    font-family: "Inter Display", "Inter", "Noto Sans", sans-serif;
    font-size: 13px;
    font-weight: 700;
    letter-spacing: 2px;
    color: #f0f2f7;
}
#eqSubtitleLabel {
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 11px;
    color: #656e80;
}
#eqStatusBadge {
    font-family: "JetBrains Mono", "Liberation Mono", monospace;
    font-size: 10px;
    font-weight: 600;
    letter-spacing: 1px;
    color: #6f788a;
    padding-right: 2px;
}
#eqStatusBadge[active="true"] {
    color: #e06c4e;
}
#eqPreampPanel, #eqRackPanel {
    background: #0d1015;
    border: 1px solid #202530;
    border-radius: 10px;
}
#eqValueLabel {
    font-family: "JetBrains Mono", "Liberation Mono", monospace;
    font-size: 10px;
    color: #8f98aa;
}
#eqValueLabel[highlight="true"] {
    color: #e06c4e;
    font-weight: 600;
}
#eqValueLabel[bypassed="true"] {
    color: #505868;
}
#eqFreqLabel {
    font-family: "JetBrains Mono", "Liberation Mono", monospace;
    font-size: 10px;
    font-weight: 500;
    color: #6e7789;
}
#eqRangeHint {
    font-family: "JetBrains Mono", "Liberation Mono", monospace;
    font-size: 10px;
    color: #555e70;
    padding-left: 4px;
}
#eqResetButton {
    background: transparent;
    color: #9aa3b5;
    border: 1px solid #282e3b;
    border-radius: 6px;
    padding: 6px 14px;
    font-size: 11px;
    font-weight: 500;
}
#eqResetButton:hover {
    background: #1b1f28;
    color: #eef1f6;
    border-color: #3a4253;
}
#eqDoneButton {
    background: #e06c4e;
    color: #0d0f12;
    border: none;
    border-radius: 6px;
    padding: 6px 22px;
    font-size: 12px;
    font-weight: 700;
}
#eqDoneButton:hover {
    background: #ec7b5d;
}
#eqDoneButton:pressed {
    background: #cf5d40;
}
QToolTip {
    background: #181c24;
    color: #eceff4;
    border: 1px solid #2b313e;
    border-radius: 5px;
    padding: 4px 8px;
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 11px;
}
)QSS";

}

namespace Theme {

void apply()
{
    if (!qApp)
        return;

    QFont baseFont;
    baseFont.setFamilies({QStringLiteral("Inter"), QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
    baseFont.setPointSizeF(9.5);
    baseFont.setHintingPreference(QFont::PreferNoHinting);
    qApp->setFont(baseFont);
    qApp->setStyleSheet(QString::fromLatin1(kStyleSheet));
}

}
