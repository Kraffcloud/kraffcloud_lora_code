#include <RadioLib.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h> // 👇 IMPORTANTE: Nueva librería para manejar el HTTPS de Cloudflare

// Pines para XIAO ESP32-S3 + Wio SX1262
#define LORA_NSS  41
#define LORA_DIO1 39
#define LORA_NRST 42
#define LORA_BUSY 40

SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_NRST, LORA_BUSY);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);

// Credenciales WiFi
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// 👇 1. TU URL DE CLOUDFLARE (Reemplaza con el dominio exacto que te dio el túnel)
// Asegúrate de que termine en /telemetry y NO lleve el puerto :4000
const char* serverName = "https://your-tunnel.trycloudflare.com/telemetry";

// 👇 2. LA LLAVE OFICIAL DE SEGURIDAD
const char* apiKey = "YOUR_SECRET_API_KEY"; 

// 👇 3. EL IDENTIFICADOR DEL SENSOR
const char* deviceUid = "YOUR_NAME_DEVICE"; 

void setup() {
  Serial.begin(115200);
  u8g2.begin();
  u8g2.setFont(u8g2_font_6x10_tf);

  Serial.print(F("[SX1262] Configurando... "));
  
  int state = radio.begin(915.0, 125.0, 7, 5);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println(F("¡Configuracion exitosa!"));
    radio.setSyncWord(0x12); 
  } else {
    Serial.print(F("Error: "));
    Serial.println(state);
    while (true);
  }

  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Conectando a WiFi...");
  }

  Serial.println("¡WiFi Conectado!");
}

void loop() {
  Serial.println("Esperando paquete LoRa...");
  String str;
  int state = radio.receive(str);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.print("Dato recibido via LoRa: ");
    Serial.println(str);
    
    // Dibujar en pantalla OLED
    u8g2.clearBuffer();
    u8g2.drawStr(0, 15, "DATO:");
    u8g2.setFont(u8g2_font_9x15_tf); 
    u8g2.setCursor(0, 35);
    u8g2.print(str.c_str());
    
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.setCursor(0, 60);
    u8g2.print("RSSI: "); u8g2.print(radio.getRSSI());
    u8g2.print(" dBm");
    u8g2.sendBuffer();
    
    delay(100); 

    float volt = 0;
    int perc = 0;

    int parsed = sscanf(str.c_str(), "%f,%d", &volt, &perc);

    if (parsed != 2) {
        Serial.println("Error: datos LoRa inválidos");
        return;
    }

    // Enviar al Backend en NestJS
    if (WiFi.status() == WL_CONNECTED) {
      // 👇 CONFIGURACIÓN DEL CLIENTE SEGURO PARA CLOUDFLARE
      WiFiClientSecure client;
      client.setInsecure(); // Ignora la validación estricta del certificado SSL (ideal para .trycloudflare)

      HTTPClient http;

      // Iniciamos la conexión pasándole el cliente seguro
      http.begin(client, serverName);
      
      http.addHeader("Content-Type", "application/json");
      http.addHeader("x-simulator-key", apiKey);

      String jsonPayload = "{\"deviceUid\":\"" + String(deviceUid) + "\", \"battery_v\":" + String(volt) + ", \"battery_p\":" + String(perc) + "}";
      
      Serial.println("Enviando JSON al servidor por Cloudflare: " + jsonPayload);

      int httpResponseCode = http.POST(jsonPayload);
      
      Serial.print("Código de respuesta HTTP: ");
      Serial.println(httpResponseCode); 
      Serial.println("Respuesta del servidor: ");
      Serial.println(http.getString());
      
      http.end();
    }
  }

  delay(10); 
}