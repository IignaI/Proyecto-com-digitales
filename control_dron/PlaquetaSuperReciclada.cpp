#include "PlaquetaSuperReciclada.h"

#define DELAY_US 5

// Tablas de pasos discontinuos de la pantalla
const int stepsAdelante[]   = {82, 75, 74, 73, 72};
const int stepsAtras[]      = {81, 87, 86, 85, 84};
const int stepsDerecha[]    = {79, 78, 77, 76, 68};
const int stepsIzquierda[]    = {11, 10, 9, 8, 12};
const int stepsRotIzquierda[] = {16, 17, 18, 19, 13, 14, 15};
const int stepsRotDerecha[] = {64, 65, 66, 67, 69, 70, 71};
const int stepsPotenciaDerecha[]   = {40, 48, 49, 50, 51, 47, 46, 45, 44, 41, 42, 43};
const int stepsPotenciaIzquierda[] = {108, 100, 101, 102, 103, 107, 106, 105, 104, 109, 110, 111};

static byte prevBuffer[32] = {0};

PlaquetaSuperReciclada::PlaquetaSuperReciclada(uint8_t cs, uint8_t data, uint8_t wr) {
  csPin = cs;
  dataPin = data;
  wrPin = wr;
  memset(lcdBuffer, 0, sizeof(lcdBuffer));
  memset(prevBuffer, 0, sizeof(prevBuffer));
}

void PlaquetaSuperReciclada::sendBit(bool bitVal) {
  digitalWrite(dataPin, bitVal ? HIGH : LOW);
  delayMicroseconds(DELAY_US);
  digitalWrite(wrPin, LOW);
  delayMicroseconds(DELAY_US);
  digitalWrite(wrPin, HIGH);
  delayMicroseconds(DELAY_US);
}

void PlaquetaSuperReciclada::sendCmd(byte cmd) {
  digitalWrite(csPin, LOW);
  delayMicroseconds(2);
  sendBit(1); sendBit(0); sendBit(0);
  for (int i = 7; i >= 0; i--) sendBit((cmd >> i) & 0x01);
  sendBit(0);
  delayMicroseconds(2);
  digitalWrite(csPin, HIGH);
  delayMicroseconds(10);
}

void PlaquetaSuperReciclada::writeRAM(byte addr, byte data) {
  digitalWrite(csPin, LOW);
  delayMicroseconds(2);
  sendBit(1); sendBit(0); sendBit(1);
  for (int i = 5; i >= 0; i--) sendBit((addr >> i) & 0x01);
  for (int i = 0; i < 4; i++) sendBit((data >> i) & 0x01);
  delayMicroseconds(2);
  digitalWrite(csPin, HIGH);
  delayMicroseconds(8);
}

void PlaquetaSuperReciclada::begin() {
  pinMode(csPin, OUTPUT);
  pinMode(dataPin, OUTPUT);
  pinMode(wrPin, OUTPUT);

  digitalWrite(csPin, HIGH);
  digitalWrite(wrPin, HIGH);
  digitalWrite(dataPin, HIGH);
  delay(200);

  sendCmd(0x01); // SYS EN
  sendCmd(0x29); // BIAS 1/3
  sendCmd(0x03); // LCD ON
  sendCmd(0x08); // TONE OFF

  clearDisplay();
}

void PlaquetaSuperReciclada::updateDisplay() {
  for (byte addr = 0; addr < 32; addr++) {
    if (lcdBuffer[addr] != prevBuffer[addr]) {
      writeRAM(addr, lcdBuffer[addr]);
      prevBuffer[addr] = lcdBuffer[addr];
    }
  }
}

void PlaquetaSuperReciclada::clearDisplay() {
  memset(lcdBuffer, 0, sizeof(lcdBuffer));
  for (byte addr = 0; addr < 32; addr++) {
    writeRAM(addr, 0);
    prevBuffer[addr] = 0;
  }
}

void PlaquetaSuperReciclada::setStep(int step, bool state) {
  if (step < 0 || step > 127) return;
  byte addr = step / 4;
  byte bitPos = step % 4;

  if (state) {
    lcdBuffer[addr] |= (1 << bitPos);
  } else {
    lcdBuffer[addr] &= ~(1 << bitPos);
  }
}

void PlaquetaSuperReciclada::setRange(int startStep, int endStep, bool state) {
  for (int s = startStep; s <= endStep; s++) {
    setStep(s, state);
  }
}

void PlaquetaSuperReciclada::setStepList(const int steps[], int count, bool state) {
  for (int i = 0; i < count; i++) {
    setStep(steps[i], state);
  }
}

