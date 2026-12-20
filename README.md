<p align="center">
  <img src="docs/depet.jpeg" width="100%" alt="DEPET · Give Digital Life a Soul. 掌上数字宠物概念图">
</p>

<h1 align="center">A Decentralized Society of AI Pets.</h1>
<p align="center">
  <a href="https://github.com/lucas1968/depet/raw/refs/heads/main/docs/DEPET.zip"><strong>下载离线试玩版</strong></a> ·
  <a href="docs/START-HERE.md">共研指南</a> ·
  <a href="https://github.com/lucas1968/depet/issues">开发任务</a> ·
  <a href="docs/REPLAY.md">Developer guide</a>
</p>

**第二次见面，它还记得对方吗？** 轻触水母，它会眯起眼睛。留它独处一会儿，它会休息、探索，或游向熟悉的同伴。打开记忆簿，可以看到它刚刚遇到了谁。

DEPET is a pocket-sized artificial life experiment. Twelve creatures share a simulated habitat. Each has a temperament, a rhythm and a local memory of its encounters.

<p align="center">
  <img alt="Companion · 水母特写" width="32%" src="docs/companion.jpeg">
  <img alt="Society · 十二只生物的相遇" width="32%" src="docs/society.jpeg">
  <img alt="Memory · 本地的关系与经历" width="32%" src="docs/memory.jpeg">
</p>

| Companion · 陪伴 | Society · 相遇 | Memory · 记忆 |
| --- | --- | --- |
| 轻触或滑动安抚，按住半秒再松开轻戳。 | 看 12 只生物自由活动，点任意一只切换视角。 | 查看最近 64 条经历与关系摘要，导出或恢复本地存档。 |

## Run locally

需要 Node.js 20+ 和 Git。没有第三方运行依赖，也无需账号或模型密钥。

```sh
git clone https://github.com/lucas1968/depet.git
cd depet
npm test
npm start
```

打开 [栖息地](http://127.0.0.1:8000/) · [36 秒盲测回放](http://127.0.0.1:8000/lab) · [浏览器自检](http://127.0.0.1:8000/check)。要快速体验，下载页首的 ZIP，解压后用浏览器打开 `DEPET.html`。长期存档请使用同一个本地地址，并在更换环境前导出。**存档是明文，请勿上传。**

## The second encounter

<img align="right" width="27%" alt="磨砂透明外壳与 USB-C 接口设计概念" src="docs/object.jpeg">

**现阶段 · Lab 002**<br>
浏览器在一台设备上模拟相遇。动作有持续时间，熟悉度会改变接近或退避的倾向。三组实验中，总相遇次数从 1,972 增至 2,250，至少见过两次的配对却从 88 对降至 84 对。[查看实验记录](docs/RESULTS-002.md)

**下一步 · 两台设备，一次重逢**<br>
两位主人都同意打招呼后，双方各记一次。分开、断网、重启，再次靠近，观察它们是否认出对方。先用两台现有安卓设备验证，真机 BLE、Bitchat 互通和硬件续航均待实测。封面与右图为工业设计概念，三张界面图来自浏览器原型。

<br clear="right">

## Build with us

| 想做的事 | 从这里开始 |
| --- | --- |
| 调整性格、触摸和社交行为 | [生命引擎](src/engine.mjs) · [熟悉度对照实验](lab/plan-003.md) |
| 让生物动起来 | [绘制与姿态](src/visual.mjs) · [场景](src/sea.mjs) · [交互](src/app.mjs) |
| 在手机上保存同一只宠物 | [存档逻辑](src/storage.mjs) · [Android 方案](docs/ANDROID-PLAN.md) |
| 验证第一次离线重逢 | [双机验收步骤](docs/START-HERE.md) · [开发任务](https://github.com/lucas1968/depet/issues) |

[产品原则](CONSTITUTION.md) · [研发路线](docs/ROADMAP.md) · [实验回放与历史版本](docs/REPLAY.md) · [提交指南](CONTRIBUTING.md)
