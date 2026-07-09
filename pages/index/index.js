// index.js
// 引入封装的MQTT方法
const mqttUtil = require('../../utils/mqtt.js')

Page({
  data: {
    mqttStatus: 'disconnected', //MQTT连接状态（初始未连接）
    temperature: '--',          //温度
    humidity: '--',             //湿度
    illuminance: '--',          //光照度
    moisture: '--',             //土壤湿度
    waterlevel: false,          //液位警戒
    pump: false,                //水泵运行标志

    // 阈值数据
    threshold_soil: '',    // 土壤湿度阈值
    threshold_light: '',   // 光照阈值
    threshold_temp: '',    // 温度阈值
    // 新增：当前生效的阈值（从STM32接收）
    current_soil: '--',    // 土壤湿度（当前）
    current_light: '--',   // 光照强度（当前）
    current_temp: '--'     // 温度（当前）
  },

  // 页面加载时连接MQTT
  onLoad(options) {
    this.initMqtt()
  },

  // 初始化MQTT连接
  initMqtt() {
    // 1. 配置MQTT服务器
    const mqttUrl = 'wxs://broker.emqx.io:8084/mqtt'
    // 2. 连接MQTT
    this.setData({ mqttStatus: 'connecting' })
    mqttUtil.connectMqtt(
      mqttUrl,
      // 连接成功回调
      () => {
        this.setData({ mqttStatus: 'connected' })
        // 订阅传感器数据主题（根据ESP8266配置修改）
        mqttUtil.subscribeTopic('esp8266/sensor/dht11')
        mqttUtil.subscribeTopic('esp8266/sensor/illuminance')
        mqttUtil.subscribeTopic('esp8266/sensor/moisture')
        mqttUtil.subscribeTopic('esp8266/sensor/waterlevel')
        mqttUtil.subscribeTopic('esp8266/sensor/pump')
        mqttUtil.subscribeTopic('esp8266/sensor/data')
        // 订阅STM32的阈值主题（启动默认+同步回传）
        mqttUtil.subscribeTopic('esp8266/data/threshold');
      },
      // 收到消息回调（核心：解析数据）
      (topic, msg) => {
        this.parseMqttMsg(topic, msg)
      },
      // 连接失败回调
      (err) => {
        this.setData({ mqttStatus: 'disconnected' })
        wx.showToast({
          title: 'MQTT连接失败',
          icon: 'none'
        })
      }
    )
  },

  // 解析MQTT收到的消息（适配STM32纯文本格式）
  parseMqttMsg(topic, msg) {
    try {
      // ========== 核心修改：适配STM32纯文本格式 ==========
      // 按主题区分不同传感器数据
      switch (topic) {
        case 'esp8266/sensor/data':
          const [temVal, humiVal, illVal, moisVal, waterVal] = msg.split(';');
          if (temVal) {
            this.setData({ temperature: temVal });
          }
          if (humiVal) {
            this.setData({ humidity: humiVal });
          }
          if(illVal)  {
            this.setData({ illuminance: illVal });
          }
          if(moisVal) {
            this.setData({ moisture: moisVal });
          }
          if(waterVal == 0) {
            this.setData({waterlevel: true});
          }
          else  {
            this.setData({waterlevel: false});
          }
          break;
        case 'esp8266/sensor/dht11':
          // 拆分温湿度（msg格式："25;65"）
          const [tempVal, humVal] = msg.split(';');
          // 分别更新温度和湿度
          if (tempVal) {
            this.setData({ temperature: tempVal });
          }
          if (humVal) {
            this.setData({ humidity: humVal });
          }
          //console.log(`解析温湿度：温度=${tempVal}，湿度=${humVal}`); // 调试用
          break;
        // 光照度主题
        case 'esp8266/sensor/illuminance':
          this.setData({ illuminance:msg });
          break;
        // 土壤湿度主题
        case 'esp8266/sensor/moisture':
          this.setData({ moisture:msg });
          break;
        // 水位状态主题（重点：处理类型转换）
        case 'esp8266/sensor/waterlevel':
          // 把STM32发送的字符串"true"/"false"转为布尔值，解决图标更新问题
          const waterlevelBool =msg.trim() === "true" ? true : false;
          this.setData({ waterlevel: waterlevelBool });
          //console.log("水位状态更新：", waterlevelBool); // 调试用，可删除
          break;
        // 水泵状态主题
        case 'esp8266/sensor/pump':
          const pumpState = msg.trim() === "true" ? true :false;// 把STM32发送的纯文本true/false转布尔值
          this.setData({ pump:pumpState});
          console.log("同步STM32水泵状态：", pumpState);
          break;
        // 新增：解析STM32的阈值数据（格式：土壤;光照;温度）
        case 'esp8266/data/threshold':
          const [soil, light, temp] = msg.split(';');
          if (soil) this.setData({ current_soil: soil });
          if (light) this.setData({ current_light: light });
          if (temp) this.setData({ current_temp: temp });
          console.log('同步设备阈值：', { soil, light, temp });
          break;
        default:
          console.log("未匹配的MQTT主题：", topic, "内容：", msg);
      }
    } catch (e) {
      console.error('解析MQTT消息失败：', e, '主题：', topic, '内容：', msg);
    }
  },

  //控制水泵开关
  onPumpchange(event) {
    const that = this
    const targetState = event.detail.value //开关状态：true=开，false=关
    const pumpCmd = targetState ? "true" : "false" //纯文本指令：开=true，关=false
    //1.检查MQTT连接状态，离线则提示并回滚
    if(that.data.mqttStatus != 'connected'){
      wx.showToast({
        title:'MQTT未连接，指令发送失败',
        icon: 'none',
        duration: 2000
      })
      //回滚开关状态，避免UI和实际设备不一致
      that.setData({pump: !targetState})
      return
    }
    //2.发送主动控制指令（核心）
    try {
      mqttUtil.publishMsg("esp8266/cmd/pump",pumpCmd,1);// 主动控制主题,纯文本true/false,QoS=1，确保指令送达
      // 3. 临时更新UI（最终以STM32推送的状态为准）
      that.setData({ pump: targetState });
      wx.showToast({
        title: targetState ? '水泵开启指令已发送' : '水泵关闭指令已发送',
        icon: 'success',
        duration: 1500
      });
      console.log(`发送水泵指令：${pumpCmd}`);
    } catch (err) {
      // 4. 发送失败：回滚UI状态
      wx.showToast({
        title: '指令发送失败',
        icon: 'none',
        duration: 2000
      });
      that.setData({ pump: !targetState });
      console.error('水泵指令发送失败：', err);
    }
  },

  // 土壤湿度输入
  onSoilInput(e) {
    this.setData({ threshold_soil: e.detail.value })
  },
  // 光照强度输入
  onLightInput(e) {
    this.setData({ threshold_light: e.detail.value })
  },
  // 温度输入
  onTempInput(e) {
    this.setData({ threshold_temp: e.detail.value })
  },
  // 发送阈值到设备（格式：土壤;光照;温度）
  sendThreshold() {
    const { threshold_soil, threshold_light, threshold_temp, mqttStatus } = this.data
    // 判空
    if (!threshold_soil || !threshold_light || !threshold_temp) {
      wx.showToast({
        title: '请填写完整阈值',
        icon: 'none'
      })
      return
    }
    // 检查连接
    if (mqttStatus !== 'connected') {
      wx.showToast({
        title: 'MQTT未连接',
        icon: 'none'
      })
      return
    }
    // 组合成纯文本：土壤;光照;温度
    const sendData = `${threshold_soil};${threshold_light};${threshold_temp}`
    // 发送到主题
    mqttUtil.publishMsg('esp8266/cmd/threshold', sendData, 1)
    wx.showToast({
      title: '阈值发送成功，等待同步',
      icon: 'success'
    })
    // 清空输入框
    this.setData({
      threshold_soil: '',
      threshold_light: '',
      threshold_temp: ''
    })
    console.log('发送阈值：', sendData)
  },

  // 测试：发布消息到ESP8266
  publishTestMsg() {
    // 发布指令主题
    mqttUtil.publishMsg('esp8266/cmd', 'water_pump:on')
    wx.showToast({
      title: '指令已发送',
      icon: 'success'
    })
  },

  // 页面卸载时断开MQTT
  onUnload() {
    mqttUtil.disconnectMqtt()
  }
})
