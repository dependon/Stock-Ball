# 股票球 StockBall

一款轻量的桌面端 A 股行情工具：**桌面浮动球 + 自选/持仓/大盘/K 线看盘**，Qt 6 原生实现，绿色免安装，Windows 与 Linux 双平台支持。

> v3（2027-01）完成了一次彻底重构：全新「星夜 / 云白」双主题 UI、内置 K 线看盘整页、五档盘口、单元测试与 CI 自动发布。

![自选工作台（星夜主题）](v2/design/v3-screenshots/dark_board.png)

## ✨ 功能一览

| 模块 | 说明 |
|---|---|
| **桌面浮动球** | 实时显示持仓今日收益%（无持仓时显示上证指数），玻璃渐变质感；鼠标悬停弹出迷你持仓明细，主窗口关到托盘后照样实时刷新 |
| **自选工作台** | 三大指数分时速览卡 + 自选股列表（今日区间条、近期走势迷你线、沪A/深A/北交所筛选），双击直达 K 线页 |
| **持仓组合** | 总市值 / 总成本 / 累计盈亏 / 今日盈亏 KPI 卡 + 明细与合计行，涨红跌绿 |
| **K 线看盘** | 分时 / 日K / 周K / 月K（前复权），蜡烛 + MA5/10/20/30 + 成交量副图，滚轮缩放、拖动平移、十字光标 |
| **五档盘口** | 买卖五档挂单 + 深度条 + 今开/昨收/最高/最低/量/额六项指标 |
| **双主题** | 星夜（深色）/ 云白（浅色）一键切换并记忆，所有颜色统一由 ThemeManager 管理 |

![K 线看盘（云白主题）](v2/design/v3-screenshots/light_kline.png)

![持仓组合](v2/design/v3-screenshots/dark_hold.png)

## 📦 下载安装

到 [Releases](../../releases/latest) 下载最新版本（每次发布自动置顶为 Latest）：

- **Windows**：`StockBall2-vX.Y.Z-windows-x64.zip` → 解压后双击 `StockBall2.exe`，绿色免安装，运行库齐全
- **Linux**：`StockBall2-vX.Y.Z-linux-x86_64.AppImage` → `chmod +x` 后直接运行

## 🔨 从源码构建

```bash
# 依赖：Qt 6.2+（含 Widgets / Network / Sql），Windows 推荐 MinGW，Linux 推荐 gcc
cd v2
qmake6 StockBall.pro        # Windows 下为 qmake
make -j$(nproc)             # Windows 下为 mingw32-make -j4
```

运行单元测试：

```bash
cd v2/tests
qmake6 tests.pro && make -j$(nproc)
./tst_stockball             # 16 项测试：解析/格式化/数据库/控件渲染
```

## 🗄 数据与兼容

- 本地 SQLite 存储，位于 `~/.config/findfish-stockball/stockball.db`
- **与旧版（Qt5）数据库完全兼容**：旧版的自选、持仓数据升级后自动沿用，无需重新录入
- 持仓、自选数据仅存本机，无任何账号与上传

## 🌐 行情数据源（2027-01 实测）

| 数据源 | 用途 | 状态 |
|---|---|---|
| 新浪 `hq.sinajs.cn` | 实时报价（HTTPS + Referer，批量，含五档，支持北交所） | ✅ |
| 腾讯 `web.ifzq.gtimg.cn` fqkline | 日/周/月 K 线（前复权） | ✅ |
| 腾讯 `minute/query` | 分时数据 | ✅ |

已知限制：腾讯 K 线接口对北交所只返回当天 1 根数据，因此北交所自选股的「近期走势」迷你线不显示（沪深股正常）。

## 🧪 CI

GitHub Actions 全自动流水线（`.github/workflows/ci.yml`）：

- 每次 push：Linux + Windows 双平台运行单元测试 → 双平台打包（AppImage / Windows 绿色 zip，打包前含独立启动验证）
- 推送 `v*` 标签：自动创建 Release、上传双平台产物并**自动置顶为 Latest**

## 📜 历史版本

Qt5 老版本源码保留在 `src/`（v1，2021-2022），仅供追溯；当前主线在 `v2/`。

> 旧版遗留的网易分时接口（img1.money.126.net）已失效，v3 已改用腾讯分时。

## 联系我（欢迎提供意见和帮助）

liuminghang0821@qq.com（邮件和 issues 均可）

## 参考

- 小球的设计参考：https://github.com/sonichy/HTYFloatBall
- 曲线图参考：https://github.com/cetcjinjian/QT_StockFigure
