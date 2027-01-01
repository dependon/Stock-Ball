#pragma once

#include <QObject>
#include <QColor>
#include <QString>

// 全局主题管理器：星夜（深色）/ 云白（浅色）
// 所有界面颜色统一从这里取，禁止在代码里写死 #ffffff，杜绝暗色穿帮。
class ThemeManager : public QObject {
    Q_OBJECT
public:
    enum Theme { StarNight = 0, CloudWhite = 1 };

    static ThemeManager *instance();

    Theme current() const { return m_theme; }
    bool isDark() const { return m_theme == StarNight; }
    void setTheme(Theme t);
    void applyToApp();   // 应用样式表与 Fusion 基底

    // 语义色
    QColor bg() const;
    QColor panel() const;        // 实色卡片底（用于 QPainter 填充）
    QColor panelHover() const;
    QColor panelAlt() const;
    QColor border() const;
    QColor text() const;
    QColor muted() const;
    QColor faint() const;
    QColor brand1() const { return QColor("#5B8CFF"); }
    QColor brand2() const { return QColor("#8B5CF6"); }
    QColor up() const { return m_theme == StarNight ? QColor("#FF5D6F") : QColor("#E8404F"); }
    QColor down() const { return m_theme == StarNight ? QColor("#22D3A6") : QColor("#0FA57E"); }
    QColor ma5() const { return QColor("#F5B94E"); }
    QColor ma10() const { return QColor("#5B8CFF"); }
    QColor ma20() const { return m_theme == StarNight ? QColor("#B07BFF") : QColor("#9C4DF0"); }

    QString upSoftBg() const { return isDark() ? "rgba(255,93,111,38)" : "rgba(232,64,79,28)"; }
    QString downSoftBg() const { return isDark() ? "rgba(34,211,166,38)" : "rgba(15,165,126,28)"; }

    QString buildStyleSheet() const;

signals:
    void themeChanged();

private:
    ThemeManager() : m_theme(StarNight) {}
    Theme m_theme;
};
