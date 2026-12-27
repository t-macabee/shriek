#include "app/Theme.h"

#include <QApplication>
#include <QWidget>

namespace {

const char *const kStyleSheet = R"QSS(
QMainWindow {
    background: #252525;
}
#topBar {
    background: #252525;
    border-bottom: 1px solid #1b1b1b;
}
#topMenuButton {
    background: transparent;
    border: none;
    color: #e0e0e0;
    font-size: 18px;
    padding: 0px 10px;
}
#topMenuButton:hover {
    background: #383838;
}
#topMenuButton:pressed {
    background: #3f3f3f;
}
#topMenuButton::menu-indicator {
    image: none;
    width: 0px;
}
#statsLabel {
    color: #c8c8c8;
    padding-right: 10px;
}
#searchScopeButton {
    background: transparent;
    border: none;
    color: #d0d0d0;
    padding: 0px 6px;
}
#searchScopeButton:hover {
    background: #383838;
}
#searchScopeButton::menu-indicator {
    image: none;
    width: 0px;
}
#searchInput {
    background: transparent;
    border: none;
    border-bottom: 1px solid #444444;
    color: #e0e0e0;
    selection-background-color: #555555;
    padding: 2px 4px;
}
#searchInput:focus {
    border-bottom: 1px solid #999999;
}
#sidebarView {
    background: #2b2b2b;
    color: #d8d8d8;
    border: none;
    outline: none;
    show-decoration-selected: 1;
}
#sidebarView::item {
    padding: 4px 6px;
    border: none;
}
#sidebarView::item:hover {
    background: #353535;
}
#sidebarView::item:selected {
    background: #3f3f3f;
    color: #ffffff;
}
#sidebarView QScrollBar:vertical {
    background: #2b2b2b;
    width: 8px;
    margin: 0px;
    border: none;
}
#sidebarView QScrollBar::handle:vertical {
    background: #555555;
    min-height: 24px;
    border: none;
}
#sidebarView QScrollBar::handle:vertical:hover {
    background: #6f6f6f;
}
#sidebarView QScrollBar::add-line:vertical,
#sidebarView QScrollBar::sub-line:vertical {
    height: 0px;
    border: none;
    background: none;
}
#sidebarView QScrollBar::add-page:vertical,
#sidebarView QScrollBar::sub-page:vertical {
    background: none;
}
#mainSplitter::handle {
    background: #1b1b1b;
}
#trackListView {
    background: #ffffff;
    border: none;
    outline: none;
}
#trackListView QScrollBar:vertical {
    background: #f0f0f0;
    width: 10px;
    margin: 0px;
    border: none;
}
#trackListView QScrollBar::handle:vertical {
    background: #707070;
    min-height: 24px;
    border: none;
}
#trackListView QScrollBar::handle:vertical:hover {
    background: #555555;
}
#trackListView QScrollBar::add-line:vertical,
#trackListView QScrollBar::sub-line:vertical {
    height: 0px;
    border: none;
    background: none;
}
#trackListView QScrollBar::add-page:vertical,
#trackListView QScrollBar::sub-page:vertical {
    background: none;
}
#playlistView {
    background: #ffffff;
    color: #222222;
    border: none;
    outline: none;
}
#playlistView::item {
    padding: 0px 14px;
    border-bottom: 1px solid #f0f0f0;
}
#playlistView::item:hover {
    background: #f3f3f3;
}
#playlistView::item:selected {
    background: #e6e6e6;
    color: #222222;
}
#playlistView QScrollBar:vertical {
    background: #f0f0f0;
    width: 10px;
    margin: 0px;
    border: none;
}
#playlistView QScrollBar::handle:vertical {
    background: #707070;
    min-height: 24px;
    border: none;
}
#playlistView QScrollBar::handle:vertical:hover {
    background: #555555;
}
#playlistView QScrollBar::add-line:vertical,
#playlistView QScrollBar::sub-line:vertical {
    height: 0px;
    border: none;
    background: none;
}
#playlistView QScrollBar::add-page:vertical,
#playlistView QScrollBar::sub-page:vertical {
    background: none;
}
#transportBar {
    background: #252525;
    border-top: 1px solid #1b1b1b;
}
#transportBar QPushButton {
    background: transparent;
    border: none;
    border-radius: 3px;
}
#transportBar QPushButton:hover {
    background: #383838;
}
#transportBar QPushButton:pressed {
    background: #3f3f3f;
}
#transportBar QPushButton:checked {
    background: #383838;
}
#transportBar QLabel {
    color: #c8c8c8;
}
#seekSlider::groove:horizontal {
    height: 3px;
    background: #555555;
    border: none;
}
#seekSlider::sub-page:horizontal {
    background: #e0e0e0;
}
#seekSlider::add-page:horizontal {
    background: #555555;
}
#seekSlider::handle:horizontal {
    width: 10px;
    height: 10px;
    margin: -4px 0;
    border-radius: 5px;
    background: #ffffff;
    border: none;
}
#volumeSlider::groove:horizontal {
    height: 3px;
    background: #555555;
    border: none;
}
#volumeSlider::sub-page:horizontal {
    background: #e0e0e0;
}
#volumeSlider::add-page:horizontal {
    background: #555555;
}
#volumeSlider::handle:horizontal {
    width: 10px;
    height: 10px;
    margin: -4px 0;
    border-radius: 5px;
    background: #ffffff;
    border: none;
}
QMenu {
    background: #2b2b2b;
    color: #e0e0e0;
    border: 1px solid #1b1b1b;
    padding: 4px 0px;
}
QMenu::item {
    padding: 6px 24px 6px 16px;
    background: transparent;
}
QMenu::item:selected {
    background: #3d3d3d;
}
QMenu::separator {
    height: 1px;
    background: #1b1b1b;
    margin: 4px 8px;
}
QStatusBar {
    background: #202020;
    color: #b5b5b5;
    border-top: 1px solid #1b1b1b;
}
QStatusBar::item {
    border: none;
}
QProgressBar {
    max-height: 12px;
    background: #333333;
    border: none;
    color: #e0e0e0;
    text-align: center;
}
QProgressBar::chunk {
    background: #b5b5b5;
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
