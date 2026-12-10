
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_arduino_version.h>
#include <LiquidCrystal.h>
#include <math.h>

// ==========================================
// CUBESAT - ESTACION TERRENA
// UNIVERSIDAD DEL CAUCA
// MICROCONTROLADORES
// ==========================================

// ==========================================
// CONFIGURACION LCD 16X2
// RS, EN, D4, D5, D6, D7
// ==========================================

LiquidCrystal lcd(21, 22, 18, 19, 23, 32);

// ==========================================
// CONFIGURACION INTERRUPTORES DIP
// ==========================================

const int dipPins[5] =
{
    13, 14, 25, 26, 27
};

// ==========================================
// DIRECCION MAC DEL CUBESAT
// ESP32 TRANSMISORA
// ==========================================

uint8_t macCubeSat[] =
{
    0x00, 0x70, 0x07,
    0xA2, 0xA7, 0x20
};

// Canal de comunicacion ESP-NOW

#define CANAL_WIFI 1

// ==========================================
// ESTRUCTURA DE COMANDOS
// ESTACION TERRENA -> CUBESAT
// ==========================================

struct Comandos
{
    uint8_t dip[5];
};

// ==========================================
// ESTRUCTURA DE TELEMETRIA
// CUBESAT -> ESTACION TERRENA
// DEBE SER IDENTICA AL TRANSMISOR
// ==========================================

struct Telemetria
{
    uint32_t seq;

    float temp;
    float hum;

    float presion;
    float altitud;

    float voltaje;

    float ax;
    float ay;
    float az;

    float gx;
    float gy;
    float gz;

    uint32_t edadPIC;
    uint32_t edadDHT;

    uint8_t led;
};

// Verificar compatibilidad con ESP32 TX

static_assert(
    sizeof(Telemetria) == 60,
    "Error en estructura Telemetria"
);

static_assert(
    sizeof(Comandos) == 5,
    "Error en estructura Comandos"
);

// ==========================================
// VARIABLES GENERALES
// ==========================================

Comandos comandos = {};

Telemetria datosRecibidos = {};

Telemetria telemetria = {};

portMUX_TYPE mux =
    portMUX_INITIALIZER_UNLOCKED;

bool nuevosDatos = false;

bool hayDatos = false;

bool mostrarGiro = false;

uint32_t paquetesRecibidos = 0;

uint32_t paquetesAnteriores = 0;

uint32_t ultimoEnvio = 0;

uint32_t ultimaRecepcion = 0;

uint32_t ultimaPantalla = 0;

uint32_t ultimaFrecuencia = 0;

uint32_t ultimoSerial = 0;

float frecuenciaRX = 0.0;

int pantallaActual = -1;

// ==========================================
// RECEPCION ESP-NOW
// COMPATIBLE CON ARDUINO ESP32 2.X Y 3.X
// ==========================================

#if ESP_ARDUINO_VERSION_MAJOR >= 3

