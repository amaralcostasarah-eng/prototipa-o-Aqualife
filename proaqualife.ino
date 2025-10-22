#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>

// ==================== CONFIGURAÇÃO WIFI ====================
const char* ssid = "BMI SAMUEL COSTA";
const char* password = "123SARAH";

// ⬅️ SEU IP CORRETO
const char* serverURL = "http://192.168.1.10/aqualife/salvar_dados.php";

// ==================== SENSOR ULTRASSÔNICO ====================
#define TRIG 4   // GPIO4 (D2)
#define ECHO 5   // GPIO5 (D1)

const int ALTURA_POTE = 19;
const float ML_POR_CM = 440.0;

// ==================== SENSOR DE pH ====================
#define PH_PIN A0
#define NUM_AMOSTRAS 10

float vPh7 = 0.68;
float vPh4 = 0.50;
float slope;
float offset;

// ==================== FUNÇÃO DE LEITURA DO pH ====================
float lerPH() {
  int soma = 0;
  int leiturasValidas = 0;

  for (int i = 0; i < NUM_AMOSTRAS; i++) {
    int leitura = analogRead(PH_PIN);
    if (leitura > 5 && leitura < 1015) {
      soma += leitura;
      leiturasValidas++;
    }
    delay(50);
  }

  if (leiturasValidas == 0) return -1;

  float media = (float)soma / leiturasValidas;
  float tensao = (media / 1024.0) * 1.0;
  float ph = slope * tensao + offset;

  if (ph < 0) ph = 0;
  if (ph > 14) ph = 14;

  return ph;
}

// ==================== FUNÇÃO ENVIAR DADOS ====================
void enviarParaWeb(float nivel, float ph, float volume) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    WiFiClient client;
    
    String url = String(serverURL) + "?nivel=" + String(nivel, 1) + 
                 "&ph=" + String(ph, 2) + 
                 "&volume=" + String(volume, 0);
    
    Serial.print("📡 Enviando para: ");
    Serial.println(url);
    
    http.begin(client, url);
    int httpCode = http.GET();
    
    if (httpCode > 0) {
      String resposta = http.getString();
      Serial.print("✅ Resposta: ");
      Serial.println(resposta);
    } else {
      Serial.print("❌ Erro HTTP: ");
      Serial.println(httpCode);
    }
    
    http.end();
  } else {
    Serial.println("❌ WiFi desconectado!");
  }
}

// ==================== SETUP ====================
void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  
  // Conectar WiFi
  WiFi.begin(ssid, password);
  Serial.println("📶 Conectando WiFi...");
  
  // Aguardar conexão
  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 15) {
    delay(1000);
    Serial.print(".");
    tentativas++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi Conectado!");
    Serial.print("📡 IP do ESP: ");
    Serial.println(WiFi.localIP());
    Serial.println("🌐 Servidor: 192.168.1.10");
  } else {
    Serial.println("\n❌ Falha WiFi!");
  }

  // Calibração pH
  slope = (7.0 - 4.0) / (vPh7 - vPh4);
  offset = 7.0 - slope * vPh7;

  Serial.println("\n=== SISTEMA AQUALIFE INICIADO ===");
  delay(2000);
}

// ==================== LOOP ====================
void loop() {
  // ===== MEDIÇÃO REAL DE NÍVEL =====
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  long duracao = pulseIn(ECHO, HIGH, 30000);
  float distancia = duracao * 0.034 / 2;

  // Verificar leitura do ultrassônico
  if (distancia <= 0 || distancia > ALTURA_POTE + 10) {
    Serial.println("❌ Erro: Sensor ultrassônico fora do range");
    distancia = ALTURA_POTE / 2;
  }

  float alturaAgua = ALTURA_POTE - distancia;
  if (alturaAgua < 0) alturaAgua = 0;
  if (alturaAgua > ALTURA_POTE) alturaAgua = ALTURA_POTE;

  float volume = alturaAgua * ML_POR_CM;

  // ===== MEDIÇÃO REAL DE pH =====
  float phValue = lerPH();

  // Gerenciar erros do sensor de pH
  static float ultimoPhValido = 7.0;
  if (phValue < 0) {
    phValue = ultimoPhValido;
    Serial.println("⚠️  Sensor pH com erro - usando valor anterior");
  } else {
    ultimoPhValido = phValue;
  }

  // ===== EXIBIÇÃO NO SERIAL =====
  Serial.println("\n=== LEITURA REAL DOS SENSORES ===");
  Serial.print("📏 Distância: "); Serial.print(distancia); Serial.println(" cm");
  Serial.print("💧 Altura água: "); Serial.print(alturaAgua); Serial.println(" cm");
  Serial.print("📊 Volume: "); Serial.print(volume); Serial.println(" ml");
  Serial.print("🧪 pH: "); Serial.print(phValue, 2);
  
  if (phValue < 6.5) Serial.println(" (ÁCIDO)");
  else if (phValue > 7.5) Serial.println(" (ALCALINO)");
  else Serial.println(" (NEUTRO)");

  // ===== ENVIO PARA WEB =====
  enviarParaWeb(alturaAgua, phValue, volume);

  Serial.println("--------------------------------------");
  delay(5000); // Espera 5 segundos entre medições
}