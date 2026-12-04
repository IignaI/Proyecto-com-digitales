#include <Wire.h>     // Bus I2C para comunicarse con el MPU-6050
#include <MPU6050.h>  // Librería para leer acelerómetro y giroscopio del MPU-6050
#include <esp_now.h>  // Protocolo ESP-NOW para recibir paquetes sin router
#include <WiFi.h>     // Hardware Wi-Fi base necesario para ESP-NOW

// --- PINES MPU-6050 ---
const int SDA_PIN = 3; // Datos I2C (GPIO3)
const int SCL_PIN = 4; // Reloj I2C (GPIO4)
const int INT_PIN = 2; // Pin de interrupción Data Ready del MPU-6050 (GPIO2)

// --- PINES PWM DE LOS 4 MOTORES ---
const int pinMotor1 = 0; // Salida PWM motor 1 (GPIO0)
const int pinMotor2 = 1; // Salida PWM motor 2 (GPIO1)
const int pinMotor3 = 5; // Salida PWM motor 3 (GPIO5)
const int pinMotor4 = 6; // Salida PWM motor 4 (GPIO6)

// --- CANALES LEDC ---
// Cada motor usa un canal LEDC distinto para generar su señal PWM independiente
const int canalMotor1 = 0;
const int canalMotor2 = 1;
const int canalMotor3 = 2;
const int canalMotor4 = 3;

const uint32_t frecuenciaPwm = 25000; // 25 kHz: evita ruido audible en motores coreless
const uint8_t resolucionBits = 8;     // Resolución de 8 bits -> ciclo útil de 0 a 255

// --- ESTRUCTURA ESP-NOW ---
// Debe coincidir exactamente con la estructura enviada por el control remoto
typedef struct struct_prueba {
  int x1;
  int y1;
  int x2;
  int y2;
} struct_prueba;

// Último paquete válido recibido y mutex para evitar condiciones de carrera entre núcleos/ISR
struct_prueba datosRecibidos = {0, 0, 0, 0};
portMUX_TYPE muxDatos = portMUX_INITIALIZER_UNLOCKED;

// --- ESTADO MPU-6050 Y FILTRO COMPLEMENTARIO ---
MPU6050 mpu;
volatile bool datoListo = false;    // Bandera activada por la ISR cuando hay muestra nueva
float angX = 0.0f, angY = 0.0f;     // Ángulos estimados en grados (Pitch / Roll)
unsigned long tPrevUs = 0;          // Marca de tiempo anterior en microsegundos para calcular dt
unsigned long tUltimoMotorMs = 0;   // Último instante en que se actualizaron los motores
unsigned long tUltimoPrintMs = 0;   // Último instante en que se imprimió por Serial

// Rutina de interrupción (ISR): solo marca que el MPU-6050 tiene datos listos
void IRAM_ATTR isrMPU6050() {
  datoListo = true;
}

// Callback de recepción ESP-NOW: copia el paquete entrante si el tamaño coincide
void OnDataRecv(const esp_now_recv_info *info, const uint8_t *incomingData, int len) {
  if (len == sizeof(struct_prueba)) {
    portENTER_CRITICAL_ISR(&muxDatos);
    memcpy(&datosRecibidos, incomingData, sizeof(struct_prueba));
    portEXIT_CRITICAL_ISR(&muxDatos);
  }
}

// Lee acelerómetro y giroscopio cuando hay dato nuevo y fusiona ángulos con filtro complementario
void actualizarMPU() {
  if (!datoListo) return; // Sale rápido si aún no disparó la interrupción del sensor

  // Limpia la bandera de forma atómica para no perder o pisar interrupciones
  noInterrupts();
  datoListo = false;
  interrupts();

  // Calcula el tiempo transcurrido (dt) en segundos desde la lectura anterior
  unsigned long ahoraUs = micros();
  float dt = (ahoraUs - tPrevUs) / 1000000.0f;
  tPrevUs = ahoraUs;
  if (dt <= 0.0f || dt > 0.2f) dt = 0.02f; // Protección ante saltos del contador o primer ciclo

  // Lee valores crudos de aceleración (ax, ay, az) y velocidad angular (gx, gy, gz)
  int16_t ax, ay, az, gx, gy, gz;
  mpu.getAcceleration(&ax, &ay, &az);
  mpu.getRotation(&gx, &gy, &gz);

  // Convierte aceleración cruda a unidades de gravedad (g) según sensibilidad por defecto (+/-2g -> 16384 LSB/g)
  float accX = ax / 16384.0f;
  float accY = ay / 16384.0f;
  float accZ = az / 16384.0f;

  // Calcula inclinación estimada a partir del vector gravedad (estable a largo plazo, ruidosa ante vibraciones)
  float angAccX = atan2(accY, accZ) * 180.0f / PI;
  float angAccY = atan2(-accX, sqrt(accY * accY + accZ * accZ)) * 180.0f / PI;

  // Convierte velocidad angular cruda a deg/s según sensibilidad por defecto (+/-250 deg/s -> 131 LSB/(deg/s))
  float gyrX = gx / 131.0f;
  float gyrY = gy / 131.0f;

  // Filtro complementario: 98% integración del giroscopio (rápida) + 2% corrección por acelerómetro (sin deriva)
  angX = 0.98f * (angX + gyrX * dt) + 0.02f * angAccX;
  angY = 0.98f * (angY + gyrY * dt) + 0.02f * angAccY;
}

