#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// ==================== 1. 用户配置区 ====================
// 提示: 请替换为你自己的 WiFi 和 MQTT 配置
const char* ssid = "XXX";         // WiFi 名称
const char* password = "XXX";     // WiFi 密码
const char* mqtt_server = "XXX";  // MQTT 服务器地址 (例如: broker.emqx.io)

// MQTT 主题配置
// 提示: 请替换为你自己的 MQTT 主题 (建议使用唯一标识符，避免与其他用户冲突)
const char* mqtt_topic_publish = "XXX/sensor";   // 发布传感器数据
const char* mqtt_topic_subscribe = "XXX/cmd";    // 订阅控制指令
const char* mqtt_topic_status = "XXX/status";    // 发布状态信息

// ==================== 2. 系统模式定义 ====================
typedef enum {
  MODE_STANDBY = 0,      // 待机模式 - 等待指令
  MODE_PERIODIC = 1,     // 模式A: 间歇性主动上报
  MODE_ON_DEMAND = 2,    // 模式B: 被动按需采集
  MODE_SLEEP = 3         // 模式C: 安全待机/睡眠
} SystemMode_t;

// ==================== 3. 变量定义 ====================
WiFiClient espClient;
PubSubClient client(espClient);

// 系统状态
SystemMode_t currentMode = MODE_STANDBY;
String lastJsonFromSTM32 = "";
bool stm32Awake = false;
unsigned long modeStartTime = 0;
unsigned long lastDataTime = 0;

// 定时上报配置 (模式A)
const unsigned long PERIODIC_INTERVAL = 5 * 60 * 1000000ULL;  // 5分钟深度睡眠 (微秒)
const unsigned long DATA_COLLECTION_TIME = 35000;             // 数据采集时间 35秒 (30秒超时 + 5秒缓冲)

// STM32 通信命令
#define CMD_WAKEUP      0x01    // 唤醒命令
#define CMD_SLEEP       0x02    // 睡眠命令
#define CMD_GET_DATA    0x03    // 单次采集命令

// GPIO唤醒配置
#define STM32_WAKEUP_PIN    25  // ESP32 GPIO25 连接到 STM32 PA2
#define WAKEUP_PULSE_MS     100 // 唤醒脉冲持续时间(ms)
#define WAKEUP_DELAY_MS     30  // 唤醒后等待STM32就绪时间(ms)

// ==================== 4. 函数声明 ====================
void setup_wifi();
void reconnect();
void callback(char* topic, byte* payload, unsigned int length);
void sendCommandToSTM32(uint8_t cmd);
bool wakeupSTM32_GPIO();  // GPIO唤醒方式
bool sleepSTM32();
bool getDataFromSTM32();
void enterDeepSleep();
void publishStatus(const char* status, const char* info);
void handleMQTTCommand(const String& command);

// ==================== 5. MQTT 回调函数 ====================
void callback(char* topic, byte* payload, unsigned int length) {
  String command = "";
  for (unsigned int i = 0; i < length; i++) {
    command += (char)payload[i];
  }
  
  Serial.print("\n[MQTT收到指令] Topic: ");
  Serial.print(topic);
  Serial.print(" | 内容: ");
  Serial.println(command);
  
  handleMQTTCommand(command);
}

// ==================== 6. 指令处理函数 ====================
void handleMQTTCommand(const String& command) {
  // 模式A: 启动定时上报模式
  if (command == "mode_a" || command == "periodic") {
    Serial.println(">>> 切换到模式A: 间歇性主动上报");
    currentMode = MODE_PERIODIC;
    modeStartTime = millis();
    
    // 唤醒 STM32
    if (wakeupSTM32_GPIO()) {
      publishStatus("mode_change", "MODE_A_PERIODIC_STARTED");
    } else {
      publishStatus("error", "WAKEUP_FAILED");
      currentMode = MODE_STANDBY;
    }
    return;
  }
  
  // 模式B: 单次采集
  if (command == "mode_b" || command == "capture" || command == "get") {
    Serial.println(">>> 切换到模式B: 被动按需采集");
    currentMode = MODE_ON_DEMAND;
    
    // 确保 STM32 唤醒
    if (!stm32Awake) {
      if (!wakeupSTM32_GPIO()) {
        publishStatus("error", "WAKEUP_FAILED");
        return;
      }
    }
    
    // 发送单次采集命令
    sendCommandToSTM32(CMD_GET_DATA);
    publishStatus("mode_change", "MODE_B_ON_DEMAND_CAPTURE");
    
    // 等待数据接收
    unsigned long startWait = millis();
    while (millis() - startWait < 5000) {  // 最多等待5秒
      if (Serial2.available()) {
        String data = Serial2.readStringUntil('\n');
        if (data.length() > 0) {
          lastJsonFromSTM32 = data;
          client.publish(mqtt_topic_publish, data.c_str());
          Serial.println(">>> 数据已发送到 MQTT");
          break;
        }
      }
      delay(10);
    }
    
    currentMode = MODE_STANDBY;
    return;
  }
  
  // 模式C: 强制休眠
  if (command == "mode_c" || command == "sleep") {
    Serial.println(">>> 切换到模式C: 安全待机模式");
    sleepSTM32();
    currentMode = MODE_SLEEP;
    publishStatus("mode_change", "MODE_C_SLEEP");
    
    // 进入深度睡眠
    delay(100);
    enterDeepSleep();
    return;
  }
  
  // 立即唤醒
  if (command == "wakeup") {
    Serial.println(">>> 手动唤醒 STM32");
    if (wakeupSTM32_GPIO()) {
      publishStatus("control", "MANUAL_WAKEUP_OK");
    } else {
      publishStatus("error", "MANUAL_WAKEUP_FAILED");
    }
    return;
  }
  
  // 状态查询
  if (command == "status") {
    StaticJsonDocument<256> doc;
    doc["mode"] = currentMode;
    doc["stm32_awake"] = stm32Awake;
    doc["uptime_ms"] = millis();
    doc["last_data_time"] = lastDataTime;
    doc["rssi"] = WiFi.RSSI();
    
    char buffer[256];
    serializeJson(doc, buffer);
    client.publish(mqtt_topic_status, buffer);
    Serial.println(">>> 状态已发送");
    return;
  }
  
  // 未知指令
  Serial.println(">>> 未知指令: " + command);
  publishStatus("error", "UNKNOWN_COMMAND");
}

