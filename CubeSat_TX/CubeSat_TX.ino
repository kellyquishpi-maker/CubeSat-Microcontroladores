
#include <Arduino.h>
#include <math.h>

#define RXD2 16
#define TXD2 17

#define VREF 3.3
#define R1 10000.0
#define R2 10000.0

// Presion de referencia al nivel del mar
#define P0 1013.25

String linea = "";

// ====================================
// CONVERSION HEXADECIMAL
// ====================================

bool decodificarHex(String s,
                    uint8_t *datos,
                    int cantidad)
{
  if (s.length() != cantidad * 2)
    return false;

  for (int i = 0; i < cantidad; i++)
  {
    char a = s[i * 2];
    char b = s[i * 2 + 1];

    if (!isxdigit(a) || !isxdigit(b))
      return false;

    String par = s.substring(i * 2,
                            i * 2 + 2);

    datos[i] = strtoul(par.c_str(),
                       NULL, 16);
  }

  return true;
}

uint16_t leerU16(uint8_t *p)
{
  return (uint16_t)p[0] |
         ((uint16_t)p[1] << 8);
}

int16_t leerS16(uint8_t *p)
{
  return (int16_t)leerU16(p);
}

int16_t leerBE(uint8_t *p)
{
  return (int16_t)(
    ((uint16_t)p[0] << 8) | p[1]);
}

// ====================================
// DIVISOR DE VOLTAJE
// ====================================

void mostrarADC(String datos)
{
  int adc = datos.toInt();

  if (adc < 0 || adc > 1023)
  {
    Serial.println("ADC invalido");
    return;
  }

  float voltajeAN0 =
      adc * VREF / 1023.0;

  float voltajeEntrada =
      voltajeAN0 * (R1 + R2) / R2;

  Serial.println("\n--- DIVISOR DE VOLTAJE ---");

  Serial.print("ADC: ");
  Serial.println(adc);

  Serial.print("Voltaje AN0: ");
  Serial.print(voltajeAN0, 3);
  Serial.println(" V");

  Serial.print("Voltaje entrada estimado: ");
  Serial.print(voltajeEntrada, 3);
  Serial.println(" V");
}

// ====================================
// BMP280
// ====================================

void mostrarBMP(String texto)
{
  uint8_t d[30];

  if (!decodificarHex(texto, d, 30))
  {
    Serial.println("BMP280: trama incorrecta");
    return;
  }

  uint16_t T1 = leerU16(&d[0]);
  int16_t T2 = leerS16(&d[2]);
  int16_t T3 = leerS16(&d[4]);

  uint16_t P1 = leerU16(&d[6]);
  int16_t P2 = leerS16(&d[8]);
  int16_t P3 = leerS16(&d[10]);
  int16_t P4 = leerS16(&d[12]);
  int16_t P5 = leerS16(&d[14]);
  int16_t P6 = leerS16(&d[16]);
  int16_t P7 = leerS16(&d[18]);
  int16_t P8 = leerS16(&d[20]);
  int16_t P9 = leerS16(&d[22]);

  int32_t adcP =
      ((int32_t)d[24] << 12) |
      ((int32_t)d[25] << 4) |
      (d[26] >> 4);

  int32_t adcT =
      ((int32_t)d[27] << 12) |
      ((int32_t)d[28] << 4) |
      (d[29] >> 4);

  if (P1 == 0 ||
      adcP == 0x80000 ||
      adcT == 0x80000)
  {
    Serial.println("BMP280: datos invalidos");
    return;
  }

  // Compensacion de temperatura
  double v1 =
      (adcT / 16384.0 -
       T1 / 1024.0) * T2;

  double x =
      adcT / 131072.0 -
      T1 / 8192.0;

  double v2 = x * x * T3;

  double tf = v1 + v2;
  double temperatura = tf / 5120.0;

  // Compensacion de presion
  v1 = tf / 2.0 - 64000.0;

  v2 = v1 * v1 * P6 / 32768.0;
  v2 += v1 * P5 * 2.0;
  v2 = v2 / 4.0 + P4 * 65536.0;

  v1 =
      (P3 * v1 * v1 / 524288.0 +
       P2 * v1) / 524288.0;

  v1 = (1.0 + v1 / 32768.0) * P1;

  if (v1 == 0)
  {
    Serial.println("BMP280: error calibracion");
    return;
  }

  double p = 1048576.0 - adcP;

  p = (p - v2 / 4096.0) *
      6250.0 / v1;

  v1 = P9 * p * p / 2147483648.0;
  v2 = p * P8 / 32768.0;

  p += (v1 + v2 + P7) / 16.0;

  double presion = p / 100.0;

  if (presion <= 0 ||
      !isfinite(presion))
  {
    Serial.println("BMP280: presion invalida");
    return;
  }

  double altitud =
      44330.0 *
      (1.0 - pow(presion / P0,
                 0.1903));

  Serial.println("\n--- BMP280 ---");

  Serial.print("Temperatura: ");
  Serial.print(temperatura, 2);
  Serial.println(" C");

  Serial.print("Presion: ");
  Serial.print(presion, 2);
  Serial.println(" hPa");

  Serial.print("Altitud estimada: ");
  Serial.print(altitud, 2);
  Serial.println(" m");
}

