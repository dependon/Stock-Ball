#include "thememanager.h"

#include <QApplication>
#include <QPalette>
#include <QStyle>

ThemeManager *ThemeManager::instance()
{
    static ThemeManager tm;
    return &tm;
}

void ThemeManager::setTheme(Theme t)
{
    if (m_theme == t)
        return;
    m_theme = t;
    applyToApp();
    emit themeChanged();
}

void ThemeManager::applyToApp()
{
    qApp->setStyle("Fusion");
    QPalette p;
    p.setColor(QPalette::Window, panel());
    p.setColor(QPalette::WindowText, text());
    p.setColor(QPalette::Base, panel());
    p.setColor(QPalette::AlternateBase, panelAlt());
    p.setColor(QPalette::Text, text());
    p.setColor(QPalette::PlaceholderText, faint());
    p.setColor(QPalette::Button, panelAlt());
    p.setColor(QPalette::ButtonText, text());
    p.setColor(QPalette::Highlight, brand1());
    p.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    p.setColor(QPalette::ToolTipBase, panel());
    p.setColor(QPalette::ToolTipText, text());
    qApp->setPalette(p);
    qApp->setStyleSheet(buildStyleSheet());
}

QColor ThemeManager::bg() const        { return isDark() ? QColor("#0B1020") : QColor("#F2F5FB"); }
QColor ThemeManager::panel() const     { return isDark() ? QColor("#141D31") : QColor("#FFFFFF"); }
QColor ThemeManager::panelHover() const{ return isDark() ? QColor("#1A2540") : QColor("#F0F5FC"); }
QColor ThemeManager::panelAlt() const  { return isDark() ? QColor("#172238") : QColor("#F4F7FC"); }
QColor ThemeManager::border() const    { return isDark() ? QColor("#243152") : QColor("#E3EAF5"); }
QColor ThemeManager::text() const      { return isDark() ? QColor("#EEF2FF") : QColor("#16213A"); }
QColor ThemeManager::muted() const     { return isDark() ? QColor("#93A2C7") : QColor("#5B6B8C"); }
QColor ThemeManager::faint() const     { return isDark() ? QColor("#5F6E92") : QColor("#8C9BB8"); }

