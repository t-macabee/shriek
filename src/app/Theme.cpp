#include "app/Theme.h"

#include <QApplication>
#include <QWidget>

namespace {

const char *const kStyleSheet = R"QSS(
QMainWindow {
    background: #202020;
}
#topBar {
    background: #202020;
    border-bottom: 1px solid #171717;
}
#topMenuButton {
    background: transparent;
    border: none;
    color: #e0e0e0;
    font-size: 18px;
    padding: 0px 10px;
}
#topMenuButton:hover {
    background: #303030;
}
#topMenuButton:pressed {
    background: #383838;
}
#topMenuButton::menu-indicator {
    image: none;
    width: 0px;
}
#statsLabel {
    color: #b5b5b5;
    padding-right: 10px;
}
#searchScopeButton {
    background: transparent;
    border: none;
    color: #d4d4d4;
    padding: 0px 6px;
}
#searchScopeButton:hover {
    background: #303030;
}
#searchScopeButton::menu-indicator {
    image: none;
    width: 0px;
}
#searchInput {
    background: transparent;
    border: none;
    border-bottom: 1px solid #454545;
    color: #e2e2e2;
    selection-background-color: #555555;
    padding: 0px 4px;
}
#searchInput:focus {
    border-bottom: 1px solid #9a9a9a;
}
#sidebarView {
    background: #252525;
    color: #d6d6d6;
    border: none;
    outline: none;
    show-decoration-selected: 1;
}
#sidebarView::item {
    padding: 4px 6px;
    border: none;
}
#sidebarView::item:hover {
    background: #303030;
}
#sidebarView::item:selected {
    background: #383838;
    color: #f0f0f0;
}
#mainSplitter::handle {
    background: #171717;
}
#trackListView, #playlistView {
    background: #2c2c2c;
    color: #e2e2e2;
    border: none;
    outline: none;
}
#playlistView::item {
    padding: 0px 14px;
    border-bottom: 1px solid #363636;
}
#playlistView::item:hover {
    background: #343434;
}
#playlistView::item:selected {
    background: #3f3f3f;
    color: #f2f2f2;
}
#sidebarView QScrollBar:vertical,
#trackListView QScrollBar:vertical,
#playlistView QScrollBar:vertical {
    background: #252525;
    width: 8px;
    margin: 0px;
    border: none;
}
#sidebarView QScrollBar::handle:vertical,
#trackListView QScrollBar::handle:vertical,
#playlistView QScrollBar::handle:vertical {
    background: #525252;
    min-height: 24px;
    border: none;
}
#sidebarView QScrollBar::handle:vertical:hover,
#trackListView QScrollBar::handle:vertical:hover,
#playlistView QScrollBar::handle:vertical:hover {
    background: #6b6b6b;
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
    background: #202020;
    border-top: 1px solid #171717;
}
#transportBar QPushButton {
    background: transparent;
    border: none;
    border-radius: 3px;
}
#transportBar QPushButton:hover {
    background: #303030;
}
#transportBar QPushButton:pressed {
    background: #383838;
}
#transportBar QPushButton:checked {
    background: #303030;
}
#transportBar QLabel {
    color: #b5b5b5;
}
#seekSlider::groove:horizontal,
#volumeSlider::groove:horizontal {
    height: 3px;
    background: #4a4a4a;
    border: none;
}
#seekSlider::sub-page:horizontal,
#volumeSlider::sub-page:horizontal {
    background: #d8d8d8;
}
#seekSlider::add-page:horizontal,
#volumeSlider::add-page:horizontal {
    background: #4a4a4a;
}
#seekSlider::handle:horizontal,
#volumeSlider::handle:horizontal {
    width: 10px;
    height: 10px;
    margin: -4px 0;
    border-radius: 5px;
    background: #ffffff;
    border: none;
}
QMenu {
    background: #282828;
    color: #e0e0e0;
    border: 1px solid #171717;
    padding: 4px 0px;
}
QMenu::item {
    padding: 6px 24px 6px 16px;
    background: transparent;
}
QMenu::item:selected {
    background: #383838;
}
QMenu::separator {
    height: 1px;
    background: #171717;
    margin: 4px 8px;
}
QStatusBar {
    background: #202020;
    color: #b5b5b5;
    border-top: 1px solid #171717;
}
QStatusBar::item {
    border: none;
}
QProgressBar {
    max-height: 12px;
    background: #303030;
    border: none;
    color: #e0e0e0;
    text-align: center;
}
QProgressBar::chunk {
    background: #b5b5b5;
}
QDialog, QMessageBox, QInputDialog {
    background: #252525;
    color: #e2e2e2;
}
QDialog QLabel {
    color: #e2e2e2;
}
QDialog QListWidget {
    background: #2c2c2c;
    color: #e2e2e2;
    border: 1px solid #171717;
    outline: none;
}
QDialog QListWidget::item:selected {
    background: #3f3f3f;
    color: #f2f2f2;
}
QDialog QLineEdit {
    background: #2c2c2c;
    color: #e2e2e2;
    border: 1px solid #454545;
    padding: 4px 6px;
}
QDialog QPushButton {
    background: #323232;
    color: #e2e2e2;
    border: 1px solid #444444;
    border-radius: 3px;
    padding: 5px 14px;
}
QDialog QPushButton:hover {
    background: #3f3f3f;
}
QDialog QPushButton:disabled {
    color: #6f6f6f;
}
#equalizerDialog QSlider::groove:vertical {
    width: 3px;
    background: #4a4a4a;
    border: none;
}
#equalizerDialog QSlider::sub-page:vertical {
    background: #4a4a4a;
}
#equalizerDialog QSlider::add-page:vertical {
    background: #d8d8d8;
}
#equalizerDialog QSlider::handle:vertical {
    width: 12px;
    height: 8px;
    margin: 0 -5px;
    border-radius: 3px;
    background: #e6e6e6;
    border: none;
}
#equalizerSeparator {
    background: #3a3a3a;
    border: none;
}
#equalizerDialog QLabel {
    color: #b5b5b5;
    font-size: 11px;
}
)QSS";

}

namespace Theme {

void apply(QWidget *window)
{
    if (qApp) {
        qApp->setStyleSheet(QString::fromLatin1(kStyleSheet));
        return;
    }
    if (window)
        window->setStyleSheet(QString::fromLatin1(kStyleSheet));
}

}
