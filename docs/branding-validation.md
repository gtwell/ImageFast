# ImageFast 品牌更新验证

日期：2026-09-12。

- 软件显示名称、窗口标题、产品元数据、清单身份、输出 EXE、配置文件和发布包均已更新为 ImageFast。
- 内置 imagegen 生成透明 PNG Logo；由原始 PNG 转换 16、24、32、48、64、128、256 像素 ICO，嵌入 EXE 并用于窗口及任务栏。
- Release 构建成功；CTest 1/1 通过；界面回归 59 项通过。人工检查截图确认标题、品牌文字和窗口图标显示正常。
- EXE：1,103,872 字节。SHA256：`FC24D2F20FE36A6C3CBAFD1CEE05B6C8993E51AE344CC5A515C3DA24A44D37DF`。
- 本次为名称及图标更新，没有重新执行 30 轮性能验收；validation.md 保留更名前构建的实测记录。

Logo 原始 PNG、多尺寸 ICO 及完整生成提示词见源码 assets 目录。设置文件现为程序旁的 ImageFast.ini；如需保留旧设置，可将旧 image_reader.ini 复制并更名为 ImageFast.ini。

## 名称精简更新

已移除标题栏、界面副标题和软件描述中的“图片查看与对比”，仅保留 ImageFast。重新构建成功；上方 59 项检查对应此前品牌更新构建。本次发布 EXE 为 1102848 字节，SHA256：A21E8FF35B11798885E03C49F14B934197F134C15E539DB283D3E0702A1DF0AC。
