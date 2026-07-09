# 🌱 智能浇水系统 — 微信小程序

基于微信小程序的**家庭阳台智能浇水系统**，通过 MQTT 协议实时与 ESP8266/STM32 硬件设备通信，实现阳台盆栽环境的远程监测与自动灌溉控制。

## ✨ 功能

| 功能 | 说明 |
|------|------|
| 🌡️ **温湿度监测** | 实时显示环境温度和湿度（DHT11 传感器） |
| ☀️ **光照度监测** | 实时显示光照强度 |
| 🪴 **土壤湿度监测** | 实时土壤湿度百分比 |
| 💧 **水位警戒** | 低水位自动告警提示 |
| 🔧 **水泵远程控制** | 手动开关水泵，指令通过 MQTT 下发 |
| ⚙️ **阈值远程配置** | 动态设置土壤湿度、光照、温度阈值并同步到设备 |

## 🏗️ 架构

```
┌──────────────┐    MQTT     ┌──────────────┐    Serial    ┌──────────────┐
│  微信小程序   │ ◄─────────► │   ESP8266    │ ◄─────────► │    STM32     │
│  (本仓库)     │  broker.emqx │  (WiFi 模块)  │            │ (主控 + 传感器) │
└──────────────┘              └──────────────┘              └──────────────┘
```

- **MQTT Broker**：公共测试服务器 `broker.emqx.io:8084`（WebSocket）
- **通信格式**：纯文本（`;` 分隔多字段），无需 JSON 解析

## 📁 项目结构

```
├── app.js                          # 小程序入口
├── app.json                        # 全局配置（含 TabBar）
├── app.wxss                        # 全局样式
├── pages/
│   ├── index/                      # 主页 — 传感器面板 + 阈值设置
│   │   ├── index.js
│   │   ├── index.json
│   │   ├── index.wxml
│   │   └── index.wxss
│   └── logs/                       # 日志页
│       ├── logs.js
│       ├── logs.json
│       ├── logs.wxml
│       └── logs.wxss
├── utils/
│   ├── mqtt.js                     # MQTT 连接/订阅/发布封装
│   ├── mqtt.min.js                 # MQTT.js 库
│   └── util.js                     # 通用工具函数
├── static/                         # 图标资源
├── project.config.json             # 小程序项目配置
└── sitemap.json
```

## 🚀 快速开始

### 前置条件

1. [微信开发者工具](https://developers.weixin.qq.com/miniprogram/dev/devtools/download.html)
2. 注册微信小程序并获取 AppID（或使用测试号）

### 本地运行

```bash
# 1. 克隆仓库
git clone https://github.com/Azi8866/My-Graduation-project.git
cd My-Graduation-project
git checkout wechat-mini-program

# 2. 用微信开发者工具打开项目目录

# 3. 在 project.config.json 中替换 appid 为你自己的 AppID
```

### MQTT 配置

项目默认使用 EMQX 公共 Broker，可在 `pages/index/index.js` 中修改：

```js
// 替换为你的 MQTT 服务器地址
const mqttUrl = 'wxs://broker.emqx.io:8084/mqtt'
```

## 📡 MQTT 主题表

| 主题 | 方向 | 说明 |
|------|------|------|
| `esp8266/sensor/dht11` | 设备→小程序 | 温湿度（格式：`温度;湿度`） |
| `esp8266/sensor/illuminance` | 设备→小程序 | 光照度 |
| `esp8266/sensor/moisture` | 设备→小程序 | 土壤湿度 |
| `esp8266/sensor/waterlevel` | 设备→小程序 | 水位警戒（`true`/`false`） |
| `esp8266/sensor/pump` | 设备→小程序 | 水泵状态（`true`/`false`） |
| `esp8266/sensor/data` | 设备→小程序 | 综合数据（`温度;湿度;光照;土壤;水位`） |
| `esp8266/data/threshold` | 设备→小程序 | 设备当前阈值 |
| `esp8266/cmd/pump` | 小程序→设备 | 水泵控制指令（`true`/`false`） |
| `esp8266/cmd/threshold` | 小程序→设备 | 阈值下发（`土壤;光照;温度`） |

## 🛠️ 技术栈

- **前端框架**：微信原生小程序（Glass-Easel 组件框架）
- **通信协议**：MQTT（mqtt.js v4.1.0）
- **基础库版本**：≥ 3.14.2

## 📝 毕业设计相关

本项目是**家庭阳台智能浇水系统**毕业设计的小程序端，涵盖：
- 物联网端到端通信（硬件 → WiFi → 云端 Broker → 小程序）
- 阳台盆栽环境传感器数据实时采集与可视化
- 远程控制水泵浇水与阈值闭环管理

## 📄 License

MIT
