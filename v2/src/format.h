#pragma once

#include <QString>

// 数字展示格式（供界面与单元测试共用）
namespace Format {

inline QString pct(double pct)
{
    return QString("%1%2%").arg(pct >= 0 ? "+" : "").arg(pct, 0, 'f', 2);
}

inline QString vol(double shares)
{
    const double shou = shares / 100.0; // 新浪单位为股，展示用手
    if (shou >= 1e8)
        return QString::number(shou / 1e8, 'f', 2) + "亿手";
    if (shou >= 1e4)
        return QString::number(shou / 1e4, 'f', 2) + "万手";
    return QString::number(shou, 'f', 0) + "手";
}

inline QString amount(double yuan)
{
    if (yuan >= 1e8)
        return QString::number(yuan / 1e8, 'f', 2) + "亿";
    if (yuan >= 1e4)
        return QString::number(yuan / 1e4, 'f', 2) + "万";
    return QString::number(yuan, 'f', 0);
}

} // namespace Format
