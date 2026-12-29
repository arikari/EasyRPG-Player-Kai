# EasyRPG Player - Kai

EasyRPG Player - Kai 的非官方改版。
基于 [SomiaWhiteRing/EasyRPG-Player-Kai](https://github.com/SomiaWhiteRing/EasyRPG-Player-Kai)，
上游基于 EasyRPG Player 0.8.2。

本仓库与 EasyRPG 官方项目及上游作者无隶属关系。
软件本身的功能请参阅[官方项目](https://easyrpg.org/)说明。

本分支当前维护 Windows 和 Android 版。

## 主要改动

### 追加功能开关

按 `F1` 打开系统设置菜单后，可以进入 `追加功能` 单独开关本分支新增功能。

以下开关默认启用，也会写入配置文件的 `[Player]` 段：

- `ExtraMessageHistory`：对话历史记录
- `ExtraMouseSupport`：鼠标功能补完
- `ExtraMoviePlayback`：兼容视频播放
- `ExtraNameInputChoices`：输入式解谜自动选项化
- `ExtraPinyinInput`：[拼音输入法](#拼音输入法)
- `ExtraInteractionHighlight`：[场景交互高亮](#场景交互高亮)
- `ExtraHideManiacLogs`：隐藏 Maniac 相关日志
- `ExtraForceTestPlay`：强制启用 EasyRPG 调试模式

以下媒体加速开关默认关闭，同样写入配置文件的 `[Player]` 段：

- `ExtraFastForwardBgm`：快进时加速 BGM
- `ExtraFastForwardSe`：快进时加速 SE
- `ExtraFastForwardMovie`：快进时加速视频（含影片声音）；关闭 `ExtraMoviePlayback` 时该项不可操作

若旧配置已关闭拼音输入法或场景交互高亮，更新后会沿用原设置，可在 `F1 → 追加功能` 中重新开启。

### 隐藏Maniac相关的错误提示

顾名思义。毫无意义又烦人。

### 强制TestPlay

开启 `ExtraForceTestPlay` 后，会强制启用 EasyRPG 的 TestPlay / Debug 模式，
效果等同于启动时传入 `--test-play`。

关闭该开关后，仅在显式使用 `--test-play`、`TestPlay` 或在游戏浏览器中以调试方式启动游戏时启用调试模式。

### Web 播放器

本分支的 Web ZIP 专供 VIPRPG-ZH-Archive 使用。站点通过 `player-host.js` 的
`createEasyRpgPlayer({ runtimeBase, workId, packages })` 启动游戏和音频两个 Worker，
将已经安装的 OPFS pack 挂载为 WORKERFS。文件读取使用有容量上限的内存缓存；
游戏 Worker 输出 OffscreenCanvas/WebGL2，音频 Worker 复用原生解码器与混音器并直接供给
AudioWorklet，游戏帧阻塞不会停止持续供音（见[音频架构](docs/web-audio.md)）。
部署时须完整保留 ZIP 中的 JS、WASM 和许可文件，包括按需加载的视频模块
（见[视频部署说明](docs/web-movies.md)）。不需要 SharedArrayBuffer 或跨源隔离。
销毁播放文档前必须等待返回对象的 `stop()` 完成，以确认 IDBFS 存档已经写入并结束两个
Worker。

### 添加对话历史记录

在对话状态下，按下`~`键（ESC键下方的那个）或鼠标滚轮上滚可以打开对话历史记录界面，查看之前的对话内容。  
支持键盘和鼠标滚轮翻页。取消键和鼠标右键退出。

### 鼠标功能补完

开启 `ExtraMouseSupport` 后，在对话状态/标题界面/存读档界面下，鼠标左键能够起到和确定键相同的效果。

普通对话等待继续时，鼠标滚轮下滚也等同于确定；选项选择和数值输入不会把滚轮下滚当作确定。

### 场景交互高亮

“场景交互高亮”（`ExtraInteractionHighlight`）默认开启。在可自由操作的地图场景中，按住 `E` 显示交互位置，松开即隐藏。

| 标记 | 交互类型 |
| --- | --- |
| 青色框 | 确认键触发，例如 NPC 对话、宝箱和调查点 |
| 橙色框 | 玩家或事件接触触发，例如门和传送点 |

没有图像的调查点也会显示。标记随事件移动和当前生效事件页更新；例如宝箱打开后切换到空白页，便不再高亮。对话、菜单、前台剧情、转场及乘坐飞艇期间隐藏标记，
并支持 Maniac 分层缩放。

可在 `Input → Key/Button mapping → Engine → Highlight Interactions` 修改高亮键。
Android 可在虚拟按键布局中添加“高亮交互位置（按住）”按钮，按住显示、松开隐藏。

高亮依据当前生效事件页，排除已擦除、无生效页、自动执行、并行处理、空白页和普通注释页。标记表示该事件页存在交互入口，不保证当前站位能触发，
或事件内部的条件分支一定产生可见反应；通过并行事件、原始键码或鼠标自行实现的交互系统无法通用识别。

### 加速倍率支持小数

`Fast Forward A/B` 的倍率现在支持一位小数，范围为 `0.1` 到 `100.0`。

小于 `1.0` 时会作为减速使用，例如 `0.1` 表示十分之一速度。

### 快进媒体加速

可在 `F1 → 追加功能` 分别启用 BGM、SE、视频（含影片内嵌声音）的快进加速，
三项互不依赖且默认关闭。配置键分别为 `ExtraFastForwardBgm`、
`ExtraFastForwardSe`、`ExtraFastForwardMovie`，均位于 `[Player]` 段。

媒体有效倍率按实际仿真速度计算，并包含 Maniac 目标帧率：

```text
media_speed = max(1.0, fast_forward_factor × target_game_fps / 60)
```

`10.0×` 及以下可听并按倍率加速；严格大于 `10.0×` 时静音，但仍按同一媒体时间推进。
BGM 静默期间不会经过重采样/混音输出，循环次数、位置与淡入淡出继续推进，恢复可听时重建
重采样状态；SE 在静音档位不启动。Windows 影片通过 DirectShow 变速与静音，滤镜不支持时
回退到 1 倍可听播放。Android 影片在可听档位使用 SDL3 音频频率比加速，在高倍率静音档位
关闭音频解码并使用关键帧定位、有界丢帧和有界每帧解码预算。网联对局强制 1 倍游戏速度时，
媒体也保持 1 倍可听播放。

### 兼容视频播放

兼容RPG Maker事件中的播放视频功能。  
会从游戏目录下的`Movie`文件夹查找`.avi`和`.mpg`文件，并在游戏窗口内播放。  
视频播放结束后会继续执行后续事件。

Web 版优先使用浏览器原生视频播放，失败时按需加载精简的 FFmpeg/WASM 解码器，
支持 AVI 中的 DivX/Xvid、Microsoft Video 1、Cinepak、Indeo 3、Motion JPEG，
以及 MPEG-1/2 等旧格式。解码器不包含编码器或转码流程，在独立 Worker 中逐帧解码，直接读取本地 Blob 切片；无需修改原游戏资源。
Web 还会查找 `.mpeg`、`.mp4`、`.webm`、`.ogv` 和 `.mov`。
具体范围、内存限制和构建方法见[Web 视频说明](docs/web-movies.md)。
Windows 使用 DirectShow 播放视频，Android 通过内置 FFmpeg 解码桥接播放事件影片，
并使用 SDL3 输出音频。

### 输入式解谜自动选项化

当RPG Maker事件使用“角色改名 + 立刻判断名字”的方式做输入式解谜时，会在进入输入前自动弹出候选列表。  
可以直接从答案中选择，或选择最后一项`主动输入`回退到原本的键盘输入界面。  
适合汉化后默认选字式输入法难以覆盖答案名称的场景。

### 拼音输入法

“拼音输入法”（`ExtraPinyinInput`）默认开启，可在角色名输入界面切换到 `<拼音>` 页，使用内置词库离线选字。

选择“键盘”后，Android 根据实体键盘情况、Web 根据电脑/移动端 UA 自动选择键盘或系统输入器。实体键盘下用数字或空格选词，
`+/-` 或 `PgUp/PgDn` 翻页，`Esc` 退出。名字空间不足时保留输入并提示。

拼音候选词库来自 [rime-pinyin-simp](https://github.com/rime/rime-pinyin-simp)
的袖珍简化字拼音词典，按 Apache-2.0 授权分发；许可文本见
`resources/pinyin/LICENSE-rime-pinyin-simp.txt`。

### 兼容 `ChangePartyMember(actor 0)`

部分 RM2000 游戏会在“重建队伍”时先批量执行“移除队伍成员”，并且从 `actor 0` 开始。  
原版 `RPG_RT` 会静默忽略这条无效命令；本分支现在也按同样方式处理，不再在顶部弹出
`ChangePartyMember: Invalid actor ID 0` 警告。

已确认这能兼容 `もしもコレクション7` 一类使用该写法的工程。

## 本分支的主要改动

相对上游 `SomiaWhiteRing/EasyRPG-Player-Kai` 的修改如下。

### 快进倍率与媒体加速改造

`Fast Forward A/B` 的倍率支持 `0.1` 到 `100.0` 的一位小数，小于 `1.0` 时按
减速使用。桌面端在 `Input → Fast Forward A/B: Speed` 中使用四位数字输入框，
末位作为小数点后一位；Android 端在输入设置中使用 `0.1` 到 `100.0` 的小数
输入框，并兼容旧版整数倍率配置。

`F1 → 追加功能 → 附加快进功能` 中提供三个默认关闭的独立开关：
`ExtraFastForwardBgm`、`ExtraFastForwardSe`、`ExtraFastForwardMovie`，
分别控制 BGM、SE 与视频（含影片声音）的快进加速。
媒体有效倍率结合快进倍率与 Maniac 目标 FPS 计算，低于 1 倍时钳制为 1 倍。
倍率不超过 10.0 倍时按实际倍率可听播放；严格大于 10.0 倍时静音。
BGM 静默期间跳过重采样与混音输出，只推进解码位置并维持循环、Ticks 与淡入淡出
状态；SE 在静音档位不启动。Windows 影片通过 DirectShow 设置速率与静音，不支持时
回退到 1 倍可听播放；Android 使用媒体时钟、SDL3 音频频率比、关键帧定位与有界
丢帧/解码预算，并在静音时关闭音频解码。网联对局强制 1 倍游戏速度时，媒体同样
保持 1 倍可听播放。

### PictureAlpha 透明混合

为 Maniac 图片加入 8 位 Alpha 透明混合，默认启用；
设置 `[Patch] PictureAlpha=0` 或使用 `--picture-alpha 0` /
`--no-picture-alpha` 可禁用。

### WQY 符号字形调整

保留 76 项 WQY 符号手工字形修改，并将 `U+00D7`（×）、`U+00F7`（÷）、
`U+2013`（–）调整为半角步进；手工修改保存在
`resources/wenquanyi/symbol_overrides.json`，可通过生成脚本复现。
`U+00B7`（·）由上游采用 Shinonome 半角字形。

### 移除内置推荐 SoundFont

移除 `ExtraRecommendedSoundFont` 开关、`recommended.sf2` 及对应预加载、
打包和解包逻辑，避免再分发授权不明确的第三方音色库。

### Player 界面主题与背景图案

Player 自身界面支持从配置目录的 `System` 子目录（Windows 通常为
`EasyRPG\Player\System`，与 `Font`、`SoundFont` 同级）读取自定义 System 图像，
并可在 `F1 → 追加功能 → 主题` 中选择；选择结果写入
`[Player] ExtraSystemTheme`。主题仅作用于 EasyRPG Player 自身界面
（如 Game Browser、设置、语言菜单等），不覆盖游戏内 System 与 System2；
进入游戏后仍由游戏当前 System 控制。图像缺失、无法读取或尺寸不合法时回退到
内置 System；Android 不提供主题入口。

背景图案支持平铺、拉伸和无图案三种模式，默认拉伸，通过
`[Player] ExtraSystemThemePattern`（`tile` / `stretch` / `none`）持久化。
窗口在绘制前同步主题与图案设置，未调用 Update 的帮助栏、关于页等界面也会
立即响应切换。

### 界面多语言化

新增独立的 Player 界面语言体系，与游戏内容翻译（`--language` / 游戏
`Languages`）解耦：

- 配置项 `[Player] UiLanguage` 默认 `auto`，按系统 Locale 选择内置语言包；
- 系统语言无法识别、语言包缺失或译文键缺失时回退 `en`；
- 首批内置 `en`、`zh-Hans`（简体中文）语言包，源文件位于
  `resources/i18n/ui/`；
- 语言包覆盖设置、游戏浏览器、标题与菜单、输入映射、名称/拼音输入、存档、
  导入进度、战斗选项、Actor 信息及 Debug 菜单、变量列表、字符串查看器、
  解释器与图片详情等 Player 界面；
- Windows 等桌面平台可在 `Engine → UI Language` 中选择
  “跟随系统 / English / 简体中文”；
- Android 原生界面继续使用系统 `values-*` 资源，C++ Player 界面同样跟随
  系统 Locale；
- 界面语言切换不需要重启，也不会重载游戏数据库、事件文本或存档。

### IME 输入

新增 `ExtraImeInput` 开关（默认关闭，位于 `F1 → 追加功能`），用于在角色名输入界面的
`<IME>` 页面调用系统输入法。IME 输入与 `ExtraPinyinInput` 互斥：启用 IME 时会自动
关闭拼音输入法，读取配置时若两者同时开启则以 IME 为准。配置写入 `[Player]` 段的
`ExtraImeInput`。

桌面平台通过 SDL2/SDL3 的平台文本输入事件接收组合文本与提交文本，支持系统候选窗口、
组合文本内实际光标位置显示与移动、退格、确认和 `Esc` 退出系统输入模式。提交文字
在写入名称前会按当前游戏编码和名称长度限制进行过滤。

## 版本与自动发布

在仓库根目录编辑 [RELEASE.md](RELEASE.md)：第一行填写 `# 年.月.当月序号`
（例如 `# 2026.9.1`），下面填写当前版本的 Markdown 更新日志。月份为 1–12，
序号从 1 开始，均不补零；CI 会校验格式和非空日志。

推送到 `my-feature-stable`，或手动运行 **Build and Release**，都会自动构建
Windows、Web 与 Android，并更新 GitHub Releases 中标记为预发布的 `nightly` 版本。
Release 标题为 `EasyRPG Player Kai Nightly`，移动标签 `nightly` 指向当次成功构建的提交。
日常提交到 `main` 只运行 Lint；需要发布 Nightly 时，再将 `main` 合入
`my-feature-stable`。

Nightly 的发布日志、`release-manifest.json`、提交来源和文件校验表均按上游格式生成。
Android 同时上传 `arm64-v8a`、`armeabi-v7a`、`x86_64` 三个 ABI 专用 APK 与
包含三者的 Universal APK（`EasyRPG-Player-Kai-nightly-android.apk`）。
所有平台固定使用同一个提交，全部成功后才发布；过时构建会跳过发布，等待新提交的构建。

Windows、Web 与 Android 任一失败都不会覆盖现有 `nightly`。
Nightly 会被后续成功构建覆盖，复现问题时请同时记录版本号与提交 SHA；
历史构建受 GitHub Actions 产物保留期限制。

这里的年月版本表示 Kai 分发版本；EasyRPG 上游基础版本以及 Android 的递增 versionCode
仍由各自构建配置管理。Android Nightly 默认使用仓库内的公开 `nightly-debug.keystore`
对非调试 Release APK 签名，不需要额外 Secrets；如需使用正式签名，可配置四个
`ANDROID_RELEASE_*` Secrets，方法见
[Android 发布签名](builds/android/release-signing.md)。
不要在未确认签名兼容性的情况下混用不同签名。

## 本地打包

本地标准打包入口以 Docker Desktop 为准，和 `.github/workflows/nightly-release.yml`
共用同一套仓库内脚本，不再维护旧的本地 VS / CMake 手动 zip 流程。先启动 Docker Desktop，然后在仓库根目录运行：

```powershell
.\builds\package-docker.ps1 all
```

也可以只打某个平台：

```powershell
.\builds\package-docker.ps1 web
.\builds\package-docker.ps1 android
```

脚本会先构建本地打包镜像 `easyrpg-player-kai-package:ubuntu24.04`，再把仓库挂载到容器里的 `/workspace`，
调用 `builds/ci/package-ubuntu-nightly.sh` 执行和 GitHub Workflow 相同的 Web / Android
Nightly 构建、校验和打包逻辑。首次构建会下载并生成 EasyRPG 工具链，时间会比较长；
后续会复用 `external/local-docker/` 下的工具链缓存。

默认输出到 `build/artifacts/`：

- `EasyRPG-Player-Kai-nightly-web.zip`
- `EasyRPG-Player-Kai-nightly-android.apk`（Universal）
- `EasyRPG-Player-Kai-nightly-android-arm64-v8a.apk`
- `EasyRPG-Player-Kai-nightly-android-armeabi-v7a.apk`
- `EasyRPG-Player-Kai-nightly-android-x86_64.apk`

Web ZIP 由 VIPRPG-ZH-Archive 的运行时导入脚本接入网站。网站负责将游戏安装到 OPFS，
并把 pack 与文件切片索引交给 `createEasyRpgPlayer`；
不再提供独立的 `games/default/` 页面或 `indexgen.php`。

Windows x64 的 `Player.exe` 由 GitHub Workflow 的 `windows-2022` job 调用
`builds/ci/package-windows-nightly.ps1` 生成；它依赖 Visual Studio 2022 runner 和
`x64-windows-static` vcpkg 工具链，不在本地 Linux Docker 容器里另建一套交叉编译流程。
标准分发产物以 GitHub Actions 或 Release 中的 `Player.exe` 为准。

Android Nightly 默认使用仓库内的公开 `nightly-debug.keystore` 对非调试 Release APK
签名；如设置了四个 `ANDROID_RELEASE_*` 环境变量或 Actions Secrets，则优先使用正式
签名，见 [Android 发布签名](builds/android/release-signing.md)。
普通开发仍可在 `builds/android` 中使用 `assembleDebug`。

Android 同时产出 `arm64-v8a`、`armeabi-v7a`、`x86_64` 三个 ABI 专用 APK 与
包含三者的 Universal APK；Universal APK 沿用上游文件名
`EasyRPG-Player-Kai-nightly-android.apk`。
所有 APK 均使用压缩的原生库并检查 100 MB 下载大小限制。

## 许可证

本仓库基于 EasyRPG Player 和 EasyRPG Player - Kai，按 GNU GPL v3 或更高版本授权，完整条款见 [COPYING](COPYING)。第三方组件、字体和词库分别遵循各自目录中的许可文件。