void recibirDatos(
    const esp_now_recv_info_t *info,
    const uint8_t *datos,
    int longitud
)
{
    const uint8_t *mac = info->src_addr;

#else

void recibirDatos(
    const uint8_t *mac,
    const uint8_t *datos,
    int longitud
)
{

#endif

    // Verificar longitud del paquete

    if (longitud != sizeof(Telemetria))
    {
        return;
    }

    // Verificar direccion MAC del CubeSat

    if (memcmp(mac, macCubeSat, 6) != 0)
    {
        return;
    }

    // Proteger acceso a variables compartidas

    portENTER_CRITICAL(&mux);

    memcpy(
        &datosRecibidos,
        datos,
        sizeof(Telemetria)
    );

    paquetesRecibidos++;

    nuevosDatos = true;

    portEXIT_CRITICAL(&mux);
}

// ==========================================
// ACTUALIZAR TELEMETRIA
// ==========================================

void actualizarTelemetria()
{
    bool recibido = false;

    portENTER_CRITICAL(&mux);

    if (nuevosDatos)
    {
        telemetria = datosRecibidos;

        nuevosDatos = false;

        recibido = true;
    }

    portEXIT_CRITICAL(&mux);

    if (recibido)
    {
        hayDatos = true;

        ultimaRecepcion = millis();
    }
}

// ==========================================
// COMPROBAR ENLACE CON CUBESAT
// ==========================================

bool enlaceActivo()
{
    if (!hayDatos)
    {
        return false;
    }

    if (millis() - ultimaRecepcion > 3000)
    {
        return false;
    }

    return true;
}

// ==========================================
// LEER INTERRUPTORES DIP
// ON = LOW
// OFF = HIGH
// ==========================================

void leerDIP()
{
    for (int i = 0; i < 5; i++)
    {
        if (digitalRead(dipPins[i]) == LOW)
        {
            comandos.dip[i] = 1;
        }
        else
        {
            comandos.dip[i] = 0;
        }
    }
}

// ==========================================
// ENVIAR COMANDOS AL CUBESAT
// INTERVALO: 250 ms
// FRECUENCIA: 4 Hz
// ==========================================

void enviarComandos()
{
    uint32_t ahora = millis();

    if (ahora - ultimoEnvio < 250)
    {
        return;
    }

    ultimoEnvio = ahora;

    esp_err_t resultado;

    resultado = esp_now_send(
        macCubeSat,
        (uint8_t *)&comandos,
        sizeof(Comandos)
    );

    if (resultado != ESP_OK)
    {
        Serial.print("Error enviando comandos: ");

        Serial.println(resultado);
    }
}

// ==========================================
// CALCULAR FRECUENCIA REAL DE RECEPCION
// ==========================================

void medirFrecuencia()
{
    uint32_t ahora = millis();

    uint32_t tiempo;

    uint32_t total;

    uint32_t diferencia;

    tiempo = ahora - ultimaFrecuencia;

    // Medir durante cinco segundos

    if (tiempo < 5000)
    {
        return;
    }

    portENTER_CRITICAL(&mux);

    total = paquetesRecibidos;

    portEXIT_CRITICAL(&mux);

    diferencia = total - paquetesAnteriores;

    frecuenciaRX =
        diferencia * 1000.0f / tiempo;

    paquetesAnteriores = total;

    ultimaFrecuencia = ahora;
}

// ==========================================
// MOSTRAR VALORES EN MONITOR SERIAL
// ==========================================

void imprimirValor(
    const char *nombre,
    float valor,
    int decimales,
    const char *unidad
)
{
    Serial.print(nombre);

    if (isfinite(valor))
    {
        Serial.print(valor, decimales);

        Serial.print(" ");

        Serial.println(unidad);
    }
    else
    {
        Serial.println("NO DISPONIBLE");
    }
}

// ==========================================
// MOSTRAR TELEMETRIA COMPLETA
// ==========================================

void mostrarSerial()
{
    uint32_t ahora = millis();

    if (ahora - ultimoSerial < 1000)
    {
        return;
    }

    ultimoSerial = ahora;

    Serial.println();

    Serial.println("==========================");

    Serial.println("ESTACION TERRENA CUBESAT");

    Serial.println("==========================");

    if (!enlaceActivo())
    {
        Serial.println("SIN COMUNICACION");

        Serial.println("Esperando telemetria...");

        return;
    }

    Serial.println("ENLACE ACTIVO");

    Serial.print("PAQUETE: ");

    Serial.println(telemetria.seq);

    // ======================================
    // TEMPERATURA Y HUMEDAD
    // ======================================

    imprimirValor(
        "Temperatura: ",
        telemetria.temp,
        1,
        "C"
    );

    imprimirValor(
        "Humedad: ",
        telemetria.hum,
        1,
        "%"
    );

    // ======================================
    // PRESION Y ALTITUD
    // ======================================

    imprimirValor(
        "Presion: ",
        telemetria.presion,
        0,
        "Pa"
    );

    imprimirValor(
        "Altitud estimada: ",
        telemetria.altitud,
        1,
        "m"
    );

    // ======================================
    // VOLTAJE
    // ======================================

    imprimirValor(
        "Voltaje estimado: ",
        telemetria.voltaje,
        2,
        "V"
    );

    // ======================================
    // ACELEROMETRO
    // ======================================

    Serial.println();

    Serial.println("--- ACELEROMETRO ---");

    imprimirValor(
        "AX: ",
        telemetria.ax,
        3,
        "m/s2"
    );

    imprimirValor(
        "AY: ",
        telemetria.ay,
        3,
        "m/s2"
    );

    imprimirValor(
        "AZ: ",
        telemetria.az,
        3,
        "m/s2"
    );

    // ======================================
    // GIROSCOPIO
    // ======================================

    Serial.println();

    Serial.println("--- GIROSCOPIO ---");

    imprimirValor(
        "GX: ",
        telemetria.gx,
        1,
        "grados/s"
    );

    imprimirValor(
        "GY: ",
        telemetria.gy,
        1,
        "grados/s"
    );

    imprimirValor(
        "GZ: ",
        telemetria.gz,
        1,
        "grados/s"
    );

    // ======================================
    // MAGNETOMETRO Y LED
    // ======================================

    Serial.println();

    Serial.println("Magnetometro: NO DISPONIBLE");

    Serial.print("LED: ");

    if (telemetria.led == 255)
    {
        Serial.println("DESCONOCIDO");
    }
    else if (telemetria.led == 1)
    {
        Serial.println("ENCENDIDO");
    }
    else
    {
        Serial.println("APAGADO");
    }

    // ======================================
    // ANTIGUEDAD DE LOS DATOS
    // ======================================

    Serial.print("Edad datos PIC: ");

    Serial.print(telemetria.edadPIC);

    Serial.println(" ms");

    Serial.print("Edad datos DHT22: ");

    Serial.print(telemetria.edadDHT);

    Serial.println(" ms");

    // ======================================
    // ESTADO DE INTERRUPTORES
    // ======================================

    Serial.print("DIP: ");

    for (int i = 0; i < 5; i++)
    {
        Serial.print(comandos.dip[i]);

        Serial.print(" ");
    }

    Serial.println();

    // ======================================
    // FRECUENCIA DE RECEPCION
    // ======================================

    Serial.print("Frecuencia RX: ");

    Serial.print(frecuenciaRX, 2);

    Serial.println(" Hz");

    Serial.println("==========================");
}

// ==========================================
// MOSTRAR VALOR EN LCD
// ==========================================

void imprimirLCD(
    float valor,
    int decimales
)
{
    if (isfinite(valor))
    {
        lcd.print(valor, decimales);
    }
    else
    {
        lcd.print("ERR");
    }
}

// ==========================================
// DIP 1: TEMPERATURA Y HUMEDAD
// ==========================================

void pantallaDHT()
{
    lcd.setCursor(0, 0);

    lcd.print("TEMP:");

    imprimirLCD(telemetria.temp, 1);

    lcd.print(" C");

    lcd.setCursor(0, 1);

    lcd.print("HUM: ");

    imprimirLCD(telemetria.hum, 1);

    lcd.print(" %");
}

// ==========================================
// DIP 2: PRESION Y ALTITUD
// ==========================================

void pantallaBMP()
{
    lcd.setCursor(0, 0);

    lcd.print("P:");

    imprimirLCD(telemetria.presion, 0);

    lcd.print(" Pa");

    lcd.setCursor(0, 1);

    lcd.print("ALT:");

    imprimirLCD(telemetria.altitud, 1);

    lcd.print(" m");
}

// ==========================================
// DIP 3: ACELEROMETRO Y GIROSCOPIO
// ==========================================

void pantallaMPU()
{
    if (!mostrarGiro)
    {
        // Mostrar acelerometro

        lcd.setCursor(0, 0);

        lcd.print("AX:");

        imprimirLCD(telemetria.ax, 3);

        lcd.print(" m/s2");

        lcd.setCursor(0, 1);

        lcd.print("Y:");

        imprimirLCD(telemetria.ay, 2);

        lcd.print(" Z:");

        imprimirLCD(telemetria.az, 2);
    }
    else
    {
        // Mostrar giroscopio

        lcd.setCursor(0, 0);

        lcd.print("GX:");

        imprimirLCD(telemetria.gx, 1);

        lcd.print(" d/s");

        lcd.setCursor(0, 1);

        lcd.print("Y:");

        imprimirLCD(telemetria.gy, 1);

        lcd.print(" Z:");

        imprimirLCD(telemetria.gz, 1);
    }

    // Alternar entre acelerometro y giro

    mostrarGiro = !mostrarGiro;
}

// ==========================================
// DIP 4: VOLTAJE ESTIMADO
// ==========================================

void pantallaVoltaje()
{
    lcd.setCursor(0, 0);

    lcd.print("VOLTAJE EST.");

    lcd.setCursor(0, 1);

    imprimirLCD(telemetria.voltaje, 2);

    lcd.print(" V");
}

// ==========================================
// DIP 5: LED REPRESENTATIVO
// MAGNETOMETRO NO DISPONIBLE
// ==========================================

void pantallaMagnetometro()
{
    lcd.setCursor(0, 0);

    lcd.print("MAG NO DISP.");

    lcd.setCursor(0, 1);

    if (telemetria.led == 255)
    {
        lcd.print("LED SIN DATOS");
    }
    else if (telemetria.led != comandos.dip[4])
    {
        lcd.print("ESPERANDO PIC");
    }
    else if (telemetria.led == 1)
    {
        lcd.print("LED: ENCENDIDO");
    }
    else
    {
        lcd.print("LED: APAGADO");
    }
}

// ==========================================
// PANTALLA GENERAL
// TODOS LOS DIP APAGADOS
// ==========================================

void pantallaEstado()
{
    lcd.setCursor(0, 0);

    lcd.print("CUBESAT EN LINEA");

    lcd.setCursor(0, 1);

    lcd.print("RX: ");

    lcd.print(frecuenciaRX, 2);

    lcd.print(" Hz");
}

// ==========================================
// ACTUALIZAR PANTALLA LCD
// CADA DOS SEGUNDOS
// ==========================================

void actualizarPantalla()
{
    uint32_t ahora = millis();

    if (ahora - ultimaPantalla < 2000)
    {
        return;
    }

    ultimaPantalla = ahora;

    lcd.clear();

    // Verificar comunicacion ESP-NOW

    if (!enlaceActivo())
    {
        lcd.setCursor(0, 0);

        lcd.print("SIN TELEMETRIA");

        lcd.setCursor(0, 1);

        lcd.print("Buscando enlace");

        return;
    }

    // Verificar comunicacion con PIC

    if (telemetria.edadPIC > 1000)
    {
        lcd.setCursor(0, 0);

        lcd.print("CUBESAT EN LINEA");

        lcd.setCursor(0, 1);

        lcd.print("PIC SIN DATOS");

        return;
    }

    // Buscar siguiente DIP activo

    bool activo = false;

    for (int i = 0; i < 5; i++)
    {
        pantallaActual++;

        if (pantallaActual >= 5)
        {
            pantallaActual = 0;
        }

        if (comandos.dip[pantallaActual] == 1)
        {
            activo = true;

            break;
        }
    }

    // Todos los interruptores apagados

    if (!activo)
    {
        pantallaEstado();

        return;
    }

    // Mostrar pantalla correspondiente

    switch (pantallaActual)
    {
        case 0:

            pantallaDHT();

            break;

        case 1:

            pantallaBMP();

            break;

        case 2:

            pantallaMPU();

            break;

        case 3:

            pantallaVoltaje();

            break;

        case 4:

            pantallaMagnetometro();

            break;
    }
}

// ==========================================
// CONFIGURACION ESP-NOW
// ==========================================

void configurarESPNOW()
{
    // Configurar ESP32 como estacion WiFi

    WiFi.mode(WIFI_STA);

    WiFi.disconnect();

    delay(100);

    // Mostrar MAC de estacion terrena

    Serial.print("MAC ESTACION TERRENA: ");

    Serial.println(WiFi.macAddress());

    // Configurar canal de comunicacion

    esp_err_t resultadoCanal;

    resultadoCanal = esp_wifi_set_channel(
        CANAL_WIFI,
        WIFI_SECOND_CHAN_NONE
    );

    if (resultadoCanal != ESP_OK)
    {
        Serial.println("ERROR CANAL WIFI");

        lcd.clear();

        lcd.print("ERROR CANAL");

        while (true)
        {
            delay(1000);
        }
    }

    // Inicializar protocolo ESP-NOW

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ERROR ESP-NOW");

        lcd.clear();

        lcd.print("ERROR ESP-NOW");

        while (true)
        {
            delay(1000);
        }
    }

    // Registrar ESP32 del CubeSat

    esp_now_peer_info_t peer = {};

    memcpy(
        peer.peer_addr,
        macCubeSat,
        6
    );

    peer.channel = CANAL_WIFI;

    peer.ifidx = WIFI_IF_STA;

    peer.encrypt = false;

    if (esp_now_add_peer(&peer) != ESP_OK)
    {
        Serial.println("ERROR REGISTRO CUBESAT");

        lcd.clear();

        lcd.print("ERROR CUBESAT");

        while (true)
        {
            delay(1000);
        }
    }

    // Registrar funcion de recepcion

    if (esp_now_register_recv_cb(
            recibirDatos
        ) != ESP_OK)
    {
        Serial.println("ERROR RECEPCION");

        lcd.clear();

        lcd.print("ERROR CALLBACK");

        while (true)
        {
            delay(1000);
        }
    }

    Serial.println("ESP-NOW INICIALIZADO");

    Serial.println("CANAL WIFI: 1");

    Serial.print("Tamano telemetria: ");

    Serial.println(sizeof(Telemetria));

    Serial.println("ESPERANDO CUBESAT...");
}

