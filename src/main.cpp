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

// --- PROTOTIPOS ---
void dibujarCajaBase(int index, String titulo);
void actualizarValor(int index, float valor, String unidad);
void actualizarTexto(int index, String texto);
void calcularPosicion(int index, int &x, int &y);
void dibujarBotonTest(bool presionado);
void esperarConfiguracionInicial(); // <--- FUNCION DE BLOQUEO

void setup()
{
  delay(1000);
  Serial.begin(9600);

  // 1. Iniciar Pantalla
  tft.init();
  tft.setRotation(2);
  tft.fillScreen(C_FONDO); // Pantalla limpia

  // 2. Mensaje en Pantalla mientras espera consola
  tft.setTextColor(C_BOTON_TXT, C_ALERTA); // Texto blanco sobre rojo
  tft.drawCentreString("ESPERANDO PC...", 120, 150, 4);
  tft.drawCentreString("Revise Monitor Serie", 120, 180, 2);

  // 3. Iniciar Hardware
  Wire.begin(4, 5);
  mlx.begin();

  if (!rtc.begin())
  {
    Serial.println("! ERROR: NO SE DETECTA EL RTC !");
  }

  // 4. BLOQUEO: AQUI EL CODIGO SE DETIENE HASTA QUE TU DIGAS
  esperarConfiguracionInicial();

  // 5. Si pasamos el bloqueo, dibujamos la interfaz normal
  tft.fillScreen(C_FONDO); // Limpiamos el mensaje de espera

  // Calibracion
  uint16_t calData[5] = {326, 3325, 464, 3359, 2};
  tft.setTouch(calData);

  // Dibujar Interfaz Principal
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
    if (t_x >= btnX && t_x <= (btnX + ANCHO_CAJA) &&
        t_y >= btnY && t_y <= (btnY + ALTO_CAJA))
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

  // --- B. REPORTE (500ms) ---
  static unsigned long ultimaLectura = 0;
  if (millis() - ultimaLectura > 500)
  {
    float tempAmb = mlx.readAmbientTempC();
    float tempObj = mlx.readObjectTempC();
    DateTime now = rtc.now();

    char strFecha[12];
    sprintf(strFecha, "%02d-%02d-%02d", now.day(), now.month(), now.year() % 100);
    char strHora[10];
    sprintf(strHora, "%02d:%02d", now.hour(), now.minute());

    actualizarValor(0, tempAmb, "C");
    actualizarValor(1, tempObj, "C");
    actualizarTexto(3, strFecha);
    actualizarTexto(4, strHora);
    actualizarTexto(5, "ACTIVO");

    Serial.print("T ambiente: ");
    Serial.print(tempAmb, 2);
    Serial.print(" || T objeto: ");
    Serial.print(tempObj, 2);
    Serial.print(" || Boton: ");
    if (botonPresionado)
      Serial.print("Presionado");
    else
      Serial.print("No tocado");
    Serial.print(" || Fecha: ");
    Serial.print(strFecha);
    Serial.print(" || Hora: ");
    Serial.println(strHora);

    ultimaLectura = millis();
  }
}

// --- FUNCIONES ---

void esperarConfiguracionInicial()
{
  // Limpiamos buffer serial por si hay basura
  while (Serial.available())
    Serial.read();

  Serial.println("\n\n========================================");
  Serial.println("   PAUSA DE INICIO - AJUSTE DE RELOJ");
  Serial.println("========================================");

  // Mostramos la hora actual
  DateTime now = rtc.now();
  Serial.print(">> Hora actual en memoria: ");
  Serial.print(now.year());
  Serial.print("/");
  Serial.print(now.month());
  Serial.print("/");
  Serial.print(now.day());
  Serial.print(" ");
  Serial.print(now.hour());
  Serial.print(":");
  Serial.print(now.minute());
  Serial.print(":");
  Serial.println(now.second());
  Serial.println("----------------------------------------");
  Serial.println("OPCION A: Escribe 'SET AAAA,MM,DD,hh,mm,ss' para cambiarla.");
  Serial.println("OPCION B: Escribe 'OK' para confirmar y arrancar.");
  Serial.println("========================================\n");

  bool salir = false;

  while (!salir)
  {
    if (Serial.available() > 0)
    {
      String input = Serial.readStringUntil('\n');
      input.trim();        // Quitar espacios
      input.toUpperCase(); // Convertir a mayusculas

      if (input == "OK")
      {
        Serial.println(">> Iniciando sistema...");
        salir = true;
      }
      else if (input.startsWith("SET"))
      {
        int y, m, d, h, min, s;
        // Escanear los datos
        int args = sscanf(input.c_str(), "SET %d,%d,%d,%d,%d,%d", &y, &m, &d, &h, &min, &s);

        if (args == 6)
        {
          rtc.adjust(DateTime(y, m, d, h, min, s));
          Serial.println(">> [EXITO] Hora actualizada.");
          Serial.println(">> Escribe 'OK' para iniciar.");
        }
        else
        {
          Serial.println(">> [ERROR] Formato incorrecto.");
          Serial.println(">> Usa: SET 2025,12,30,14,00,00");
        }
      }
      else
      {
        Serial.println(">> Comando no reconocido. Escribe SET... o OK");
      }
    }
    yield(); // Importante para que el ESP no se reinicie por Watchdog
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