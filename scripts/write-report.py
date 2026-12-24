"""Assemble an auditable report from finished benchmark and UI result files."""
from pathlib import Path
import json, shutil, hashlib, sys
project=Path(__file__).resolve().parent.parent
source=project/(sys.argv[1] if len(sys.argv)>1 else 'test-output/benchmark-final')
dest=project/'docs/performance';dest.mkdir(parents=True,exist_ok=True)
summary=json.loads((source/'summary.json').read_text())
for file in source.glob('*.csv'):shutil.copy2(str(file),str(dest/file.name))
shutil.copy2(str(source/'summary.json'),str(dest/'summary.json'))
shutil.copy2(str(project/'test-output/ui/results.json'),str(dest/'ui-results.json'))
environment=json.loads((dest/'environment.json').read_text(encoding='utf-8-sig'))
binary=(project/'build/ImageFast.exe').read_bytes();environment['binary_sha256']=hashlib.sha256(binary).hexdigest();environment['binary_bytes']=len(binary)
(dest/'environment.json').write_text(json.dumps(environment,ensure_ascii=False,indent=2),encoding='utf-8')
names={'jpeg':'JPEG · 4000×3000','png':'PNG · 2400×1800','webp':'WebP · 1200×900','four':'四图并排 · JPEG×2 + PNG + WebP','wide':'宽图 PNG · 20000×64'}
def pair(d,key):
    m=d[key]
    return '—' if not m['n'] else '%.1f / %.1f'%(m['p50'],m['p95'])
lines=[];first=[];cadence=[]
for key,d in summary.items():
    if d['interactive_ms']['n']!=30:raise RuntimeError('Incomplete benchmark: '+key)
    lines.append('| %s | %s | %s | %s |'%(names[key],pair(d,'interactive_ms'),pair(d,'first_image_ms'),pair(d,'cached_switch_ms')))
    first.append('| %s | %.1f | %.1f |'%(names[key],d['interactive_ms']['first'],d['first_image_ms']['first']))
    cadence.append('| %s | %.2f | %.2f |'%(names[key],d['draw_p95_ms']['max'],d['frame_interval_p95_ms']['p95']))
