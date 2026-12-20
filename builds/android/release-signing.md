# Android Release 签名

自动发版和 `builds/package-docker.ps1 android` 使用 `assembleRelease`，关闭 Java 与原生调试，输出 `arm64-v8a`、`armeabi-v7a`、`x86_64` 三个 ABI 专用 APK 和包含三者的 Universal APK。Universal Nightly APK 保持文件名 `EasyRPG-Player-Kai-nightly-android.apk`，ABI 专用包在文件名末尾附带对应 ABI 后缀。

## CI 配置

Nightly 默认使用仓库内公开的 `builds/android/nightly-debug.keystore` 对非调试 Release APK 签名，不需要额外 Secrets。若希望使用正式签名，在 GitHub Actions Secrets 中配置：

| Secret | 内容 |
| --- | --- |
| `ANDROID_RELEASE_KEYSTORE_BASE64` | 正式 keystore 文件的 Base64 编码 |
| `ANDROID_RELEASE_STORE_PASSWORD` | keystore 密码 |
| `ANDROID_RELEASE_KEY_ALIAS` | 签名密钥别名 |
| `ANDROID_RELEASE_KEY_PASSWORD` | 签名密钥密码 |

Gradle 先生成未签名的 Release APK；签名环境变量不会传入 Gradle。`builds/ci/sign-android-release.sh` 在未配置 Secrets 时使用公开 nightly keystore，在配置了四个 `ANDROID_RELEASE_*` Secrets 时解码正式 keystore 到容器临时目录，用 Android SDK 的 `apksigner` 签名并验证，结束时清理临时文件。签名材料不会写入仓库、构建缓存或上传产物。

只配置部分 `ANDROID_RELEASE_*` 变量会直接报错，避免混用正式与 nightly 签名。

## 本地打包

从安全位置读取正式 keystore 和密码，设置同名环境变量后运行：

```powershell
$env:ANDROID_RELEASE_KEYSTORE_BASE64 = [Convert]::ToBase64String([IO.File]::ReadAllBytes($keystorePath))
$env:ANDROID_RELEASE_STORE_PASSWORD = $credentials.storePassword
$env:ANDROID_RELEASE_KEY_ALIAS = $credentials.keyAlias
$env:ANDROID_RELEASE_KEY_PASSWORD = $credentials.keyPassword
try {
    .\builds\package-docker.ps1 android
} finally {
    Remove-Item Env:ANDROID_RELEASE_KEYSTORE_BASE64, Env:ANDROID_RELEASE_STORE_PASSWORD, Env:ANDROID_RELEASE_KEY_ALIAS, Env:ANDROID_RELEASE_KEY_PASSWORD
}
```

不要把实际密码写入 PowerShell 命令历史、脚本或公开仓库。未设置四个正式签名变量时会使用公开 nightly keystore。单独调用 Gradle 时，未设置 `RELEASE_STORE_FILE` 会生成未签名 APK；也可以用 `-PandroidUnsignedRelease=true` 强制不签名。开发用 `assembleDebug` 仍使用原来的调试密钥。

## 从旧 Debug 版迁移

正式签名与公开的 nightly 签名不同，不能直接覆盖安装。请先备份游戏存档及需要保留的数据，再卸载旧版并安装新版；安装后重新授权游戏目录。后续发行包必须继续使用同一份签名密钥，才能正常覆盖更新。
