# 参与贡献

感谢为本项目提交改进。提交前请先确认：

1. 问题可以在本仓库 `main` 分支复现。
2. 修改不包含未获授权的游戏素材、字体、音色库或其他第三方资源。
3. 保留现有的 GPL 许可头和第三方许可声明。

## 提交修改

- 使用清晰的中文提交信息，格式与上游保持一致。
- 一个提交只处理一个主题，避免混入格式化或无关改动。
- 新增或修改第三方资源时，请在提交中附上来源与许可证。

## 本地验证

- 运行发布元数据检查：`python builds/ci/release.py validate`
- 通过项目 CMake 配置运行 `test_runner_player`，确保全部单元测试通过。
- Windows 构建使用 `builds/cmake/build-windows.ps1`；Web / Android 构建使用 `builds/package-docker.ps1`。
- 修改工作流或发布脚本时，请检查 YAML / Shell 语法并说明无法执行的平台验证。
