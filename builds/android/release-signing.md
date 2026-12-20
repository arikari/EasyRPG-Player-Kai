# Android Release 签名

自动发版和 `builds/package-docker.ps1 android` 使用 `assembleRelease`，关闭 Java 与原生调试，保留四种 CPU 架构。APK 文件名为 `EasyRPG-Player-Kai-nightly-android.apk`；编号正式版会将 `nightly` 替换为版本号。

## CI 配置

签名材料不存放在本仓库中。需要发布 Android 版本时，由维护者在 GitHub Actions Secrets 中配置：

| Secret | 内容 |
| --- | --- |
| `ANDROID_RELEASE_KEYSTORE_BASE64` | 正式 keystore 文件的 Base64 编码 |
| `ANDROID_RELEASE_STORE_PASSWORD` | keystore 密码 |
| `ANDROID_RELEASE_KEY_ALIAS` | 签名密钥别名 |
| `ANDROID_RELEASE_KEY_PASSWORD` | 签名密钥密码 |

Gradle 先生成未签名的 Release APK；签名环境变量不会传入 Gradle。`builds/ci/sign-android-release.sh` 将 keystore 解码到容器临时目录，用 Android SDK 的 `apksigner` 签名并验证，结束时清理临时文件。签名材料不会写入仓库、构建缓存或上传产物。

未配置这四个 Secrets 时，`Build and Release` 的 Windows 与 Web 构建仍会正常运行，但 Android 和发布任务会失败。

## 本地打包

从安全位置读取 keystore 和密码，设置同名环境变量后运行：

```powershell
$env:ANDROID_RELEASE_KEYSTORE_BASE64 = [Convert]::ToBase64String([IO.File]::ReadAllBytes($keystorePath))
$env:ANDROID_RELEASE_STORE_PASSWORD = $credentials.storePassword
$env:ANDROID_RELEASE_KEY_ALIAS = $credentials.keyAlias
$env:ANDROID_RELEASE_KEY_PASSWORD = $credentials.keyPassword
try {
    .uilds\package-docker.ps1 android
} finally {
    Remove-Item Env:ANDROID_RELEASE_KEYSTORE_BASE64, Env:ANDROID_RELEASE_STORE_PASSWORD, Env:ANDROID_RELEASE_KEY_ALIAS, Env:ANDROID_RELEASE_KEY_PASSWORD
}
```

不要把实际密码写入 PowerShell 命令历史、脚本或公开仓库。单独调用 Gradle 时，未设置 `RELEASE_STORE_FILE` 会生成未签名 APK；也可以用 `-PandroidUnsignedRelease=true` 强制不签名。开发用 `assembleDebug` 仍使用原来的调试密钥。

## 从旧 Debug 版迁移

正式签名与旧版公开的 nightly 调试签名不同，不能直接覆盖安装旧版。请先备份游戏存档及需要保留的数据，再卸载旧版并安装新版；安装后重新授权游戏目录。后续 Release 必须继续使用同一份正式密钥，才能正常覆盖更新。
