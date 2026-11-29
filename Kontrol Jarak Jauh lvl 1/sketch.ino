#include <WiFi.h>
#include <PubSubClient.h>
#include "DHTesp.h"

// ==============================
// WIFI WOKWI
// ==============================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ==============================
// MQTT BROKER
// ==============================
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

// ==============================
// PIN KOMPONEN
// ==============================
#define DHT_PIN 15
#define LED_PIN 2

// ==============================
// OBJEK
// ==============================
DHTesp dht;
WiFiClient espClient;
PubSubClient client(espClient);

// ==============================
// MQTT TOPIC
// ==============================
const char* topicSuhu =
"iot/2410020165/sensor/suhu";

const char* topicPWM =
"iot/2410020165/aktuator/pwm";

const char* topicAlarm =
"iot/2410020165/alarm/suhu";

// ==============================
// VARIABEL
// ==============================
int nilaiPWM = 0;
unsigned long waktuSebelumnya = 0;

// ==============================
// CALLBACK MQTT
// ==============================
void callback(char* topic, byte* payload,
              unsigned int length) {

  String pesan = "";

  for (unsigned int i = 0; i < length; i++) {
    pesan += (char)payload[i];
  }

  pesan.trim();

  if (String(topic) == topicPWM) {

    if (pesan == "ON") {
      nilaiPWM = 255;
    }
    else if (pesan == "OFF") {
      nilaiPWM = 0;
    }
    else {
      nilaiPWM = constrain(pesan.toInt(), 0, 255);
    }

    analogWrite(LED_PIN, nilaiPWM);

    Serial.print("PWM LED: ");
    Serial.println(nilaiPWM);
  }
}

// ==============================
// WIFI
// ==============================
void setup_wifi() {

  Serial.print("Menghubungkan WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Terhubung!");
}

// ==============================
// MQTT RECONNECT
// ==============================
void reconnect() {

  while (!client.connected()) {

    Serial.print("Menghubungkan MQTT...");

    String clientId = "ESP32-Level1-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {

      Serial.println("MQTT Terhubung!");

      client.subscribe(topicPWM);

      Serial.println("Subscribe PWM berhasil!");

    } else {

      Serial.print("Gagal, rc=");
      Serial.println(client.state());

      delay(2000);
    }
  }
}

// ==============================
// SETUP
// ==============================
void setup() {

  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  analogWrite(LED_PIN, 0);

  dht.setup(DHT_PIN, DHTesp::DHT22);

  setup_wifi();

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  Serial.println("ESP32 LEVEL 1 SIAP!");
}

// ==============================
// LOOP
// ==============================
void loop() {

  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  if (millis() - waktuSebelumnya >= 5000) {

    waktuSebelumnya = millis();

    TempAndHumidity data =
      dht.getTempAndHumidity();

    float suhu = data.temperature;

    if (isnan(suhu)) {
      Serial.println("Gagal membaca DHT22!");
      return;
    }

    Serial.print("Suhu: ");
    Serial.print(suhu);
    Serial.println(" °C");

    // KIRIM SUHU MQTT
    char buffer[15];

    dtostrf(suhu, 1, 2, buffer);

    client.publish(topicSuhu, buffer);

    // PERINGATAN SUHU
    if (suhu > 35) {

      client.publish(topicAlarm, "BAHAYA");

      Serial.println("PERINGATAN SUHU TINGGI!");

    } else {

      client.publish(topicAlarm, "AMAN");

      Serial.println("Suhu Normal");
    }
  }
}