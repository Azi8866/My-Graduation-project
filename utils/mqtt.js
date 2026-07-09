// 引入mqtt.min.js（需先下载放入utils，下载地址：https://cdn.bootcdn.net/ajax/libs/mqtt/4.1.0/mqtt.min.js）
import mqtt from './mqtt.min.js'

let client = null
// MQTT连接配置（根据你的服务器修改）
const mqttOptions = {
  connectTimeout: 5000, // 连接超时时间
  clientId: 'wx-mini-' + Math.random().toString(16).substr(2, 8), // 唯一客户端ID
  username: '', // 服务器需要认证则填，不需要留空
  password: '', // 服务器需要认证则填，不需要留空
  //rejectUnauthorized: false, // 忽略证书链校验（调试用）
  //connectTimeout: 15000,     // 延长连接超时到15秒
  //port: 443,
  clean: true // 清除会话
}

/**
 * 连接MQTT服务器
 * @param {String} url - MQTT服务器地址（wss://开头）
 * @param {Function} onConnect - 连接成功回调
 * @param {Function} onMessage - 收到消息回调
 * @param {Function} onError - 连接失败回调
 */
function connectMqtt(url, onConnect, onMessage, onError) {
  // 断开已有连接（防止重复连接）
  if (client) {
    client.end()
    client = null
  }

  // 建立连接
  client = mqtt.connect(url, mqttOptions)

  // 连接成功
  client.on('connect', () => {
    console.log('MQTT连接成功')
    onConnect && onConnect()
  })

  // 收到消息（核心：解析传感器数据）
  client.on('message', (topic, payload) => {
    const msg = payload.toString()
    console.log('收到MQTT消息：', topic, msg)
    onMessage && onMessage(topic, msg)
  })

  // 连接失败/错误
  client.on('error', (err) => {
    console.error('MQTT连接错误：', err)
    onError && onError(err)
  })

  // 连接断开
  client.on('close', () => {
    console.log('MQTT连接断开')
  })

  // 重连
  client.on('reconnect', () => {
    console.log('MQTT正在重连')
  })
}

/**
 * 订阅MQTT主题
 * @param {String} topic - 要订阅的主题
 * @param {Number} qos - QoS等级，默认0
 */
function subscribeTopic(topic, qos = 0) {
  if (!client) return
  client.subscribe(topic, { qos }, (err) => {
    if (err) {
      console.error('订阅主题失败：', err)
    } else {
      console.log('订阅主题成功：', topic)
    }
  })
}

/**
 * 发布MQTT消息
 * @param {String} topic - 发布的主题
 * @param {String} msg - 发布的消息内容
 * @param {Number} qos - QoS等级，默认0
 */
function publishMsg(topic, msg, qos = 0) {
  if (!client) return
  client.publish(topic, msg, { qos }, (err) => {
    if (err) {
      console.error('发布消息失败：', err)
    } else {
      console.log('发布消息成功：', topic, msg)
    }
  })
}

/**
 * 断开MQTT连接
 */
function disconnectMqtt() {
  if (client) {
    client.end()
    client = null
    console.log('MQTT已断开连接')
  }
}

module.exports = {
  connectMqtt,
  subscribeTopic,
  publishMsg,
  disconnectMqtt
}