// Lee el último valor de throttle (y2) y actualiza el PWM de los 4 motores cada 20 ms
void actualizarMotores() {
  unsigned long ahoraMs = millis();
  if (ahoraMs - tUltimoMotorMs < 20) return; // Limita la actualización de motores a ~50 Hz (cada 20 ms)
  tUltimoMotorMs = ahoraMs;

  // Toma una copia local segura de los datos recibidos por ESP-NOW
  struct_prueba copiaDatos;
  portENTER_CRITICAL(&muxDatos);
  copiaDatos = datosRecibidos;
  portEXIT_CRITICAL(&muxDatos);

  // Mapea el eje y2 (0..4095) a ciclo útil PWM de 8 bits (0..255)
  int duty = constrain(map(copiaDatos.y2, 0, 4095, 0, 255), 0, 255);

  // Aplica el mismo duty a los 4 motores (todavía sin mezcla de actitud/estabilización)
  ledcWrite(pinMotor1, duty);
  ledcWrite(pinMotor2, duty);
  ledcWrite(pinMotor3, duty);
  ledcWrite(pinMotor4, duty);
}

// Imprime ángulos y valores del control por puerto serie cada 100 ms sin bloquear el loop
void imprimirEstado() {
  unsigned long ahoraMs = millis();
  if (ahoraMs - tUltimoPrintMs < 100) return;
  tUltimoPrintMs = ahoraMs;

  struct_prueba copiaDatos;
  portENTER_CRITICAL(&muxDatos);
  copiaDatos = datosRecibidos;
  portEXIT_CRITICAL(&muxDatos);

  Serial.print("Roll:");
  Serial.print(angY, 1);
  Serial.print(" Pitch:");
  Serial.print(angX, 1);
  Serial.print(" | x1:");
  Serial.print(copiaDatos.x1);
  Serial.print(" y1:");
  Serial.print(copiaDatos.y1);
  Serial.print(" x2:");
  Serial.print(copiaDatos.x2);
  Serial.print(" y2:");
  Serial.println(copiaDatos.y2);
}

void setup() {
  Serial.begin(115200);
  unsigned long start = millis();
  while (!Serial && (millis() - start < 1500)); // Espera breve por USB Serial sin colgarse si no hay PC

  // Inicializa bus I2C y verifica conexión con el MPU-6050
  Wire.begin(SDA_PIN, SCL_PIN);
  mpu.initialize();
  if (!mpu.testConnection()) {
    Serial.println("Error: No se encuentra el MPU-6050.");
    while (1);
  }

  // Habilita interrupción por dato nuevo y la asocia al flanco ascendente en INT_PIN
  mpu.setIntDataReadyEnabled(true);
  pinMode(INT_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(INT_PIN), isrMPU6050, RISING);
  tPrevUs = micros();

  // Configura Wi-Fi en modo estación (STA) sin conectar a AP para usar ESP-NOW
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error al inicializar ESP-NOW");
    while (1);
  }
  esp_now_register_recv_cb(OnDataRecv);

  // Vincula los 4 pines de motor a sus canales LEDC con frecuencia de 25 kHz y 8 bits
  ledcAttachChannel(pinMotor1, frecuenciaPwm, resolucionBits, canalMotor1);
  ledcAttachChannel(pinMotor2, frecuenciaPwm, resolucionBits, canalMotor2);
  ledcAttachChannel(pinMotor3, frecuenciaPwm, resolucionBits, canalMotor3);
  ledcAttachChannel(pinMotor4, frecuenciaPwm, resolucionBits, canalMotor4);

  // Muestra la MAC de esta placa para emparejarla desde el control emisor
  Serial.print("Listo. MAC: ");
  Serial.println(WiFi.macAddress());
}

void loop() {
  actualizarMPU();     // Procesa lecturas del MPU-6050 cuando hay dato nuevo
  actualizarMotores(); // Actualiza el PWM de los 4 motores cada 20 ms
  imprimirEstado();  // Reporta telemetría por Serial cada 100 ms
}