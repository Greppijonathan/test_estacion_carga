#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <Adafruit_MLX90614.h>
#include <RTClib.h>

// --- CONFIGURACIÓN Y OBJETOS ---
TFT_eSPI tft = TFT_eSPI();
Adafruit_MLX90614 mlx = Adafruit_MLX90614();
RTC_DS3231 rtc;

#define PCF8574_ADDR 0x20

// --- PALETA DE COLORES ---
#define C_FONDO 0xEF5D
#define C_CAJA 0xFFFF
#define C_BORDE 0xC618
#define C_ETIQUETA 0x52AA
#define C_VALOR 0x915C
#define C_ALERTA 0xF800
#define C_BOTON_TXT 0xFFFF

// --- GRILLA ---
const int MARGEN = 6;
const int ANCHO_CAJA = 110;
const int ALTO_CAJA = 98;

// --- VARIABLES GLOBALES ---
bool botonPresionado = false;
uint8_t estadoPCF = 0xFF; // Iniciamos con todos en HIGH (LEDs apagados en lógica sinking)

// --- PROTOTIPOS ---
void dibujarCajaBase(int index, String titulo);
void actualizarValor(int index, float valor, String unidad);
void actualizarTexto(int index, String texto);
void calcularPosicion(int index, int &x, int &y);
void dibujarBotonTest(bool presionado);
void esperarConfiguracionInicial();
void escribirPCF(uint8_t valor);

void setup()
{
  delay(1000);
  Serial.begin(9600);

  tft.init();
  tft.setRotation(2);
  tft.fillScreen(C_FONDO);

  tft.setTextColor(C_BOTON_TXT, C_ALERTA);
  tft.drawCentreString("ESPERANDO PC...", 120, 150, 4);
  tft.drawCentreString("Revise Monitor Serie", 120, 180, 2);

  Wire.begin(4, 5);

  Serial.println("\n--- CHEQUEO DE HARDWARE I2C ---");
  if (rtc.begin())
    Serial.println("[ OK ] RTC DS3231: Encontrado.");
  else
    Serial.println("[FAIL] RTC DS3231: NO DETECTADO.");

  Wire.beginTransmission(0x5A);
  if (Wire.endTransmission() == 0)
  {
    mlx.begin();
    Serial.println("[ OK ] Sensor MLX90614: Encontrado.");
  }
  else
    Serial.println("[FAIL] Sensor MLX90614: NO DETECTADO.");

  Wire.beginTransmission(PCF8574_ADDR);
  if (Wire.endTransmission() == 0)
  {
    escribirPCF(0xFF); // Todos apagados al inicio
    Serial.println("[ OK ] Expansor PCF8574: Encontrado.");
  }
  else
    Serial.println("[FAIL] Expansor PCF8574: NO DETECTADO.");

  Serial.println("--------------------------------\n");

  esperarConfiguracionInicial();

  tft.fillScreen(C_FONDO);
  uint16_t calData[5] = {326, 3325, 464, 3359, 2};
  tft.setTouch(calData);

  dibujarCajaBase(0, "T. AMBIENTE");
  dibujarCajaBase(1, "T. OBJETO");
  dibujarBotonTest(false);
  dibujarCajaBase(3, "FECHA");
  dibujarCajaBase(4, "HORA");
  dibujarCajaBase(5, "ESTADO");
}

void loop()
{
  // --- A. MANEJO TÁCTIL ---
  uint16_t t_x = 0, t_y = 0;
  bool tocando = tft.getTouch(&t_x, &t_y);

  if (tocando)
  {
    int btnX, btnY;
    calcularPosicion(2, btnX, btnY);
    if (t_x >= btnX && t_x <= (btnX + ANCHO_CAJA) && t_y >= btnY && t_y <= (btnY + ALTO_CAJA))
    {
      if (!botonPresionado)
      {
        botonPresionado = true;
        dibujarBotonTest(true);
      }
    }
  }
  else
  {
    if (botonPresionado)
    {
      botonPresionado = false;
      dibujarBotonTest(false);
    }
  }

  // --- B. REPORTE (500ms) Y LÓGICA DE SECUENCIADOR ---
  static unsigned long ultimaLectura = 0;
  static int pasoSecuencia = 0; // Variable para controlar cuál LED se prende

  if (millis() - ultimaLectura > 500)
  {
    // Lógica Secuencial:
    // En lógica sinking (VCC -> LED -> Pin), el 0 enciende y el 1 apaga.
    if (pasoSecuencia == 0)
      estadoPCF = 0b11111110; // P0=LOW (ON), P1=HIGH (OFF), P2=HIGH (OFF)
    else if (pasoSecuencia == 1)
      estadoPCF = 0b11111101; // P0=HIGH, P1=LOW (ON), P2=HIGH
    else if (pasoSecuencia == 2)
      estadoPCF = 0b11111011; // P0=HIGH, P1=HIGH, P2=LOW (ON)

    escribirPCF(estadoPCF);
    pasoSecuencia = (pasoSecuencia + 1) % 3; // Reinicia a 0 después de llegar a 2

    float tempAmb = mlx.readAmbientTempC();
    float tempObj = mlx.readObjectTempC();
    DateTime now = rtc.now();

    char strFecha[12], strHora[10];
    sprintf(strFecha, "%02d-%02d-%02d", now.day(), now.month(), now.year() % 100);
    sprintf(strHora, "%02d:%02d", now.hour(), now.minute());

    actualizarValor(0, tempAmb, "C");
    actualizarValor(1, tempObj, "C");
    actualizarTexto(3, strFecha);
    actualizarTexto(4, strHora);
    actualizarTexto(5, "ACTIVO");

    // --- SALIDA CONSOLA SEGÚN FORMATO SOLICITADO ---
    Serial.print("T ambiente: ");
    Serial.print(tempAmb, 2);
    Serial.print(" || T objeto: ");
    Serial.print(tempObj, 2);
    Serial.print(" || Boton: ");
    Serial.print(botonPresionado ? "Presionado" : "No tocado");
    Serial.print(" || Fecha: ");
    Serial.print(strFecha);
    Serial.print(" || Hora: ");
    Serial.print(strHora);

    // Mostramos el nivel lógico del pin (HIGH/LOW)
    Serial.print(" || P0: ");
    Serial.print((estadoPCF & 0x01) ? "HIGH" : "LOW");
    Serial.print(" || P1: ");
    Serial.print((estadoPCF & 0x02) ? "HIGH" : "LOW");
    Serial.print(" || P2: ");
    Serial.println((estadoPCF & 0x04) ? "HIGH" : "LOW");

    ultimaLectura = millis();
  }
}

