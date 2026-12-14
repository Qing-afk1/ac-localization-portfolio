# AssaultCube 引擎级汉化与武器系统改造

这是我**一个人独立完成**的 AssaultCube 改版，所有改造和制作均由我自己完成，没有其他人参与：

- 修改 C++ 游戏引擎，重写字体层、文本处理与中文运行环境；
- 自己生成中文字库，完成界面文本的抽取、翻译与回写；
- 自己制作武器皮肤、自制 3D 匕首和 Blender → md3 导出器；
- 自己整合资源、配置、可玩版本，并完成 Windows 免安装包的打包与发布。

> 底子是开源项目 **AssaultCube 1.3.0.2**（freeware，源码公开）；
> 我在它的源码与素材之上独立完成了上述全部改造。原始引擎与素材的授权见 [NOTICE.md](NOTICE.md)。

![主菜单](screenshots/01-main-menu.jpg)

## 试玩

**⬇️ [直接下载 AssaultCube 中文增强版 v1.0](https://github.com/Qing-afk1/ac-localization-portfolio/releases/download/v1.0/AssaultCube-CN-v1.0.zip)**（63.6 MB，Windows）

推荐直接打开 **[作品页](https://qing-afk1.github.io/ac-localization-portfolio/)**：桌面端首屏就是下载入口，手机端会给出“复制链接到电脑”的提示。下载后先全部解压，再双击 `启动.bat`，无需安装或编译。
含全中文界面、44 张地图中文名、自制 3D 匕首、5 套武器皮肤、画质拉满配置。

> 为什么不能直接在浏览器里玩：这是编译好的 C++ / OpenGL 桌面程序（`.exe`），
> GitHub Pages 只能托管静态网页，浏览器无法执行 PE 二进制。
> 要真正网页化需要 Emscripten 把引擎移植到 WebGL，工程量远超本次改造。
> 折中方案：下面的在线 3D 查看器 + 下载版。

## 预览与 3D 模型

🔗 **[作品页](https://qing-afk1.github.io/ac-localization-portfolio/)** 首屏展示从发布包解压后实际启动的画面；下方可以旋转、缩放查看自制匕首的**高精度外观模型（59,999 三角面）**。真正写入游戏引擎的是优化后的 **2,999 面**版本。

> 桌面 C++ 游戏本身不能直接在浏览器里跑（Cube 引擎是 OpenGL 固定管线 + SDL2）。
> 想试玩可以下载 `可玩版本.zip`（Windows），或看下面的截图。

## 技术栈

`C++` · `OpenGL 固定管线` · `SDL2` · `CubeScript` · `Blender Python` · `Python (Pillow / numpy)` · `MSVC 2022`

## 做了什么

### 1. 引擎字体层重写（C++）

原引擎的字体是**按 ASCII 字节索引的位图字库**，上限 256 个字形，中文根本进不了渲染流程。

- `font::chars` 定长表 → 按 Unicode 码位索引（65536 项）
- 新增 `fontcharat <码位>` 指令，字库定义不再依赖顺序赋值
- 重写全部文本遍历：`TEXTSKELETON` / `TEXTWORDSKELETON` / `text_bounds` / `text_pos` /
  `cutcolorstring` / `filterunrenderables` 改为 UTF-8 逐码位推进
- 修掉词边界索引落在 UTF-8 续字节上导致「每个字符串首字丢失」的问题

### 2. 拆掉引擎的 7-bit 截断（C++）

`filterrichtext()` 里有一行 `c &= 0x7F;`，把所有带引号的脚本字符串压成 7 位 ASCII。
中文在 cfg 里全部变成乱码（「自」→「h」），这是汉化后界面错乱的真因。

### 3. 中文字库生成（Python）

微软雅黑 → 3911 字形图集（4096×4096）+ `fontcharat` 定义；
default / mono / serif 三个字体共用同一图集，避免 HUD 切字体时中文消失。

### 4. 汉化管线（Python + CubeScript）

- 抽取/回写工具识别 9 种菜单指令，正确处理引号串、方括号串、`\i\3` 图标、`\fN` 颜色转义
- 翻译并回写 **780+ 条**界面文本：主菜单、多人、单人、机器人、地图编辑全部子菜单、
  设置六页、服务器浏览器、账号验证、音量音效、地图授权协议
- 引擎内文本用 C++ 侧对照表处理，编译时加 `/utf-8` 保证字面量编码

### 5. 武器皮肤系统（Python）

按 UV 明度重映射 + 程序化迷彩 / 刃口发光，一套脚本产出 5 种风格、覆盖 21 张贴图，打包成可切换 mod。
关键点：原贴图整体偏暗，直接映射会全黑，必须先做 2%–98% 分位拉伸。

![皮肤方案](screenshots/04-weapon-skins.jpg)

### 6. Blender → md3 导出器 + 自制 3D 武器

Blender 5.3 没有 md3 支持，自己写了一个：

- 解析引擎的 md3 语义：int16 顶点、1/64 单位、`AC.x = md3.Y / 1024` 的轴换算
- PCA 求主轴，把模型对齐到原武器坐标系（长轴 → `md3.Z`）
- 从原版 md3 的**手套顶点逐帧反解手部刚体变换**（Kabsch 最小二乘配准），
  把同一变换套到自制刀身 —— 刀把与手刚性绑定
- 21 帧烘焙、双 surface（weapon + hands）、按引擎镜像规则处理三角绕序
- 原始模型 998,419 顶点 → 减面到 **2,999 三角面** 入引擎

![自制匕首](screenshots/06-knife-in-hand.jpg)

## 三个卡住过的技术难点

**① 模型加载成功却完全不可见**

引擎日志显示网格读入、条带生成都正常，屏幕上什么都没有。
在加载器里加了一段「加载后顶点包围盒」dump 与原版对比，发现我按 md3 **帧头 bounds**
（个位数）对齐，而真实顶点量级是**几百** —— 差了约 100 倍，模型整个缩在摄像机内部。
排查了 6 轮才定位。

**② 中文只在部分界面生效**

不带引号的菜单项正常、带引号的乱码。顺着解析链找到 `filterrichtext()` 的 `c &= 0x7F`。

**③ 刀只有一半在动**

第一版把旋转轴心放在刀尖，导致刀尖钉住、刀柄在甩。改成从手套顶点反解手部刚体运动后，
刀把到手部质心的距离全程恒定在 373.4–374.1（改之前波动 360–400）。

## 仓库内容

```
patches/engine-unicode-text.patch   引擎改动（4 个 C++ 文件 + 工程配置）
tools/make_cjk_font.py              中文字形图集 + fontcharat 生成
tools/menus_text.py                 菜单文本抽取 / 回写
tools/make_weapon_skins.py          武器皮肤生成（明度重映射 + 程序化图案）
tools/export_follow.py              Blender → md3 导出（含手部刚体驱动）
tools/pack_blade.py                 模型与贴图打包进游戏目录
docs/项目说明.md                     完整说明
screenshots/                        界面与效果截图
```

## 复现

需要 AssaultCube 1.3.0.2 源码、MSVC 2022（含 Windows SDK）、Blender 5.x、Python 3.12。

1. `git apply patches/engine-unicode-text.patch`
2. 用 `tools/make_cjk_font.py` 生成字库，放进 `packages/misc/`，并在 `config/font.cfg` 末尾 `exec config/font_cn.cfg`
3. `tools/menus_text.py extract` → 翻译 → `apply`
4. MSBuild 编译（工程需加 `/utf-8`）