QString ThemeManager::buildStyleSheet() const
{
    QString qss = QStringLiteral(R"QSS(
* { font-family: "Microsoft YaHei UI", "PingFang SC", "Noto Sans CJK SC", sans-serif; }
QMainWindow, #centralRoot, QDialog { background-color: @bg@; color: @text@; }
QWidget { color: @text@; }

#sideBar { background-color: @panel@; border-right: 1px solid @border@; }
#topBar  { background-color: @panel@; border-bottom: 1px solid @border@; }

QPushButton[nav="true"] {
    background: transparent; border: 1px solid transparent; border-radius: 10px;
    padding: 10px 14px; text-align: left; color: @muted@; font-size: 13.5px; font-weight: 600;
}
QPushButton[nav="true"]:hover { background-color: @panelAlt@; color: @text@; }
QPushButton[nav="true"]:checked { background: @navBg@; border-color: @navBorder@; color: @text@; }

QFrame[card="true"] { background-color: @panel@; border: 1px solid @border@; border-radius: 16px; }
QFrame[subBox="true"] { background-color: @panelAlt@; border: none; border-radius: 8px; }

QLabel { background: transparent; border: none; }
QLabel[pageTitle="true"] { font-size: 19px; font-weight: 700; }
QLabel[cardTitle="true"] { font-size: 14.5px; font-weight: 700; }
QLabel[muted="true"] { color: @muted@; }
QLabel[faint="true"] { color: @faint@; }
QLabel[tagLabel="true"] { font-size: 10px; background: @panelAlt@; color: @faint@; padding: 2px 6px; border-radius: 4px; }
QLabel[bigPrice="true"] { font-size: 26px; font-weight: 700; }
QLabel[kpi="true"] { font-size: 25px; font-weight: 700; }

QLineEdit {
    background-color: @panelAlt@; border: 1px solid @border@; border-radius: 10px;
    padding: 8px 12px; color: @text@; selection-background-color: #5B8CFF;
}
QLineEdit:focus { border-color: #5B8CFF; }
QComboBox {
    background-color: @panelAlt@; border: 1px solid @border@; border-radius: 10px; padding: 6px 10px; color: @text@;
}
QComboBox::drop-down { border: none; width: 22px; }

QPushButton {
    background-color: @panelAlt@; border: 1px solid @border@; border-radius: 9px;
    padding: 7px 14px; color: @text@; font-size: 12.5px; font-weight: 600;
}
QPushButton:hover { background-color: @panelHover@; border-color: #5B8CFF; }
QPushButton[primary="true"] {
    background: @grad@; border: none; color: #ffffff;
}
QPushButton[primary="true"]:hover { background: @gradHover@; }
QPushButton[seg="true"] { border-radius: 8px; background: transparent; border: 1px solid transparent; padding: 6px 12px; color: @muted@; }
QPushButton[seg="true"]:checked { background: @grad@; color: #ffffff; }
QPushButton[winBtn="true"] {
    background: transparent; border: 1px solid transparent; border-radius: 8px;
    padding: 2px; color: @muted@; font-size: 13px; font-weight: 600;
}
QPushButton[winBtn="true"]:hover { background: @panelHover@; color: @text@; }
QPushButton[winBtn="true"][closeBtn="true"]:hover { background: rgba(232,64,79,190); color: #ffffff; }
QPushButton[chip="true"] { border-radius: 12px; background: @panelAlt@; border: 1px solid @border@; padding: 3px 10px; color: @muted@; font-size: 11.5px; }
QPushButton[chip="true"]:checked { background: rgba(91,140,255,40); color: #5B8CFF; border-color: rgba(91,140,255,90); }

QTableWidget {
    background-color: transparent; alternate-background-color: @panelAlt@;
    border: none; gridline-color: transparent; color: @text@; outline: none;
    font-size: 13px;
}
QTableWidget::item { border-bottom: 1px solid @border@; padding: 6px 8px; }
QTableWidget::item:selected { background-color: rgba(91,140,255,34); color: @text@; }
QHeaderView::section {
    background-color: @panelAlt@; color: @faint@; border: none; border-bottom: 1px solid @border@;
    padding: 9px 8px; font-size: 12px; font-weight: 600;
}
QHeaderView { background-color: @panelAlt@; }

QMenu {
    background-color: @panel@; border: 1px solid @border@; border-radius: 10px; padding: 6px; color: @text@;
}
QMenu::item { padding: 7px 22px; border-radius: 6px; }
QMenu::item:selected { background-color: rgba(91,140,255,48); }
QMenu::separator { height: 1px; background: @border@; margin: 5px 10px; }

QToolTip { background-color: @panel@; color: @text@; border: 1px solid @border@; padding: 6px 10px; border-radius: 6px; }

QScrollBar:vertical { background: transparent; width: 8px; margin: 2px; }
QScrollBar::handle:vertical { background: @faint@; border-radius: 4px; min-height: 28px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar:horizontal { background: transparent; height: 8px; }
QScrollBar::handle:horizontal { background: @faint@; border-radius: 4px; }

QSpinBox, QDoubleSpinBox {
    background-color: @panelAlt@; border: 1px solid @border@; border-radius: 9px; padding: 6px 10px; color: @text@;
}
)QSS");

    qss.replace("@bg@", bg().name())
       .replace("@panel@", panel().name())
       .replace("@panelAlt@", panelAlt().name())
       .replace("@panelHover@", panelHover().name())
       .replace("@border@", border().name())
       .replace("@text@", text().name())
       .replace("@muted@", muted().name())
       .replace("@faint@", faint().name())
       .replace("@grad@", "qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #5B8CFF, stop:1 #8B5CF6)")
       .replace("@gradHover@", "qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #6F9AFF, stop:1 #9D73FF)")
       .replace("@navBg@", isDark()
                ? "qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 rgba(91,140,255,46), stop:1 rgba(139,92,246,28))"
                : "rgba(91,140,255,26)")
       .replace("@navBorder@", "rgba(91,140,255,80)");
    return qss;
}
