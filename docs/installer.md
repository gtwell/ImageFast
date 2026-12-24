# 安装版和便携版

运行 scripts/build-installer.ps1 同时生成 win64.zip、setup.exe 和源码 ZIP。需要预先构建应用，安装 NSIS 后可通过 -MakeNSIS 指定 makensis.exe 路径。安装器使用 NSIS Unicode、LZMA 压缩及简体中文向导，构建脚本显式使用 UTF-8。

默认按当前用户安装到 LocalAppData/Programs/ImageFast，支持自选目录、开始菜单和可选桌面快捷方式。安装器按当前用户注册 ImageFast 的 ProgID、OpenWithProgids、SupportedTypes 和 Default Apps Capabilities，覆盖 JPEG、PNG、BMP、WebP、GIF；它只让 ImageFast 出现在“打开方式”和“默认应用”候选项中，不直接篡改受 Windows 保护的用户默认关联。安装版和便携版使用相同的应用 EXE。卸载逐项移除 ImageFast 的程序文件、快捷方式、候选关联及卸载注册信息，保留 INI、其他用户文件和其他软件的关联。

2026-09-12 验证：编译安装器无警告；在项目独立测试目录完成静默安装、应用哈希核对、注册信息核对及图片启动测试。另一次安装验证了开始菜单快捷方式、卸载注册信息与快捷方式清理、INI 和其他用户文件保留。首次测试中基准模式未生成 INI，因此改用预先写入的 INI 验证保留行为。未以交互方式逐页操作安装向导。

2026-09-14 的 1.3.3 验证：安装器成功编译；静态矩阵检查确认六种扩展均同时写入 Capabilities、SupportedTypes、OpenWithProgids，并具有对应卸载项和带引号的打开命令。测试机已存在 ImageFast 用户安装，因此没有覆盖其注册信息执行本版静默安装；最终安装包仍需由用户正常升级安装后才会刷新“打开方式”候选列表。

构建工具参考：[NSIS 命令行文档](https://nsis.sourceforge.io/Docs/Chapter3.html)。本机构建工具为 electron-builder-binaries 提供的 NSIS 3.0.4.1，安装器无需目标电脑安装该工具。