// ==================== 7. STM32 通信函数 ====================
void sendCommandToSTM32(uint8_t cmd) {
  Serial2.write(cmd);
  Serial.print(">>> 发送命令到 STM32: 0x");
  Serial.println(cmd, HEX);
  delay(50);  // 等待发送完成
}

bool wakeupSTM32_GPIO() {
  Serial.println(">>> 正在通过GPIO唤醒 STM32...");
  
  // 清空接收缓冲区
  while (Serial2.available()) {
    Serial2.read();
  }
  
  // 配置GPIO为输出模式
  pinMode(STM32_WAKEUP_PIN, OUTPUT);
  
  // 发送唤醒脉冲（上升沿触发STM32外部中断）
  Serial.println(">>> 发送唤醒脉冲...");
  digitalWrite(STM32_WAKEUP_PIN, LOW);
  delay(10);
  digitalWrite(STM32_WAKEUP_PIN, HIGH);
  delay(WAKEUP_PULSE_MS);  // 保持高电平一段时间
  digitalWrite(STM32_WAKEUP_PIN, LOW);
  
  // 等待STM32从STOP模式唤醒并恢复时钟
  Serial.print(">>> 等待STM32就绪(");
  Serial.print(WAKEUP_DELAY_MS);
  Serial.println("ms)...");
  delay(WAKEUP_DELAY_MS);
  
  // 发送唤醒命令确认
  sendCommandToSTM32(CMD_WAKEUP);
  Serial.println(">>> 已发送唤醒命令，等待响应...");
  
  // 等待响应 (最多 2 秒)
  unsigned long start = millis();
  while (millis() - start < 2000) {
    if (Serial2.available()) {
      String response = Serial2.readStringUntil('\n');
      Serial.print(">>> 收到响应: ");
      Serial.println(response);
      if (response.indexOf("WAKEUP_OK") >= 0) {
        stm32Awake = true;
        Serial.println(">>> STM32 唤醒成功!");
        return true;
      }
    }
    delay(10);
  }
  
  Serial.println(">>> STM32 唤醒超时!");
  return false;
}

bool sleepSTM32() {
  Serial.println(">>> 命令 STM32 进入睡眠...");
  
  sendCommandToSTM32(CMD_SLEEP);
  
  // 等待响应 (最多 1 秒)
  unsigned long start = millis();
  while (millis() - start < 1000) {
    if (Serial2.available()) {
      String response = Serial2.readStringUntil('\n');
      if (response.indexOf("SLEEP_OK") >= 0) {
        stm32Awake = false;
        Serial.println(">>> STM32 已进入睡眠");
        return true;
      }
    }
    delay(10);
  }
  
  stm32Awake = false;
  return false;
}

bool getDataFromSTM32() {
  // 发送获取数据命令
  sendCommandToSTM32(CMD_GET_DATA);
  
  // 等待数据 (最多 5 秒)
  unsigned long start = millis();
  while (millis() - start < 5000) {
    if (Serial2.available()) {
      String data = Serial2.readStringUntil('\n');
      if (data.length() > 0 && data.indexOf("{") >= 0) {
        lastJsonFromSTM32 = data;
        lastDataTime = millis();
        return true;
      }
    }
    delay(10);
  }
  
  return false;
}