void escribirPCF(uint8_t valor)
{
  Wire.beginTransmission(PCF8574_ADDR);
  Wire.write(valor);
  Wire.endTransmission();
}

// --- FUNCIONES DE SOPORTE (ESQUEMA TFT) ---
void esperarConfiguracionInicial()
{
  while (Serial.available())
    Serial.read();
  Serial.println("========================================");
  Serial.println("   PAUSA DE INICIO - AJUSTE DE RELOJ");
  Serial.println("========================================");
  DateTime now = rtc.now();
  Serial.print(">> Hora actual: ");
  Serial.print(now.year());
  Serial.print("/");
  Serial.print(now.month());
  Serial.print("/");
  Serial.println(now.day());
  Serial.println("----------------------------------------");
  Serial.println("Escribe 'SET AAAA,MM,DD,hh,mm,ss' o 'OK'");
  Serial.println("========================================\n");

  bool salir = false;
  while (!salir)
  {
    if (Serial.available() > 0)
    {
      String input = Serial.readStringUntil('\n');
      input.trim();
      input.toUpperCase();
      if (input == "OK")
      {
        Serial.println(">> Iniciando...");
        salir = true;
      }
      else if (input.startsWith("SET"))
      {
        int y, m, d, h, min, s;
        if (sscanf(input.c_str(), "SET %d,%d,%d,%d,%d,%d", &y, &m, &d, &h, &min, &s) == 6)
        {
          rtc.adjust(DateTime(y, m, d, h, min, s));
          Serial.println(">> [EXITO] Hora actualizada.");
        }
      }
    }
    yield();
  }
}

void dibujarBotonTest(bool presionado)
{
  int x, y;
  calcularPosicion(2, x, y);
  uint16_t colorFondo = presionado ? C_VALOR : C_CAJA;
  uint16_t colorTexto = presionado ? C_BOTON_TXT : C_VALOR;
  tft.fillRoundRect(x, y, ANCHO_CAJA, ALTO_CAJA, 8, colorFondo);
  tft.drawRoundRect(x, y, ANCHO_CAJA, ALTO_CAJA, 8, C_BORDE);
  tft.setTextColor(colorTexto, colorFondo);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("TEST", x + (ANCHO_CAJA / 2), y + (ALTO_CAJA / 2), 4);
}

void dibujarCajaBase(int index, String titulo)
{
  int x, y;
  calcularPosicion(index, x, y);
  tft.fillRoundRect(x, y, ANCHO_CAJA, ALTO_CAJA, 8, C_CAJA);
  tft.drawRoundRect(x, y, ANCHO_CAJA, ALTO_CAJA, 8, C_BORDE);
  tft.setTextColor(C_ETIQUETA, C_CAJA);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(titulo, x + (ANCHO_CAJA / 2), y + 20, 2);
}

void actualizarValor(int index, float valor, String unidad)
{
  if (index == 2)
    return;
  int x, y;
  calcularPosicion(index, x, y);
  tft.setTextColor(C_VALOR, C_CAJA);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(ANCHO_CAJA - 10);
  tft.drawString(String(valor, 1) + unidad, x + (ANCHO_CAJA / 2), y + 55, 4);
  tft.setTextPadding(0);
}

void actualizarTexto(int index, String texto)
{
  int x, y;
  calcularPosicion(index, x, y);
  tft.setTextColor(C_VALOR, C_CAJA);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(ANCHO_CAJA - 10);
  tft.drawString(texto, x + (ANCHO_CAJA / 2), y + 55, 4);
  tft.setTextPadding(0);
}

void calcularPosicion(int index, int &x, int &y)
{
  int col = index % 2;
  int row = index / 2;
  x = MARGEN + (col * (ANCHO_CAJA + MARGEN));
  y = MARGEN + (row * (ALTO_CAJA + MARGEN));
}