// ====================================
// MPU6050
// ====================================

void mostrarMPU(String texto)
{
  uint8_t d[14];

  if (!decodificarHex(texto, d, 14))
  {
    Serial.println("MPU6050: trama incorrecta");
    return;
  }

  float ax = leerBE(&d[0]) / 16384.0;
  float ay = leerBE(&d[2]) / 16384.0;
  float az = leerBE(&d[4]) / 16384.0;

  float gx = leerBE(&d[8]) / 131.0;
  float gy = leerBE(&d[10]) / 131.0;
  float gz = leerBE(&d[12]) / 131.0;

  Serial.println("\n--- MPU6050 ---");

  Serial.print("Aceleracion X: ");
  Serial.print(ax, 3);
  Serial.println(" g");

  Serial.print("Aceleracion Y: ");
  Serial.print(ay, 3);
  Serial.println(" g");

  Serial.print("Aceleracion Z: ");
  Serial.print(az, 3);
  Serial.println(" g");

  Serial.print("Giroscopio X: ");
  Serial.print(gx, 2);
  Serial.println(" grados/s");

  Serial.print("Giroscopio Y: ");
  Serial.print(gy, 2);
  Serial.println(" grados/s");

  Serial.print("Giroscopio Z: ");
  Serial.print(gz, 2);
  Serial.println(" grados/s");
}

// ====================================
// DHT22
// ====================================

void mostrarDHT(String texto)
{
  uint8_t d[5];

  if (!decodificarHex(texto, d, 5))
  {
    Serial.println("DHT22: trama incorrecta");
    return;
  }

  if ((uint8_t)(d[0] + d[1] +
                d[2] + d[3]) != d[4])
  {
    Serial.println("DHT22: checksum incorrecto");
    return;
  }

  uint16_t h =
      ((uint16_t)d[0] << 8) | d[1];

  uint16_t t =
      ((uint16_t)(d[2] & 0x7F) << 8)
      | d[3];

  float humedad = h / 10.0;
  float temperatura = t / 10.0;

  if (d[2] & 0x80)
    temperatura = -temperatura;

  Serial.println("\n--- DHT22 ---");

  Serial.print("Temperatura: ");
  Serial.print(temperatura, 1);
  Serial.println(" C");

  Serial.print("Humedad: ");
  Serial.print(humedad, 1);
  Serial.println(" %");
}

// ====================================
// PROCESAR DATOS DEL PIC
// ====================================

void procesarLinea(String s)
{
  s.trim();

  if (s == "INICIO")
  {
    Serial.println(
      "\n================================");
    Serial.println("      TELEMETRIA CUBESAT");
    Serial.println(
      "================================");
  }
  else if (s.startsWith("A:"))
  {
    mostrarADC(s.substring(2));
  }
  else if (s.startsWith("B:"))
  {
    mostrarBMP(s.substring(2));
  }
  else if (s.startsWith("M:"))
  {
    mostrarMPU(s.substring(2));
  }
  else if (s.startsWith("D:"))
  {
    mostrarDHT(s.substring(2));
  }
  else if (s == "BMP:ERROR")
  {
    Serial.println("\nBMP280: SIN RESPUESTA");
  }
  else if (s == "MPU:ERROR")
  {
    Serial.println("\nMPU6050: SIN RESPUESTA");
  }
  else if (s == "DHT:ERROR")
  {
    Serial.println("\nDHT22: ERROR DE LECTURA");
  }
  else if (s == "FIN")
  {
    Serial.println(
      "\n================================");
  }
  else if (s.length() > 0)
  {
    Serial.println(s);
  }
}

// ====================================
// SETUP
// ====================================

void setup()
{
  Serial.begin(115200);

  Serial2.begin(9600, SERIAL_8N1,
                RXD2, TXD2);

  linea.reserve(100);

  delay(1000);

  Serial.println(
    "ESTACION DE PRUEBA CUBESAT");

  Serial.println(
    "Esperando datos del PIC16F887...");
}

// ====================================
// LOOP
// ====================================

void loop()
{
  while (Serial2.available())
  {
    char c = Serial2.read();

    if (c == '\n')
    {
      procesarLinea(linea);
      linea = "";
    }
    else if (c != '\r')
    {
      if (linea.length() < 120)
        linea += c;
      else
        linea = "";
    }
  }
}
||
