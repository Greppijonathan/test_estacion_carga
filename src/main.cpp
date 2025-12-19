#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <Adafruit_MLX90614.h>

// --- CONFIGURACIÓN Y OBJETOS ---
TFT_eSPI tft = TFT_eSPI();
Adafruit_MLX90614 mlx = Adafruit_MLX90614();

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
void calcularPosicion(int index, int &x, int &y);
void dibujarBotonTest(bool presionado);

void setup()
{
  Serial.begin(9600);

  // 1. Iniciar Pantalla
  tft.init();
  tft.setRotation(2); // Vertical Invertido
  tft.fillScreen(C_FONDO);

  // 2. CALIBRACIÓN (Tus datos fijos)
  uint16_t calData[5] = {326, 3325, 464, 3359, 2};
  tft.setTouch(calData);

  // 3. Dibujar Interfaz
  dibujarCajaBase(0, "T. AMBIENTE");
  dibujarCajaBase(1, "T. OBJETO");
  dibujarBotonTest(false); // Botón en reposo
  dibujarCajaBase(3, "CAMPO 4");
  dibujarCajaBase(4, "CAMPO 5");
  dibujarCajaBase(5, "CAMPO 6");

  // 4. Iniciar Sensor
  Wire.begin(4, 5);
  if (!mlx.begin())
  {
    tft.setTextColor(C_ALERTA, C_CAJA);
    tft.drawCentreString("! ERROR SENSOR !", 120, 160, 4);
  }
}

void loop()
{
  // --- A. MANEJO DEL BOTÓN (Alta velocidad) ---
  // El touch se lee en cada vuelta del loop para que reaccione rápido
  uint16_t t_x = 0, t_y = 0;
  bool tocando = tft.getTouch(&t_x, &t_y);

  if (tocando)
  {
    int btnX, btnY;
    calcularPosicion(2, btnX, btnY);

    // Verificar si toca dentro del botón TEST
    if (t_x >= btnX && t_x <= (btnX + ANCHO_CAJA) &&
        t_y >= btnY && t_y <= (btnY + ALTO_CAJA))
    {

      if (!botonPresionado)
      {
        botonPresionado = true;
        dibujarBotonTest(true); // Cambiar color visualmente
      }
    }
  }
  else
  {
    // Si suelta el dedo
    if (botonPresionado)
    {
      botonPresionado = false;
      dibujarBotonTest(false); // Restaurar color
    }
  }

  // --- B. LECTURA SENSOR Y REPORTE SERIAL (Cada 500ms) ---
  static unsigned long ultimaLectura = 0;
  if (millis() - ultimaLectura > 500)
  {

    // 1. Leer Temperaturas
    float tempAmb = mlx.readAmbientTempC();
    float tempObj = mlx.readObjectTempC();

    // 2. Actualizar Pantalla
    actualizarValor(0, tempAmb, "C");
    actualizarValor(1, tempObj, "C");

    // 3. REPORTE SERIAL CON FORMATO SOLICITADO
    Serial.print("T ambiente: ");
    Serial.print(tempAmb, 2); // 2 decimales

    Serial.print(" || T objeto: ");
    Serial.print(tempObj, 2);

    Serial.print(" || Boton: ");
    if (botonPresionado)
    {
      Serial.println("Presionado");
    }
    else
    {
      Serial.println("No tocado");
    }

    ultimaLectura = millis();
  }
}

// --- FUNCIONES ---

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

void calcularPosicion(int index, int &x, int &y)
{
  int col = index % 2;
  int row = index / 2;
  x = MARGEN + (col * (ANCHO_CAJA + MARGEN));
  y = MARGEN + (row * (ALTO_CAJA + MARGEN));
}