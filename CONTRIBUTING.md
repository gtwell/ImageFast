# 参与 ImageFast

欢迎提交问题、改进文档和 Pull Request。提交的代码采用项目的 [MIT 许可证](LICENSE)，第三方代码须保留原许可证和来源。

## 提交问题

请说明 ImageFast 版本、Windows 版本、显示缩放比例、复现步骤、预期行为和实际结果。图片或 ZIP 问题尽量使用自制的最小样本；请勿上传私人照片、敏感路径或未经授权的文件。

功能建议请说明使用场景。项目侧重原生 Windows 看图和图片对比；其他格式优先交给外部程序。

## 本地开发

推荐 Windows x64、Visual Studio 2022（“使用 C++ 的桌面开发”及 Windows SDK）、CMake 3.24+。在项目根目录执行：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

生成测试数据需要 Python 3.10+：

```powershell
python -m pip install -r requirements-dev.txt
python scripts/make-fixtures.py
python scripts/make-zip-fixtures.py
build/Release/reader_tests.exe test-output/fixtures
build/Release/archive_tests.exe test-output/fixtures
```

Ninja 和项目的 Zig 备用工具链使用方法见 [README](README.md#构建)。界面检查脚本默认读取 `build/ImageFast_test.exe`，请使用单配置构建目录；在自己的交互式桌面运行，不要在操作私人文件时运行 UI 自动化。剪贴板测试也只应在隔离的测试会话中运行。

更换项目目录名称后，旧 `build` 内的 CMake 缓存仍记录旧路径。请使用全新的构建目录，例如 `-B build-msvc`，并同步替换后续命令中的 `build`；不要编辑生成的 CMake 缓存来迁移。

## 提交更改

1. 一个 PR 聚焦一项改动，沿用现有 C++20 / Win32 结构。
2. 说明问题和改动后的行为；界面变更附截图，错误修复附复现步骤。
3. 运行与改动相关的检查，写明结果；未执行的检查直接说明。
4. 不提交工具链、构建产物、个人 INI、测试输出或私人文件。新增依赖应固定版本、校验归档并附许可。

维护者发布前请检查 [开源发布清单](docs/open-source-release.md)。
