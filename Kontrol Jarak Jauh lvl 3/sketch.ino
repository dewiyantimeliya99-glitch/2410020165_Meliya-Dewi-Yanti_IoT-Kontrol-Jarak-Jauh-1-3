#include <WiFi.h>
#include <PubSubClient.h>
#include "DHTesp.h"
#include <ESP32Servo.h>

// WIFI
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// MQTT
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

// NIM
String nim = "2410020165";

// PIN ESP32
#define DHT_PIN 15
#define LED_PIN 2
#define BUZZER_PIN 4
#define SERVO_PIN 13

DHTesp dht;
Servo servo;

WiFiClient espClient;
PubSubClient client(espClient);

// MODE
String mode = "AUTO";

int pwmValue = 0;
int servoAngle = 0;
bool buzzerState = false;

unsigned long lastMsg = 0;

// TOPIK MQTT
String topicSuhu = "iot/2410020165/sensor/suhu";
String topicAlarm = "iot/2410020165/alarm/suhu";
String topicPWM = "iot/2410020165/aktuator/pwm";

String topicMode = "iot/2410020165/mode";
String topicBuzzer = "iot/2410020165/aktuator/buzzer";
String topicServo = "iot/2410020165/aktuator/servo";

// STATUS
String statusMode = "iot/2410020165/status/mode";
String statusLED = "iot/2410020165/status/led";
String statusBuzzer = "iot/2410020165/status/buzzer";
String statusServo = "iot/2410020165/status/servo";

// BUZZER
void setBuzzer(bool state) {
  buzzerState = state;

  if (state) {
    tone(BUZZER_PIN, 2000);
  } else {
    noTone(BUZZER_PIN);
  }

  client.publish(statusBuzzer.c_str(),
                 state ? "ON" : "OFF");
}

// SERVO
void setServo(int angle) {
  servoAngle = constrain(angle, 0, 180);
  servo.write(servoAngle);

  String value = String(servoAngle);
  client.publish(statusServo.c_str(), value.c_str());
}

// CALLBACK MQTT
void callback(char* topic, byte* payload,
               unsigned int length) {

  String pesan = "";

  for (int i = 0; i < length; i++) {
    pesan += (char)payload[i];
  }

  String topik = String(topic);

  // MODE AUTO / MANUAL
  if (topik == topicMode) {

    pesan.toUpperCase();

    if (pesan == "AUTO" || pesan == "1" ||
        pesan == "TRUE") {
      mode = "AUTO";
    } else {
      mode = "MANUAL";
    }

    client.publish(statusMode.c_str(), mode.c_str());

    Serial.println("MODE: " + mode);
  }

  // KONTROL PWM LED
  else if (topik == topicPWM) {

    if (mode == "MANUAL") {
      pwmValue = constrain(pesan.toInt(), 0, 255);
      analogWrite(LED_PIN, pwmValue);

      client.publish(statusLED.c_str(),
                      String(pwmValue).c_str());
    }
  }

  // KONTROL BUZZER MANUAL
  else if (topik == topicBuzzer) {

    if (mode == "MANUAL") {
      pesan.toUpperCase();

      setBuzzer(
        pesan == "ON" || pesan == "1" ||
        pesan == "TRUE"
      );
    }
  }

  // KONTROL SERVO MANUAL
  else if (topik == topicServo) {

    if (mode == "MANUAL") {
      setServo(pesan.toInt());
    }
  }
}

// WIFI
void setup_wifi() {

  WiFi.begin(ssid, password);

  Serial.print("Menghubungkan WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Terhubung!");
}

// MQTT
void reconnect() {

  while (!client.connected()) {

    String clientId = "ESP32-" + nim;

    if (client.connect(clientId.c_str())) {

      Serial.println("MQTT Terhubung!");

      client.subscribe(topicPWM.c_str());
      client.subscribe(topicMode.c_str());
      client.subscribe(topicBuzzer.c_str());
      client.subscribe(topicServo.c_str());

      client.publish(statusMode.c_str(), mode.c_str());

    } else {

      Serial.print("MQTT Gagal: ");
      Serial.println(client.state());

      delay(3000);
    }
  }
}

// SETUP
void setup() {

  Serial.begin(115200);

  dht.setup(DHT_PIN, DHTesp::DHT22);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  analogWrite(LED_PIN, 0);

  servo.attach(SERVO_PIN);
  servo.write(0);

  setup_wifi();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  Serial.println("SISTEM LEVEL 3 SIAP");
}

// LOOP
void loop() {

  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  unsigned long now = millis();

  if (now - lastMsg >= 5000) {

    lastMsg = now;

    TempAndHumidity data = dht.getTempAndHumidity();

    float suhu = data.temperature;

    if (isnan(suhu)) {
      Serial.println("Sensor gagal dibaca!");
      return;
    }

    Serial.print("Suhu: ");
    Serial.println(suhu);

    // KIRIM SUHU
    String nilaiSuhu = String(suhu, 1);

    client.publish(topicSuhu.c_str(),
                    nilaiSuhu.c_str());

    // MODE OTOMATIS
    if (mode == "AUTO") {

      if (suhu > 35) {

        setBuzzer(true);
        setServo(90);

        client.publish(
          topicAlarm.c_str(),
          "BAHAYA! SUHU DI ATAS 35 C"
        );

        Serial.println("ALARM AKTIF!");
      }

      else {

        setBuzzer(false);
        setServo(0);

        client.publish(
          topicAlarm.c_str(),
          "SUHU NORMAL"
        );

        Serial.println("SUHU NORMAL");
      }
    }
  }
}