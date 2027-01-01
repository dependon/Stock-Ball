# StockBall v3（Widget + QSS 方案B重构完成版）

基于 Qt 6 的股票行情桌面软件。代码在 `v2/`（独立于根目录旧 Qt5 源码），数据沿用旧版 sqlite 库，旧版自选股/持仓自动继承。

## 界面与主题（v3 方案B重构成果）

- **左侧导航四大工作页**：
  1. **自选工作台**：三大指数迷你走势卡片 + 自选股列表（含「今日区间条」「近期走势 Sparkline」「成交量」「成交额」分开两列）+ 市场筛选筹码（全部/沪A/深A/北交所）+ 右侧持仓概览与上证分时速览
  2. **持仓组合**：4 张 KPI 卡（总市值/总成本/累计盈亏/今日盈亏）+ 持仓明细与合计行 + 新增持仓弹窗
  3. **大盘行情**：三大指数大尺寸实时分时图
  4. **K 线看盘（内置整页）**：分时 / 日K / 周K / 月K 切换、前复权、滚轮缩放与拖动平移、十字光标，右侧带 **五档盘口挂单深度条**（新浪原生字段）+ 今开/昨收/最高/最低/成交量/成交额。双击自选行或右键「查看 K 线」直达。
- **双主题一键切换**：星夜（深色）/ 云白（浅色），左下角主按钮切换并记忆。所有颜色集中在 `src/thememanager.cpp`（ThemeManager），不写死 `#ffffff`，暗色模式不再穿帮。
- **新增持仓弹窗**：全中文按钮（取消 / 保存持仓）、数量快捷筹码（100/200/500/1000 股）、一键「填入现价」、实时显示预估投入总成本。
- **浮动球**：透明背景渐变玻璃球（无矩形白底），大号收益率 + 底部来源标签（持仓 / 上证）；鼠标悬停 200ms 弹出迷你持仓明细浮层；右键毛玻璃圆角菜单；数据**直接订阅 StockService**，主窗口最小化到托盘时同样刷新。

## 本机运行（已编译）

直接运行 `build/release/StockBall2.exe` 或双击 `build/release/run.bat`（Qt 库与 MinGW 运行时 `libgcc_s_seh-1.dll` / `libstdc++-6.dll` / `libwinpthread-1.dll` 均已部署在同目录，无需配置任何环境变量）。

在 114 Linux 机器上：已编译好的二进制位于 `~/stockball-v2/build/StockBall2`。

## 从源码编译

### Windows（Qt 6.8.3 MinGW）
```bat
cd v2\build
C:\Qt\6.8.3\mingw_64\bin\qmake.exe ..\StockBall.pro
mingw32-make -j4
```

### Linux（Debian，需 qt6-base-dev）
```bash
mkdir -p build && cd build
qmake6 ../StockBall.pro
make -j$(nproc)
```

## 数据源（2027-01-01 实测可用）

- 实时行情 + 五档盘口：新浪 `hq.sinajs.cn/list=`（HTTPS 优先、自动降级 HTTP、需 Referer；GBK 编码；支持 sh/sz/bj 批量）
- K 线：腾讯 `web.ifzq.gtimg.cn/appstock/app/fqkline/get`（前复权日/周/月）
- 分时：腾讯 `web.ifzq.gtimg.cn/appstock/app/minute/query`

已知接口限制：腾讯 K 线对**北交所**股票仅返回最近 1 根日K，因此北交所自选股的「近期走势」迷你图数据不足显示 `--`（实时行情正常）。

## 目录说明

- `src/thememanager.*` 主题令牌与 QSS 生成器
- `src/stockservice.*` 行情服务（新浪报价/五档、腾讯 K 线/分时/近期收盘价）
- `src/stockdb.*` sqlite 数据层（兼容旧版 `~/.config/findfish-stockball/stockball.db`）
- `src/mainwindow.*` 主窗口（侧栏导航 + 四个工作页）
- `src/sparkline.*` / `src/rangebar.*` / `src/orderbook.*` / `src/indexcard.*` 自绘小组件
- `src/klinechart.*` / `src/linechart.*` K 线与分时画布
- `src/floatball.*` 浮动球 / `src/addholdingdialog.*` 持仓弹窗
- `design/` 设计提案、交互设计稿 `mockup.html`、`design-tokens.json`
  - `design/screenshots/` 重构前 12 张现状风格截图
  - `design/v3-screenshots/` 方案B重构完成后在 114 Linux 实拍的双主题截图（12 张）