// ==========================================
// CONFIGURACION INICIAL
// ==========================================

void setup()
{
    // Iniciar monitor serial

    Serial.begin(115200);

    // Configurar interruptores DIP

    for (int i = 0; i < 5; i++)
    {
        pinMode(
            dipPins[i],
            INPUT_PULLUP
        );
    }

    // Inicializar LCD

    lcd.begin(16, 2);

    lcd.clear();

    lcd.setCursor(0, 0);

    lcd.print("ESTACION TERRENA");

    lcd.setCursor(0, 1);

    lcd.print("INICIANDO...");

    // Inicializar ESP-NOW

    configurarESPNOW();

    // Inicializar tiempos

    ultimaFrecuencia = millis();

    ultimoEnvio = millis();

    ultimaPantalla = millis();

    ultimoSerial = millis();

    Serial.println();

    Serial.println("==========================");

    Serial.println("CUBESAT RX FINAL");

    Serial.println("UNIVERSIDAD DEL CAUCA");

    Serial.println("MICROCONTROLADORES");

    Serial.println("==========================");
}

// ==========================================
// PROGRAMA PRINCIPAL
// ==========================================

void loop()
{
    // Leer interruptores DIP

    leerDIP();

    // Enviar comandos cada 250 ms

    enviarComandos();

    // Actualizar datos recibidos

    actualizarTelemetria();

    // Calcular frecuencia de recepcion

    medirFrecuencia();

    // Mostrar datos en LCD

    actualizarPantalla();

    // Mostrar datos en monitor serial

    mostrarSerial();

    delay(5);
}
