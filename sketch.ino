#include <WiFi.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>

// =====================================
// KONFIGURASI WIFI
// =====================================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// =====================================
// KONFIGURASI MQTT
// =====================================
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

const char* DEVICE_ID = "NM_301230045";

WiFiClient espClient;
PubSubClient client(espClient);

// =====================================
// OBJEK SERVO
// =====================================
Servo servoBase;
Servo servoShoulder;
Servo servoElbow;
Servo servoGripper;

// =====================================
// PIN ESP32
// =====================================
const int pinBase = 13;
const int pinShoulder = 14;
const int pinElbow = 27;
const int pinGripper = 26;
const int pinLedStatus = 2;

unsigned long lastHeartbeat = 0;

// =====================================
// WIFI
// =====================================
void setup_wifi() {
  Serial.println();
  Serial.println("================================");
  Serial.println("MENGHUBUNGKAN KE WIFI");
  Serial.println("================================");

  Serial.print("SSID: ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(100);
  WiFi.begin(ssid, password);

  unsigned long mulai = millis();

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");

    if (millis() - mulai > 10000) {
      Serial.println();
      Serial.println("Timeout, mencoba lagi...");
      WiFi.disconnect(true);
      delay(200);
      WiFi.begin(ssid, password);
      mulai = millis();
    }
  }

  Serial.println();
  Serial.println("WiFi Terhubung!");

  Serial.print("Alamat IP: ");
  Serial.println(WiFi.localIP());
}

// =====================================
// CALLBACK MQTT
// =====================================
// Mengubah huruf pertama tiap bagian topik menjadi kapital (hanya untuk tampilan)
String kapitalTopik(String topik) {
  bool awalKata = true;
  for (unsigned int i = 0; i < topik.length(); i++) {
    if (awalKata) {
      topik.setCharAt(i, toupper(topik[i]));
      awalKata = false;
    }
    if (topik[i] == '/') {
      awalKata = true;
    }
  }
  return topik;
}

void callback(char* topic, byte* payload, unsigned int length) {

  String topikStr = String(topic);
  String pesanStr = "";

  for (unsigned int i = 0; i < length; i++) {
    pesanStr += (char)payload[i];
  }

  pesanStr.trim();

  // Abaikan pesan kosong atau yang bukan angka
  if (pesanStr.length() == 0) return;

  for (unsigned int i = 0; i < pesanStr.length(); i++) {
    if (!isDigit(pesanStr[i])) return;
  }

  int sudut = constrain(pesanStr.toInt(), 0, 180);

  // Format sama seperti di modul
  Serial.print("Topik: ");
  Serial.print(kapitalTopik(topikStr));
  Serial.print(" | Sudut: ");
  Serial.println(sudut);

  if (topikStr.endsWith("/base")) {
    servoBase.write(sudut);
  }
  else if (topikStr.endsWith("/shoulder")) {
    servoShoulder.write(sudut);
  }
  else if (topikStr.endsWith("/elbow")) {
    servoElbow.write(sudut);
  }
  else if (topikStr.endsWith("/gripper")) {
    servoGripper.write(sudut);
  }
}

// =====================================
// KONEKSI MQTT
// =====================================
void reconnect() {

  while (!client.connected()) {

    digitalWrite(pinLedStatus, LOW);

    Serial.println();
    Serial.print("Menghubungkan ke MQTT Broker...");

    String clientId = "ESP32Arm_";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {

      Serial.println("TERHUBUNG!");

      digitalWrite(pinLedStatus, HIGH);

      String subTopic = String("praktikum/") + DEVICE_ID + "/cmd/#";

      if (client.subscribe(subTopic.c_str())) {
        Serial.print("Subscribe berhasil: ");
        Serial.println(subTopic);
      } else {
        Serial.println("Subscribe gagal!");
      }

      Serial.println("Sistem Robot Manipulator Siap!");
      Serial.println("Menunggu perintah dari Dashboard...");
      Serial.println("================================");

    } else {

      Serial.print("GAGAL, kode: ");
      Serial.println(client.state());

      Serial.println("Mencoba kembali dalam 2 detik...");
      delay(2000);
    }
  }
}

// =====================================
// SETUP
// =====================================
void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("================================");
  Serial.println("ROBOT MANIPULATOR 4-DoF");
  Serial.println("ESP32 MQTT CONTROLLER");
  Serial.println("================================");

  pinMode(pinLedStatus, OUTPUT);
  digitalWrite(pinLedStatus, LOW);

  // Alokasi timer untuk library ESP32Servo
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  // Inisialisasi servo
  servoBase.setPeriodHertz(50);
  servoShoulder.setPeriodHertz(50);
  servoElbow.setPeriodHertz(50);
  servoGripper.setPeriodHertz(50);

  servoBase.attach(pinBase, 500, 2400);
  servoShoulder.attach(pinShoulder, 500, 2400);
  servoElbow.attach(pinElbow, 500, 2400);
  servoGripper.attach(pinGripper, 500, 2400);

  // Posisi awal
  servoBase.write(90);
  servoShoulder.write(90);
  servoElbow.write(90);
  servoGripper.write(45);

  Serial.println("Servo siap di posisi awal.");

  // Koneksi WiFi
  setup_wifi();

  // Konfigurasi MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
  client.setKeepAlive(60);
  client.setSocketTimeout(5);

  randomSeed(micros());
}

// =====================================
// LOOP
// =====================================
void loop() {

  if (WiFi.status() != WL_CONNECTED) {
    digitalWrite(pinLedStatus, LOW);
    setup_wifi();
  }

  if (!client.connected()) {
    reconnect();
  }

  client.loop();

  // Pesan berkala agar serial monitor terlihat hidup (tiap 10 detik)
  if (millis() - lastHeartbeat > 10000) {
    lastHeartbeat = millis();
    Serial.println("[STATUS] WiFi OK | MQTT OK | menunggu perintah...");
  }
}
