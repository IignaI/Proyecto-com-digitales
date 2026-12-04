#ifndef PLAQUETA_SUPER_RECICLADA_H
#define PLAQUETA_SUPER_RECICLADA_H

#include <Arduino.h>

class PlaquetaSuperReciclada {
private:
  uint8_t csPin;
  uint8_t dataPin;
  uint8_t wrPin;
  uint8_t lcdBuffer[32];

  void sendBit(bool bitVal);
  void sendCmd(byte cmd);
  void writeRAM(byte addr, byte data);
  void setStepList(const int steps[], int count, bool state);

public:
  // Constructor
  PlaquetaSuperReciclada(uint8_t cs, uint8_t data, uint8_t wr);

  // Métodos de inicialización y refresco
  void begin();
  void clearDisplay();
  void updateDisplay();

  // Control manual por bit/rango
  void setStep(int step, bool state);
  void setRange(int startStep, int endStep, bool state);

  // Encendido individual por zonas (Comandos por nombre)
  void setGiroIzquierda(bool state);
  void setRotacionIzquierda(bool state);
  void setDPON(bool state);
  void setL(bool state);
  void setH(bool state);
  void setBateria(bool state);
  void setBarraVerticalDerecha(bool state);
  void setRellenoBateria(bool state);
  void setBarraPotenciaDerecha(bool state);
  void setBarraHorizontalDerecha(bool state);
  void setRotacionDerecha(bool state);
  void setDerecha(bool state);
  void setAdelante(bool state);
  void setVolante(bool state);
  void setMedio(bool state);
  void setAtras(bool state);
  void setBarraHorizontalIzquierda(bool state);
  void setBarraPotenciaIzquierda(bool state);
  void setAntena(bool state);
  void setSenal(bool state);
  void setMode1(bool state);
  void setMode2(bool state);
  void setBarraVerticalIzquierda(bool state);

  // Funciones de control proporcional por potenciómetro (0 - 4095)
  void setEjeAdelanteAtras(int val);        // Controla Adelante (2048->4095) y Atrás (2048->0)
  void setEjeIzquierdaDerecha(int val);    // Controla Derecha (2048->4095) y Giro Izq (2048->0)
  void setEjeRotacion(int val);            // Controla Rotación Der (2048->4095) y Rotación Izq (2048->0)
  void setEjePotencia(int val);            // Controla Barras de Potencia Izq y Der en simultáneo (0->4095)
};

#endif