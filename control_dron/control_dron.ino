#include "PlaquetaSuperReciclada.h" // Librería para control de la placa
#include <esp_now.h>                // Librería para el protocolo ESP-NOW
#include <WiFi.h>                   // Librería para hardware Wi-Fi

// Dirección MAC única de la placa receptora (6 bytes hexadecimales)
uint8_t macReceptor[] = {0xE8, 0x3D, 0xC1, 0x84, 0x9A, 0xA4};

typedef struct struct_prueba {
  int x1;
  int y1;
  int x2;
  int y2;
} struct_prueba;

// Definición de pines analógicos
const int piny2 = 4; // GPIO4 (ADC1_4)
const int pinx2 = 3; // GPIO3 (ADC1_3)
const int piny1 = 1; // GPIO1 (ADC1_1)
const int pinx1 = 0; // GPIO0 (ADC1_0)

int anteriorx1 = 0;
int anteriory1 = 0;
int anteriorx2 = 0;
int anteriory2 = 0;

// --- PINES PARA PANTALLA HT1621 ---
const int PIN_CS   = 2; // GPIO2
const int PIN_DATA = 6; // GPIO6
const int PIN_WR   = 5; // GPIO5

PlaquetaSuperReciclada pantalla(PIN_CS, PIN_DATA, PIN_WR);

struct_prueba datosEnviar;
esp_now_peer_info_t peerInfo;

unsigned long ultimoEnvio = 0;
unsigned long ultimoDisplay = 0;
unsigned long ultimoPrint = 0;

const unsigned long INTERVALO_ENVIO = 15;   // ms entre paquetes ESP-NOW
const unsigned long INTERVALO_DISPLAY = 75; // ms entre refrescos de pantalla

void OnDataSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  // Callback silencioso para no agregar prints en cada envío
}

int analogReadPromediado(int pin) {
  long suma = 0;
  for (int i = 0; i < 6; i++) {
    suma += analogRead(pin);
    delayMicroseconds(5);
  }
  return (suma / 6);
}

int leerEjeAdaptativo(int pin, int &anterior, bool tieneCentro) {
  int lecturaA = 4095 - analogReadPromediado(pin);
  int lecturaB = 4095 - analogReadPromediado(pin);

  int actual = (lecturaA + lecturaB) / 2;
  int ruido = abs(lecturaA - lecturaB);
  int cambio = 10 + (ruido * 2);

  if (abs(anterior - actual) >= cambio) {
    if (actual < cambio) {
      actual = 0;
    } else if (actual >= (4095 - cambio)) {
      actual = 4095;
    } else if (tieneCentro && actual > 1850 && actual < 2250) {
      actual = 2048;
    }
    anterior = actual;
  }

  if (tieneCentro) {
    if (cambio > 50) {
      pantalla.setH(true);
      pantalla.setL(false);
    } else {
      pantalla.setL(true);
      pantalla.setH(false);
    }
  }

  return anterior;
}

void setup() {
  Serial.begin(115200);
  analogSetAttenuation(ADC_11db);

  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) return;

  esp_now_register_send_cb(OnDataSent);

  memcpy(peerInfo.peer_addr, macReceptor, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);

  pantalla.begin();
  pantalla.setMedio(true);
  pantalla.setVolante(true);
}

void loop() {
  leerEjeAdaptativo(pinx1, anteriorx1, true);
  leerEjeAdaptativo(piny1, anteriory1, true);
  leerEjeAdaptativo(pinx2, anteriorx2, true);
  leerEjeAdaptativo(piny2, anteriory2, false);

  unsigned long ahora = millis();

  if (ahora - ultimoDisplay >= INTERVALO_DISPLAY) {
    ultimoDisplay = ahora;
    pantalla.setEjeAdelanteAtras(anteriory1);
    pantalla.setEjeIzquierdaDerecha(anteriorx1);
    pantalla.setEjeRotacion(anteriorx2);
    pantalla.setEjePotencia(anteriory2);
    pantalla.updateDisplay();
  }

  if (ahora - ultimoEnvio >= INTERVALO_ENVIO) {
    ultimoEnvio = ahora;

    datosEnviar.x1 = anteriorx1;
    datosEnviar.y1 = anteriory1;
    datosEnviar.x2 = anteriorx2;
    datosEnviar.y2 = anteriory2;

    esp_now_send(macReceptor, (uint8_t *)&datosEnviar, sizeof(datosEnviar));
  }

  if (Serial && (ahora - ultimoPrint >= 150)) {
    ultimoPrint = ahora;
    Serial.print("Eje X1: ");
    Serial.print(anteriorx1);
    Serial.print(" | Eje Y1: ");
    Serial.print(anteriory1);
    Serial.print("   ||||    Eje X2: ");
    Serial.print(anteriorx2);
    Serial.print(" | Eje Y2: ");
    Serial.println(anteriory2);
  }
}