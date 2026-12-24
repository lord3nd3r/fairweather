#include "theme_manager.h"

namespace fw {

QString themeDisplayName(ThemeId theme) {
    switch (theme) {
        case ThemeId::MidnightSlate: return "Midnight Slate (Dark)";
        case ThemeId::ClassicDesktop: return "Classic Desktop";
        case ThemeId::ClearSkyLight:
        default: return "Clear Sky (Light)";
    }
}

QString themeStylesheet(ThemeId theme) {
    switch (theme) {
        case ThemeId::MidnightSlate:
            return R"(
                QMainWindow, QDialog { background-color: #161b24; color: #e6edf5; }
                QWidget { color: #e6edf5; }
                QTabWidget::pane { border: 1px solid #2b3545; background: #1c2330; border-radius: 6px; }
                QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: #1c2330; border: none; }
                QTabBar::tab { background: #1c2330; color: #9fb0c7; padding: 8px 16px; border: 1px solid #2b3545; border-bottom: none; border-top-left-radius: 5px; border-top-right-radius: 5px; margin-right: 2px; }
                QTabBar::tab:selected { background: #263246; color: #ffffff; font-weight: bold; }
                QFrame#card { background-color: #212a3a; border: 1px solid #303d52; border-radius: 8px; }
                QFrame#heroCard { background-color: #1f3350; border: 1px solid #34527d; border-radius: 10px; }
                QPushButton { background-color: #29384d; color: #eef4fb; border: 1px solid #3c4f6b; border-radius: 5px; padding: 6px 12px; }
                QPushButton:hover { background-color: #354965; }
                QPushButton:pressed { background-color: #223042; }
                QToolButton#helpButton { background-color: #29384d; color: #eef4fb; border: 1px solid #3c4f6b; border-radius: 5px; padding: 6px 12px; }
                QToolButton#helpButton:hover { background-color: #354965; }
                QToolButton#helpButton:pressed, QToolButton#helpButton:open { background-color: #223042; }
                QToolButton#helpButton::menu-indicator { image: none; width: 0px; }
                QComboBox, QLineEdit, QSpinBox { background-color: #1c2330; color: #e6edf5; border: 1px solid #38475e; border-radius: 4px; padding: 4px 8px; }
                QComboBox { combobox-popup: 0; }
                QMenu, QComboBox QAbstractItemView {
                    background-color: #1c2330; color: #e6edf5; border: 1px solid #38475e;
                    selection-background-color: #2c4a73; selection-color: #ffffff;
                }
                QMenu::item, QComboBox QAbstractItemView::item { background-color: #1c2330; color: #e6edf5; }
                QMenu::item:selected, QComboBox QAbstractItemView::item:selected {
                    background-color: #2c4a73; color: #ffffff;
                }
                QMenu::item:disabled, QComboBox QAbstractItemView::item:disabled { color: #9fb0c7; }
                QMenu::separator { height: 1px; background: #38475e; margin: 3px 6px; }
                QTableWidget, QTextEdit, QPlainTextEdit, QListWidget { background-color: #1a212d; color: #e6edf5; border: 1px solid #2d384a; gridline-color: #2a3446; alternate-background-color: #212a3a; selection-background-color: #2c4a73; selection-color: #ffffff; }
                QTableWidget::item:selected, QListWidget::item:selected { background-color: #2c4a73; color: #ffffff; }
                QHeaderView::section { background-color: #232d3f; color: #cdd9e8; padding: 6px; border: 1px solid #2d384a; font-weight: bold; }
                QTableCornerButton::section { background-color: #232d3f; border: 1px solid #2d384a; }
                QStatusBar { background-color: #121720; color: #9fb0c7; border-top: 1px solid #273142; }
            )";

        case ThemeId::ClassicDesktop:
            return R"(
                QFrame#card { background-color: palette(base); border: 1px solid palette(mid); border-radius: 4px; }
                QFrame#heroCard { background-color: palette(alternate-base); border: 1px solid palette(mid); border-radius: 6px; }
            )";

        case ThemeId::ClearSkyLight:
        default:
            return R"(
                QMainWindow, QDialog { background-color: #f2f6fb; color: #1b2838; }
                QWidget { color: #1b2838; }
                QTabWidget::pane { border: 1px solid #d2deec; background: #ffffff; border-radius: 6px; }
                QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget { background: #ffffff; border: none; }
                QTabBar::tab { background: #e5eef8; color: #3c5470; padding: 8px 16px; border: 1px solid #cddbe9; border-bottom: none; border-top-left-radius: 5px; border-top-right-radius: 5px; margin-right: 2px; }
                QTabBar::tab:selected { background: #ffffff; color: #114b8a; font-weight: bold; }
                QFrame#card { background-color: #f8fbff; border: 1px solid #d8e4f0; border-radius: 8px; }
                QFrame#heroCard { background-color: #e8f3ff; border: 1px solid #b9d7f5; border-radius: 10px; }
                QPushButton { background-color: #ffffff; color: #1b2838; border: 1px solid #bed0e3; border-radius: 5px; padding: 6px 12px; }
                QPushButton:hover { background-color: #e9f3fe; border-color: #7eb0e2; }
                QPushButton:pressed { background-color: #d7e8fb; }
                QToolButton#helpButton { background-color: #ffffff; color: #1b2838; border: 1px solid #bed0e3; border-radius: 5px; padding: 6px 12px; }
                QToolButton#helpButton:hover { background-color: #e9f3fe; border-color: #7eb0e2; }
                QToolButton#helpButton:pressed, QToolButton#helpButton:open { background-color: #d7e8fb; }
                QToolButton#helpButton::menu-indicator { image: none; width: 0px; }
                QComboBox, QLineEdit, QSpinBox { background-color: #ffffff; color: #1b2838; border: 1px solid #bed0e3; border-radius: 4px; padding: 4px 8px; }
                QComboBox { combobox-popup: 0; }
                QMenu, QComboBox QAbstractItemView {
                    background-color: #ffffff; color: #1b2838; border: 1px solid #bed0e3;
                    selection-background-color: #cde3fb; selection-color: #1b2838;
                }
                QMenu::item, QComboBox QAbstractItemView::item { background-color: #ffffff; color: #1b2838; }
                QMenu::item:selected, QComboBox QAbstractItemView::item:selected {
                    background-color: #cde3fb; color: #1b2838;
                }
                QMenu::item:disabled, QComboBox QAbstractItemView::item:disabled { color: #586b82; }
                QMenu::separator { height: 1px; background: #bed0e3; margin: 3px 6px; }
                QTableWidget, QTextEdit, QPlainTextEdit, QListWidget { background-color: #ffffff; color: #1b2838; border: 1px solid #d2deec; gridline-color: #e5edf6; alternate-background-color: #f3f7fc; selection-background-color: #cde3fb; selection-color: #1b2838; }
                QTableWidget::item:selected, QListWidget::item:selected { background-color: #cde3fb; color: #1b2838; }
                QHeaderView::section { background-color: #edf4fc; color: #26415f; padding: 6px; border: 1px solid #d2deec; font-weight: bold; }
                QTableCornerButton::section { background-color: #edf4fc; border: 1px solid #d2deec; }
                QStatusBar { background-color: #e8f0f9; color: #415a77; border-top: 1px solid #cddbe9; }
            )";
    }
}

} // namespace fw
