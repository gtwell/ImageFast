# 第三方组件与素材

ImageFast 自有代码采用根目录 [LICENSE](LICENSE) 中的 MIT 许可证。第三方组件保留各自许可，根目录许可证不替代这些许可。

| 组件 | 版本 | 用途 | 许可与来源 |
| --- | --- | --- | --- |
| libwebp | 1.6.0 | WebP 解码与动画 | BSD 类许可，另附 PATENTS；[上游源码](https://chromium.googlesource.com/webm/libwebp/) |
| miniz | 3.1.2 | ZIP 索引和解压 | MIT；[上游源码](https://github.com/richgel999/miniz) |

完整许可放在 [third_party/licenses](third_party/licenses)，源码归档位于 `third_party/`，CMake 使用 SHA-256 校验。发布包的 `licenses/` 同时携带相应许可。

使用项目附带配置的 Zig 工具链构建时，发布脚本另行附带 Zig、libc++、libc++abi、libunwind 与 MinGW 的许可。`.tools` 不属于源码发布内容；使用其他工具链时应保留其要求的分发声明。

`assets/ImageFast-logo.png` 与 ICO 来自本项目记录的图像生成与后续处理，提示词及处理说明见 [素材说明](assets/ImageFast-logo-prompt.md)。这些项目素材随仓库的 MIT 许可证提供；第三方名称及标识不因此成为本项目资产。
