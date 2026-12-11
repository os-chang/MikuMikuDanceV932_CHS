<div align="center">

# MikuMikuDanceV932_CHS

**最新的 MMD 官方汉化！以后会随 MMD 官方软件更新而更新。**
Simplified Chinese localization for MikuMikuDance 9.32.

[简体中文](#简体中文) · [English](#english)

</div>

---

<a id="简体中文"></a>

## 简体中文

### 关于本项目

本项目是 MikuMikuDance 9.32（64 位）的简体中文汉化，由 **os-chang** 制作与维护。

- **作者**：os-chang
- **汉化仓库**：https://github.com/os-chang/MikuMikuDanceV932_CHS

### 亮点

- **跟随官方版本发布汉化** —— MMD 官方出新版本，这里就会跟进做新版本的汉化。不是一次性快照，是长期维护。
- **优化导入项目文件的体验** —— 导入 `.pmm` 项目时，错误信息会同时显示英文模型名与日文模型名，名字直接读自 MMD 的模型记录，多模型逐个处理时不会错位；编码按字节特征自动识别（UTF-8 / Shift-JIS / GBK），日文模型名不再乱码；加载对话框的三个按钮也已汉化。
- **即将推出 Ray-MMD 汉化** —— Ray-MMD 的汉化正在准备中，不久后发布。

### 一并汉化的 MMEffect

主程序之外，随附的 **MMEffect.dll**（MME 特效插件）的菜单也已汉化。

需要说明：MME 的特效面板使用**自定义 Tab 控件**，文字由控件自绘而非标准菜单资源，这部分**无法汉化**，会保留原文。这是 MME 本身的绘制机制限制，不是遗漏。

### 安装

把仓库 `bin/` 目录整个复制到任意位置，双击 `MikuMikuDance.exe` 即可。`bin/` 已是完整运行环境，不需要先装官方版。

**文件名必须保持 `MikuMikuDance.exe`** —— MMEffect 通过 MMHack 硬编码按这个名字注入，改名会导致 MME 弹出 `Initialize error`。

### 使用

- 菜单和界面文字为简体中文，术语按 MMD 社区习惯（模型操作、骨骼操作、表情操作、帧操作等）。
- `bin/menu_zh.txt` 是 UTF-8 词表，格式 `原文=译文`，修改后重启生效。
- 帮助 → 版本信息里显示作者、仓库地址，以及本汉化完全免费、请勿从付费渠道获取的提示。

### 已知限制

- 视口里的蓝色 `local`、右上角 `MMEffect` 角标仍为英文（前者运行时生成，后者是品牌标识）。
- MME 特效面板的自定义 Tab 无法汉化（见上文）。
- `fps` 与 MMD 通用轴名 `Rx/Ry/Rz/Si/Tr` 保留英文。
- 静态补丁绑定当前 exe 的 SHA256；换官方版本需重新生成补丁。

### 构建

需要 MinGW-w64（x86_64）与 Python 3：

```bat
gcc -O2 -shared -o bin/chs_plugin.dll src/chs_plugin.c -luser32 -lcomctl32
python tools/embed_plugin.py
```

`embed_plugin.py` 以 `tools/MikuMikuDance.base.exe` 为输入，把插件导入表写进 exe，输出 `bin/MikuMikuDance.exe`。

### 许可

MIT。详见 [LICENSE](LICENSE)。

---

<a id="english"></a>

## English

### About

This is a Simplified Chinese localization of **MikuMikuDance 9.32** (64-bit),
created and maintained by **os-chang**.

- **Author**: os-chang
- **Repository**: https://github.com/os-chang/MikuMikuDanceV932_CHS

### Highlights

- **Tracks official MMD releases** — when MMD ships a new version, a matching
  localization is produced here. This is an actively maintained project, not a
  one-off snapshot.
- **Better project import** — when loading `.pmm` files, error messages show both
the English and Japanese model names. They are read directly from MMD's own model
record, so processing several models in a row never shows the wrong name.
Encoding is detected from the byte pattern (UTF-8 / Shift-JIS / GBK), so Japanese
names no longer turn into mojibake. The load dialog buttons are translated too.
- **Ray-MMD localization coming soon** — work on Ray-MMD is underway and will be
  released in the near future.

### MMEffect localization

The bundled **MMEffect.dll** has its menus translated as well.

One caveat: MME's effect panel uses **custom Tab controls** that draw their own
text rather than standard menu resources. That part **cannot be localized** and
remains in English. This is a limitation of MME's rendering, not an omission.

### Install

Copy the whole `bin/` folder anywhere and run `MikuMikuDance.exe`. It is a
complete, self-contained installation — no prior official install is needed.

**Keep the filename `MikuMikuDance.exe`** — MMHack hardcodes that name to inject
MMEffect. Renaming it causes `Initialize error`.

### Usage

- Menus and UI are in Simplified Chinese, using standard MMD community terminology.
- `bin/menu_zh.txt` is a UTF-8 dictionary in `original=translation` form; edit it
  and restart to apply.
- Help → About shows the author, repository link, and a notice that this
  localization is completely free and must not be obtained from paid channels.

### Known limitations

- The blue `local` label in the viewport and the `MMEffect` watermark stay in English.
- MME's custom Tab effect panel cannot be localized (see above).
- `fps` and the standard axis names `Rx/Ry/Rz/Si/Tr` stay in English.
- The static patch is bound to the current executable's SHA256; new upstream
  versions require regenerating the patch.

### Build

MinGW-w64 (x86_64) and Python 3 required:

```bat
gcc -O2 -shared -o bin/chs_plugin.dll src/chs_plugin.c -luser32 -lcomctl32
python tools/embed_plugin.py
```

`embed_plugin.py` takes `tools/MikuMikuDance.base.exe` as input, injects the
plugin import descriptor, and writes `bin/MikuMikuDance.exe`.

### License

MIT. See [LICENSE](LICENSE).
