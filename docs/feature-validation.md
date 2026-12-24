# ImageFast 1.9.1 功能验证

验证日期：2026-10-21。以下结果来自本次 Release 构建与自生成图片，没有使用用户图片。

## 本次结果

- `cmake --build build --parallel 4`：正式程序、测试程序及测试工具构建成功。
- `build/reader_tests.exe test-output/fixtures`：307411 项断言通过，覆盖解码、EXIF、动画、排序、缓存以及新增的组合筛选规则。
- `ctest --test-dir build --output-on-failure`：核心测试通过。
- `build/clipboard_tests.exe test-output/fixtures`：在独立 Windows window station / desktop 验证多路径 Unicode 文本、多文件 CF_HDROP、复制操作标记、中文文件夹路径、文件夹与文件混合复制，以及失败时保留已有剪贴板。测试不会写入用户所在桌面的剪贴板。
- `python scripts/search-smoke.py`：56 项检查通过，覆盖中文搜索、不区分大小写、JPEG 两种扩展名、格式与方向组合、未知尺寸、空结果、清除筛选、筛选后全屏翻图、退出保留条件、取消删除、筛选结果批量删除、删除后刷新，以及单图删除不沿用列表多选；新增三个查看方式按钮、目录与搜索同一行、普通/窄窗口/150% DPI 下控件无重叠，以及确认窗口使用“删除”标题的检查。
- `python scripts/browser-smoke.py`：145 项原有浏览检查通过，包含原有重命名、删除、无效路径、主题与 DPI 验证。
- `python scripts/workflow-smoke.py`：49 项工作流检查通过。

截图及原始检查结果生成在 `test-output/search-ui`、`test-output/search-results.json`、`test-output/browser-ui` 和 `test-output/workflow`。新增搜索界面已检查明暗主题截图。

## 行为边界

搜索作用于当前文件夹，不递归检索子目录。方向筛选需要后台读取尺寸，损坏或尺寸未知的文件不出现在该筛选结果中。目录树文件夹支持“复制文件夹”和“复制路径”，文件复制保留原文件内容，不再提供像素复制入口。目录与搜索筛选共用一行；查看方式使用三个常驻按钮。

批量删除使用 Windows 回收站，执行前确认；后台主图、预读和尺寸解码会话会释放文件占用，操作后恢复剩余图片加载。部分删除失败会根据实际结果刷新列表并提示。本次未进行新的性能基准测试，旧性能报告不代表 1.9.1 的重新测量。