// --- MÉTODOS DE ZONAS INDIVIDUALES ---
void PlaquetaSuperReciclada::setGiroIzquierda(bool state)             { setRange(8, 12, state); }
void PlaquetaSuperReciclada::setRotacionIzquierda(bool state)         { setRange(13, 19, state); }
void PlaquetaSuperReciclada::setDPON(bool state)                      { setStep(20, state); }
void PlaquetaSuperReciclada::setL(bool state)                         { setStep(21, state); }
void PlaquetaSuperReciclada::setH(bool state)                         { setStep(22, state); }
void PlaquetaSuperReciclada::setBateria(bool state)                   { setStep(23, state); }
void PlaquetaSuperReciclada::setBarraVerticalDerecha(bool state)    { setRange(24, 35, state); }
void PlaquetaSuperReciclada::setRellenoBateria(bool state)           { setRange(36, 39, state); }
void PlaquetaSuperReciclada::setBarraPotenciaDerecha(bool state)     { setRange(40, 51, state); }
void PlaquetaSuperReciclada::setBarraHorizontalDerecha(bool state)   { setRange(52, 63, state); }
void PlaquetaSuperReciclada::setRotacionDerecha(bool state)          { setStepList(stepsRotDerecha, 7, state); }
void PlaquetaSuperReciclada::setDerecha(bool state)                   { setStepList(stepsDerecha, 5, state); }
void PlaquetaSuperReciclada::setAdelante(bool state)                  { setStepList(stepsAdelante, 5, state); }
void PlaquetaSuperReciclada::setVolante(bool state)                   { setStep(80, state); }
void PlaquetaSuperReciclada::setMedio(bool state)                     { setStep(83, state); }
void PlaquetaSuperReciclada::setAtras(bool state)                     { setStepList(stepsAtras, 5, state); }
void PlaquetaSuperReciclada::setBarraHorizontalIzquierda(bool state) { setRange(88, 99, state); }
void PlaquetaSuperReciclada::setBarraPotenciaIzquierda(bool state)   { setRange(100, 111, state); }
void PlaquetaSuperReciclada::setAntena(bool state)                    { setStep(112, state); }
void PlaquetaSuperReciclada::setSenal(bool state)                     { setStep(113, state); }
void PlaquetaSuperReciclada::setMode1(bool state)                    { setStep(114, state); }
void PlaquetaSuperReciclada::setMode2(bool state)                    { setStep(115, state); }
void PlaquetaSuperReciclada::setBarraVerticalIzquierda(bool state)  { setRange(116, 127, state); }

// --- CONTROL DE EJES PROPORCIONALES (0 - 4095) ---

void PlaquetaSuperReciclada::setEjeAdelanteAtras(int val) {
  setStepList(stepsAdelante, 5, false);
  setStepList(stepsAtras, 5, false);

  if (val > 2100) {
    int segs = map(val, 2100, 4095, 1, 5);
    setStepList(stepsAdelante, segs, true);
  } else if (val < 1900) {
    int segs = map(val, 1900, 0, 1, 5);
    setStepList(stepsAtras, segs, true);
  }
}

void PlaquetaSuperReciclada::setEjeIzquierdaDerecha(int val) {
  setStepList(stepsIzquierda, 5, false);
  setStepList(stepsDerecha, 5, false);

  if (val > 2100) {
    int segs = map(val, 2100, 4095, 1, 5);
    setStepList(stepsDerecha, segs, true);
  } else if (val < 1900) {
    int segs = map(val, 1900, 0, 1, 5);
    setStepList(stepsIzquierda, segs, true);
  }
}

void PlaquetaSuperReciclada::setEjeRotacion(int val) {
  setStepList(stepsRotIzquierda, 7, false);
  setStepList(stepsRotDerecha, 7, false);

  if (val > 2100) {
    int segs = map(val, 2100, 4095, 1, 7);
    setStepList(stepsRotDerecha, segs, true);
  } else if (val < 1900) {
    int segs = map(val, 1900, 0, 1, 7);
    setStepList(stepsRotIzquierda, segs, true);
  }
}

void PlaquetaSuperReciclada::setEjePotencia(int val) {
  int numSegmentos = map(val, 0, 4095, 0, 11);

  for (int i = 1; i < 12; i++) {
    setStep(stepsPotenciaDerecha[i], false);
    setStep(stepsPotenciaIzquierda[i], false);
  }

  setStep(stepsPotenciaDerecha[0], true);
  setStep(stepsPotenciaIzquierda[0], true);

  for (int i = 1; i <= numSegmentos; i++) {
    setStep(stepsPotenciaDerecha[i], true);
    setStep(stepsPotenciaIzquierda[i], true);
  }
}