# 万象沙盘 2.0 · 追踪一生

[English edition](https://github.com/andyclm/wanxiang-sandbox/tree/english) · [国内社区玩法](https://ai-passport.folotoy.cn/plays/3680/) · [按键](#按键) · [离线试玩](#在电脑上试玩) · [构建固件](#构建固件)

记住河边的一面小旗，让时间走过一百年。村外也许筑起了城墙，河流改了道，城头也换了旗。再把镜头拉近，看看是谁在河边盖了第一座小屋。

《万象沙盘》是一款为 FoloToy AI Passport 开发的离线像素沙盘。世界会自己演化。你可以把它放在桌上看上百年的变迁，也可以放慢时间，只跟着一个人走。

<p align="center">
  <img src="assets/guide/01-century.png" width="46%" alt="同一个世界诞生时与一百年后的地图对照">
  <img src="assets/guide/02-day-night.png" width="46%" alt="昼间的城镇和夜里的港口">
</p>

## 从山河到一家人

- **看世界自己生长。** 四季交替，牧群吃草，狼群穿过雪地。村民伐木、建房、开田，聚落渐渐长成城堡和工业城镇。商船可能遭遇海盗，军队会集结、围城、撤退。
- **跟着一个小人。** 地图上按确定，选择「追踪一生」，从六个家族中挑人。金色箭头下的小人会长大、谋生、成家。跟随时按确定，打开「一生年谱」回顾往事，也能回看上代或跟随后人。
- **动手改变世界。** 在地图菜单选择降雨、造林、火山、洪水、野火或建国。用上下键移动，按确定逐步选定落点。打开「今昔对照」比较初始和当前地貌。
- **读一段历史。** 从「大事记」定位事件，翻「世界日报」了解贸易与发现，进「列国志」查看各国兴衰。

<p align="center">
  <img src="assets/guide/03-life-story.png" width="46%" alt="江川从樵夫到国君的一生年谱">
  <img src="assets/guide/04-next-generation.png" width="46%" alt="江川去世后继续跟随女儿江禾">
</p>

图中是同一局游戏里的两代人。江川在十六岁时进林伐木，四十六岁时建国。他去世后，跟着女儿江禾，又回到了河边的田里。配图由游戏渲染画面和图注组成。

## 按键

标准版和 Motion 版均用三个按键，无需体感、手柄或网络。长按约半秒。

| 按键 | 地图 | 追踪人物 | 长按 |
| --- | --- | --- | --- |
| 上 | 切换地理、近景、疆域、山川 | 回到全图 | 暂停或继续 |
| 下 | 调整速度 | 调整速度 | 隐藏或显示界面 |
| 确定 | 打开菜单 | 查看生平 | 地图上保存，子页中返回 |

菜单内用上下键选择，按确定进入。运行中约每两分钟自动保存，关机前可以长按确定保存。选择并确认「新世界」会替换当前世界。网页与掌机分别存档。

本分支为中文修复版。长按下键隐藏界面后，全图的海面自然延伸，近景和人物追踪会显示上下栏原本遮住的景物。

## 在电脑上试玩

以下命令在仓库根目录运行。使用 Python 3.11 和 Zig 的 Python 发行包，试玩版与掌机共用 C 语言模拟和绘制代码。

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install ziglang==0.14.1
python tools/tide_preview.py
deactivate
```

在浏览器中打开 `build/万象沙盘2.0.html`。可用方向键 ↑、↓ 和 Enter，也可点击页面按键。浏览器需允许本地存储才能续玩。生成后可离线打开。

## 构建固件

目标为 ESP32-C3，8 MB Flash。先安装并激活 ESP-IDF 5.5.3，在具有 Bash、Python 3 和 C11 编译器的环境中运行。首次构建需要下载锁定的组件。字体字模已包含在源码里。

```sh
./tools/validate.sh --static     # 字体和游戏逻辑测试，无需连接掌机
./tools/validate.sh --firmware   # 编译固件、合并镜像、校验分区
```

直接运行 `./tools/validate.sh` 会依次完成两项检查。脚本只构建和验证文件，不会写入掌机。

**保留存档时请注意**，完整镜像 `build/FoloToy-AI-Passport-full.bin` 从 `0x0` 开始写入，会覆盖存档区。升级已有世界时先备份，核对设备与 [分区表](partitions.csv) 一致后，仅将应用镜像 `build/FoloToy-AI-Passport.bin` 写入 `0x10000`。切勿把应用镜像写到 `0x0`。

## 源码与许可

| 路径 | 内容 |
| --- | --- |
| [main](main) | 地貌、文明、家族、王朝、生态、渲染和存档 |
| [components/bsp](components/bsp) | 硬件支持 |
| [tests](tests) | 模拟、人物传承、生态、存档和画面回归测试 |
| [tools](tools) | 构建校验、字体检查和 WebAssembly 试玩工具 |

基于 [FoloToy/ai-passport](https://github.com/FoloToy/ai-passport/tree/c4072edd0be930b39f6d6c1e72c75012ee4c5a8a) 开发，保留原项目版权声明。代码采用 [MIT 许可证](LICENSE)。Noto Sans SC 字体子集遵循 [SIL Open Font License 1.1](assets/fonts/OFL.txt)。外部依赖遵循各自许可证。
