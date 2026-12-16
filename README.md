# AssaultCube 紫电夜行版 3.0 · 多模式 FPS

[实机画面与玩法](https://qing-afk1.github.io/ac-localization-portfolio/) · [下载 Windows 版](https://github.com/Qing-afk1/ac-localization-portfolio/releases/download/v3.0/AssaultCube-Nightfall-v3.0-Windows.zip) · [版本说明与校验值](https://github.com/Qing-afk1/ac-localization-portfolio/releases/tag/v3.0)

> **新上线 · 末日逃生《末班车 03:17》｜胆小勿入**
>
> 旧城停电，街角的电话响了。接听时，身后的脚步越来越近。含突脸与突然音效，选关时可切换为缓和模式。

这是基于 AssaultCube 1.3.0.2 的非官方免费模组。下载 Windows 版后完整解压，双击「启动.bat」。在中文主菜单选择「单人游戏」进入枪战或计时挑战，也可以直接进入「恐怖逃生 · 末班车」。

![末班车实机画面](docs/assets/last-creep.jpg)

## 枪战与旧城夜战

- **快速对局与旧城夜战**　沿用原版机器人对战系统，提供经典地图与霓虹旧城两种开局选择。每局 5 分钟，对阵 5 名中等难度的机器人。
- **自定义对局**　可选个人死斗、团队死斗、最后幸存、团队生存等玩法，自定地图、人数和难度。个人档案保留最近 5 场完整机器人对局的成绩。

## 旧城计时挑战

「南街初夜」「末班列车」「环城夜行」三条路线各自计时。按顺序穿过光环，根据完赛时间获得金、银或铜牌。个人档案分别保存每条路线的最佳用时和完成次数。

## 恐怖逃生 · 末班车 03:17

「断电之夜」「别回头」「最后一班」分别采用持续追踪、注视停步和周期加速三种追逐规则。合闸、接听电话，在限时内赶到车站。

![停电街区实机](docs/assets/last-dark.jpg)

## 实现

- [末班车逻辑](nightfall/lasttrain.h) 包含街区网格寻路、视线判断、交互、惊吓、结算和本地存档。
- [夜行版界面与计时逻辑](nightfall/nightfall.h) 负责中文菜单、单人对局记录、路线计时、奖牌评定和 OpenGL 绘制。以上为改版模块源码，需集成至引擎，无法单独编译。
- 原始游戏文件和改版分别放在 original 与 nightfall 目录，存档在 home 目录。版权信息见 [NOTICE.md](NOTICE.md)。

## 早期版本的改造记录

## 预览与 3D 模型

🔗 **[作品页](https://qing-afk1.github.io/ac-localization-portfolio/)** 首屏展示夜行版实机画面；下方可以旋转、缩放查看自制匕首的**高精度外观模型（59,999 三角面）**。真正写入游戏引擎的是优化后的 **2,999 面**版本。

> 桌面 C++ 游戏本身不能直接在浏览器里跑（Cube 引擎是 OpenGL 固定管线 + SDL2）。
> 想试玩可以下载 `AssaultCube-Nightfall-v3.0-Windows.zip`（Windows），或看下面的截图。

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
