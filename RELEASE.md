# 2026.12.29

这是 EasyRPG Player Kai fork 的首个正式版，汇总自 fork 以来的本仓库重要改动（不包含同步上游更新）。

## 界面与输入

### Player 界面多语言化

- 新增独立于游戏内容翻译的 Player 界面语言系统，配置项 `[Player] UiLanguage` 默认 `auto`。
- 内置 `en` 与 `zh-Hans` 语言包；系统语言无法识别、语言包缺失或译文键缺失时回退 `en`。
- 可在设置中选择跟随系统、English 或简体中文；切换无需重启，不会重载游戏数据库、事件文本或存档。
- 覆盖设置、Game Browser、标题与菜单、输入映射、名称与拼音输入、存档、导入进度、战斗选项、
  Actor 信息、Debug 菜单、变量列表、字符串查看器、解释器与图片详情等界面。
- Android 原生界面继续使用系统 `values-*` 资源，C++ Player 界面同样跟随系统 Locale。

### 名称输入 IME

- 新增默认关闭的 `ExtraImeInput` 开关，位于 `F1 → 追加功能`，并与 `ExtraPinyinInput` 互斥：
  启用 IME 会自动关闭拼音输入法，读取配置时若两者同时开启则以 IME 为准。
- 角色名输入界面新增 `<IME>` 页面，通过 SDL2/SDL3 平台文本输入后端调用系统输入法。
- 支持系统候选窗口、组合文本显示、组合文本内部实际光标位置与候选窗口锚点同步。
- 提交文本按当前游戏编码与 72px 名称宽度过滤，忽略 C0 控制字符。
- 支持确认、退格与 `Esc` 退出系统输入模式；修正取消组合时误退出、SDL3 组合输入与
  Windows TSF 提交路径，并保留系统原生候选窗口。

### Player 界面主题与背景图案

- 可在 `F1 → 追加功能 → 主题` 中选择配置目录 `System` 子目录（Windows 默认位于
  `EasyRPG\Player\System`，与 `Font`、`SoundFont` 同级）中的标准 System 素材作为主题，
  配置项为 `[Player] ExtraSystemTheme`。
- 主题仅作用于 Logo、Game Browser、进入游戏前的设置与语言菜单等 Player 自身界面；
  进入游戏后始终使用游戏当前的 `System` 与 `System2`，不会替换游戏图像。
- 素材缺失、无法读取或尺寸不合法时回退到内置 System；Android 不提供主题入口。
- 背景支持平铺、拉伸和无图案三种模式，默认拉伸，通过
  `[Player] ExtraSystemThemePattern`（`tile` / `stretch` / `none`）持久化。
- 各 Player 界面在绘制前同步主题外观，帮助栏、关于页等不调用常规更新流程的窗口也会立即刷新。

## 音频、视频与快进

### 快进媒体加速与高倍率静音

- 新增三个默认关闭的独立开关：`ExtraFastForwardBgm`、`ExtraFastForwardSe`、
  `ExtraFastForwardMovie`，位于 `F1 → 追加功能 → 附加快进功能`。
- 视频加速依赖兼容视频播放开关；关闭兼容视频播放时，视频加速选项不可操作。
- 媒体有效倍率由快进倍率与 Maniac 目标 FPS 共同计算，低于 1 倍时按 1 倍可听播放。
- 倍率不超过 10.0 倍时按实际倍率播放；严格大于 10.0 倍时静音。
- BGM 静音期间跳过重采样与混音输出，仅按精确时长推进解码位置，并保持循环、Ticks 与
  淡入淡出状态；SE 在静音档位不启动。
- Windows 影片通过 DirectShow 设置播放速率与静音，不支持时回退到 1 倍可听播放；
  Android 使用媒体时钟、SDL3 音频频率比、关键帧定位与有界丢帧/解码预算，并在静音时关闭音频解码。
- 网联对局强制 1 倍游戏速度时，音频与影片同样保持 1 倍可听播放。
- 修复高倍快进下的性能损失和音频延迟累积：静音快进改为按精确时长惰性跳转，
  避免逐缓冲取整误差在多次快进后叠加，并修正 MIDI 循环边界与 Native MIDI 静默快进。

### 快进倍率小数输入

- `Fast Forward A/B` 倍率支持 `0.1` 至 `100.0` 的一位小数，小于 `1.0` 时按减速使用。
- 桌面端在 `Input → Fast Forward A/B: Speed` 中使用四位数字输入框，末位作为小数点后一位。
- Android 端将原滑块替换为 `0.1` 至 `100.0` 的一位小数输入框，并兼容旧版整数倍率配置。
- 小数输入仅用于快进倍率，其他数值设置继续使用原有整数输入行为。

## 图形与资源

### PictureAlpha 透明混合

- 为 Maniac 图片加入 8 位 Alpha 透明混合，默认启用。
- 可通过 `[Patch] PictureAlpha=0`、`--picture-alpha 0` 或 `--no-picture-alpha` 禁用。

### WQY 符号字形调整

- 保留 76 项 WQY 符号手工字形修改，并将 `U+00D7`（×）、`U+00F7`（÷）、
  `U+2013`（–）调整为半角步进。
- 手工覆盖保存在 `resources/wenquanyi/symbol_overrides.json`，可通过生成脚本复现。

### 移除内置推荐 SoundFont

- 移除 `ExtraRecommendedSoundFont` 开关、`recommended.sf2` 及对应预加载、打包与解包逻辑，
  避免再分发授权不明确的第三方音色库。

## 兼容性与修复

### 工程编码配置

- Player 读取编码配置时以 `[EasyRPG] Encoding` 为主配置和权威写入位置，
  仅在主键缺失时兼容读取 `[RPG_RT] Encoding`。
- 主键存在但不是有效正整数时进入自动编码检测，不回退到兼容键；两个键取值不同时记录告警。
- 同步更新 `easyrpg-player` 手册页中的编码配置说明。

### Windows 崩溃修复

- 修复损坏或无效归档工程在项目类型检测阶段使用无效文件系统视图时导致的 Windows 崩溃，
  此类工程现在会安全返回未知项目类型。

## 平台与发布

### Android 多 ABI 发行

- Android 同时提供 `arm64-v8a`、`armeabi-v7a`、`x86_64` 三个 ABI 专用 APK 与 Universal APK。
- 原生库使用压缩存储，并在打包阶段检查单个 APK 小于 100 MB。
- Nightly 与正式版均支持 APK 签名；正式版资源名自动附带版本号。

### Windows SDL2 与 SDL3 双版本

- Windows 同时构建 SDL2 版 `Player.exe` 与 SDL3 3.4.4 版 `Player_SDL3.exe`。
- 两个后端使用独立构建目录与缓存；打包脚本显式指定目标平台，并校验 SDL3 版本为 `3.4.4`。

### 构建与发布流程

- Nightly 工作流固定由 `my-feature-stable` 触发，并分别缓存 SDL2 与 SDL3 的 Windows 构建产物。
- 当 `RELEASE.md` 的版本号高于已发布正式版时，工作流会在全部平台构建成功后自动创建对应标签与
  正式 Release；同一版本不会覆盖既有正式版。
- GitHub Actions 依赖固定到完整提交 SHA，并完善公开仓库的贡献、安全与发布说明。