// ==================== 8. 辅助函数 ====================
void publishStatus(const char* status, const char* info) {
  StaticJsonDocument<256> doc;
  doc["status"] = status;
  doc["info"] = info;
  doc["timestamp"] = millis();
  
  char buffer[256];
  serializeJson(doc, buffer);
  client.publish(mqtt_topic_status, buffer);
}

void enterDeepSleep() {
  Serial.println(">>> ESP32 进入深度睡眠...");
  Serial.flush();
  
  // 配置唤醒源 (定时器)
  esp_sleep_enable_timer_wakeup(PERIODIC_INTERVAL);
  
  // 进入深度睡眠
  esp_deep_sleep_start();
}

void setup_wifi() {
  delay(10);
  Serial.print("\nConnecting to ");
  Serial.println(ssid);
  
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("\nWiFi connected! IP: ");
  Serial.println(WiFi.localIP());
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    
    String clientId = "ESP32_IoT_" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      client.subscribe(mqtt_topic_subscribe);
      Serial.print("已订阅主题: ");
      Serial.println(mqtt_topic_subscribe);
      publishStatus("system", "ESP32_ONLINE");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retry in 5s");
      delay(5000);
    }
  }
}

// ==================== 9. 主程序 ====================
void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, 26, 27);  // UART2: RX=GPIO26, TX=GPIO27
  
  // 设置 MQTT 缓冲区
  client.setBufferSize(512);
  
  // 连接网络
  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
  
  Serial.println("\n========================================");
  Serial.println("  ESP32 环境监测系统 - 三模式控制器");
  Serial.println("========================================");
  Serial.println("\n支持指令:");
  Serial.println("  mode_a / periodic  - 模式A: 间歇性主动上报");
  Serial.println("  mode_b / capture   - 模式B: 被动按需采集");
  Serial.println("  mode_c / sleep     - 模式C: 安全待机模式");
  Serial.println("  wakeup             - 手动唤醒 STM32");
  Serial.println("  status             - 查询系统状态");
  Serial.println("\n========================================\n");
  
  // 检查唤醒原因
  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
  if (wakeup_reason == ESP_SLEEP_WAKEUP_TIMER) {
    Serial.println("[唤醒原因] 定时器唤醒 - 启动模式A");
    currentMode = MODE_PERIODIC;
  } else {
    Serial.println("[唤醒原因] 上电/复位 - 进入待机模式");
    currentMode = MODE_STANDBY;
  }
}

void loop() {
  // 保持 MQTT 连接
  if (!client.connected()) {
    reconnect();
  }
  client.loop();
  
  // ==================== 模式A: 间歇性主动上报 ====================
  if (currentMode == MODE_PERIODIC) {
    // 唤醒 STM32 (如果还没唤醒)
    if (!stm32Awake) {
      if (!wakeupSTM32_GPIO()) {
        publishStatus("error", "MODE_A_WAKEUP_FAILED");
        delay(5000);
        return;
      }
      modeStartTime = millis();
    }
    
    // 接收 STM32 定时发送的数据
    if (Serial2.available()) {
      String data = Serial2.readStringUntil('\n');
      if (data.length() > 0 && data.indexOf("{") >= 0) {
        lastJsonFromSTM32 = data;
        lastDataTime = millis();
        
        // 转发到 MQTT
        if (client.publish(mqtt_topic_publish, data.c_str())) {
          Serial.println(">>> 数据已转发到 MQTT");
        } else {
          Serial.println(">>> MQTT 发送失败");
        }
      }
    }
    
    // 检查是否超过数据采集时间 (35秒)
    if (millis() - modeStartTime > DATA_COLLECTION_TIME) {
      Serial.println(">>> 数据采集完成，进入睡眠...");
      publishStatus("mode_change", "MODE_A_COMPLETE_GOING_SLEEP");
      
      // 命令 STM32 睡眠
      sleepSTM32();
      
      // 延迟确保命令发送完成
      delay(200);
      
      // ESP32 进入深度睡眠
      enterDeepSleep();
    }
  }
  
  // ==================== 模式B: 被动按需采集 ====================
  // 模式B的处理在 handleMQTTCommand 中完成
  // 这里只处理待机状态下的数据接收
  
  // ==================== 待机模式: 接收数据 ====================
  if (currentMode == MODE_STANDBY) {
    if (Serial2.available()) {
      String data = Serial2.readStringUntil('\n');
      if (data.length() > 0) {
        Serial.print(">>> 收到数据: ");
        Serial.println(data);
        
        // 如果是 JSON 数据，缓存并上传到MQTT
        if (data.indexOf("{") >= 0) {
          lastJsonFromSTM32 = data;
          lastDataTime = millis();
          // 上传到MQTT
          if (client.publish(mqtt_topic_publish, data.c_str())) {
            Serial.println(">>> 数据已转发到 MQTT");
          } else {
            Serial.println(">>> MQTT 发送失败");
          }
        }
      }
    }
  }
  
  // 小延迟避免占用过多 CPU
  delay(10);
}