ui=json.loads((dest/'ui-results.json').read_text())
if not all(x['pass'] for x in ui):raise RuntimeError('UI failures present')
normal=[summary[k] for k in ('jpeg','png','webp')]
startup=max(d['interactive_ms']['p95'] for d in normal);loaded=max(d['first_image_ms']['p95'] for d in normal);switch=summary['jpeg']['cached_switch_ms']['p95']
text='''# 验证与性能报告

测试日期：2026-09-12。以下为本机实际采样；原始 CSV、汇总 JSON、环境和界面测试记录在 `docs/performance/`。

## 环境与方法

- Windows 10 专业版 19045，Intel Core i5-10400，32 GB RAM，Intel UHD Graphics 630（驱动 27.20.100.8783）。
- 程序与测试图片均从 C 盘 UMIS RPJTJ256MEE1OWX NVMe SSD 读取。项目所在 D 盘是 HDD，未用它作为正式速度测试盘。
- Clang 18.1.6 / Zig 0.13.0，C++20，Release `-O3`。EXE 为 Windows GUI x64，已去除调试目录；动态导入仅为 Windows 自带 DLL（包括系统 UCRT），不需要额外安装运行时。
- 每组串行启动 30 个全新进程，共 150 次。使用自生成图片，没有使用或上传用户照片。正常桌面环境，未关闭用户后台应用。
- 没有清空系统文件缓存，也没有重启机器。下表“首次”指每组第一轮，**不是经过缓存清空的冷启动**。P50/P95 使用全部 30 轮，每组首轮另外列出。
- 可交互时间：进程创建至窗口首次同步绘制完成、消息循环即将开始；首图时间：图片完成一次 Direct2D 绘制。四图组等待四张均完成。
- 缓存切图：等候邻图预加载后，执行目录内切换到首次完整绘制，仅计入确认命中解码缓存的请求。四图模式不翻目录，因此该项为“—”。
- 每轮另测试 120 次连续缩放和平移，记录绘制耗时和重绘完成时间间隔。**这是应用绘制测量，不是显示器实际呈现或输入到光子的测量。**

## 启动和切图

单位为毫秒；每格为 **P50 / P95**。

| 场景（每组 30 次） | 窗口可交互 | 首图完成 | 已缓存邻图切换 |
| --- | ---: | ---: | ---: |
'''+ '\n'.join(lines)+'''

常见单图场景中，可交互 P95 最大为 **%.1f ms**（目标 ≤300），首图 P95 最大为 **%.1f ms**（目标 ≤800）；12MP JPEG 的缓存切图 P95 为 **%.1f ms**（目标 ≤50）。结果仅适用于上述样本和本机环境。

每组第一轮单独记录：

| 场景 | 可交互（ms） | 首图（ms） |
| --- | ---: | ---: |
'''%(startup,loaded,switch)+'\n'.join(first)+'''

## 绘制与帧间隔

| 场景 | 单轮绘制 P95 的最大值（ms） | 各轮重绘间隔 P95 的 P95（ms） |
| --- | ---: | ---: |
'''+ '\n'.join(cadence)+'''

采用 16 ms 的进程内等待定时器驱动基准动画，支持时使用高精度模式，不修改系统多媒体定时精度。绘制耗时与约 16.7 ms 的 60 FPS 预算进行比较；重绘间隔仍受 Windows 调度和桌面负载影响，存在尾部抖动，不能宣称严格无掉帧的 60 FPS。实际显示帧率尚未使用 PresentMon 或外部设备验证。

## 功能验证

- 核心测试及图片解码测试通过：自然排序、缩放锚点、旋转平移、按字节 LRU、过期 generation、文件缺失/损坏、取消请求、各格式预览和完整解码。
- JPEG EXIF 1–8 全部与独立像素参考比较；GIF disposal 3、有限循环、动画 WebP、透明度预乘均有检查。
- **%d 项界面检查通过**：跨文件夹四图、同步开关、三种模式、透明度 0/100%%、交替计时和暂停、快速翻图、原尺寸、旋转、全屏、移除、退出对比、动画暂停和重播、中文路径、超过 260 字符路径、错误显示。
- 已检查实际窗口截图：空白状态、单图、三/四图、叠加、交替、软件渲染、设备资源重建和 150%% 布局。
- 高 DPI 与设备丢失使用测试入口模拟布局及资源重建；没有真实跨显示器迁移或触发显卡驱动复位。Windows 11 和无写权限安装目录的交互未在本机实测。
- 文件选择器、拖放入口已实现；自动测试主要经命令行添加图片，未逐项自动操作系统文件选择器。

## 边界与交付

- 256 MiB 是解码 LRU 预算，不是进程总内存限制。单张静态解码表面超过 512 MiB 时降采样；极大动画超出资源限额会提示错误。
- 20,000×64 的宽图单独报告；它只有 1.28MP，用于验证长边处理，不能代替百兆像素照片压力测试。
- 未实现编辑保存、文件管理、RAW/HEIC/AVIF/SVG、目录自动配对；这些不属于本版范围。
- 便携包只含正式 EXE、使用说明、报告和第三方许可，不包含测试程序、编译工具链、符号或测试图片。源码包另行提供，内含校验固定版本的 libwebp 源码归档。
- 正式 EXE：**%d 字节**。SHA-256：`%s`。
'''%(len(ui),len(binary),environment['binary_sha256'])
(project/'docs/validation.md').write_text(text,encoding='utf-8')
release=project/'test-output/benchmark-postfix'
if (release/'summary.json').exists():
    shutil.copytree(str(release),str(dest/'release-check'),dirs_exist_ok=True) if sys.version_info>=(3,8) else None
    if sys.version_info<(3,8):
        (dest/'release-check').mkdir(exist_ok=True)
        for f in release.iterdir():shutil.copy2(str(f),str(dest/'release-check'/f.name))
    checked=json.loads((release/'summary.json').read_text())['jpeg']
    note='''

## 交付版本补充验证

主表 150 次性能采样构建的 SHA-256 为 `%s`。采样期间的最终检查发现并修正了 GIF 透明标记的 `VT_BOOL` 读取；该改动不在主表静态 JPEG/PNG/WebP 的执行分支中。为明确区分构建版本，交付 EXE 另在同一 SSD 上完成 **30 次 12MP JPEG 复测**，数据见 `docs/performance/release-check/`：

| 交付版 JPEG | 窗口可交互 P50/P95（ms） | 首图 P50/P95（ms） | 缓存切图 P50/P95（ms） |
| --- | ---: | ---: | ---: |
| 30 次 | %s | %s | %s |

全部核心和界面回归在透明 GIF 修复后重新通过。其余四个场景对交付版另做单次冒烟验证，不能替代各自 30 次统计；主表保留原始测量版本，未将旧构建数据冒充新构建的重新采样。
'''%(environment['benchmark_binary_sha256'],pair(checked,'interactive_ms'),pair(checked,'first_image_ms'),pair(checked,'cached_switch_ms'))
    (project/'docs/validation.md').write_text(text+note,encoding='utf-8')
smoke=project/'test-output/benchmark-postfix-smoke'
if smoke.exists():
    (dest/'release-smoke').mkdir(exist_ok=True)
    for f in smoke.iterdir():shutil.copy2(str(f),str(dest/'release-smoke'/f.name))
print('Wrote docs/validation.md and source-backed performance records')
