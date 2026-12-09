
#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 8000000UL

// ==========================================
// CONFIGURACION DEL PIC16F887
// ==========================================

#pragma config FOSC = INTRC_NOCLKOUT
#pragma config WDTE = OFF
#pragma config PWRTE = ON
#pragma config MCLRE = ON
#pragma config CP = OFF
#pragma config CPD = OFF
#pragma config BOREN = OFF
#pragma config IESO = OFF
#pragma config FCMEN = OFF
#pragma config LVP = OFF

#pragma config BOR4V = BOR21V
#pragma config WRT = OFF

// ==========================================
// DEFINICION DE SENSORES Y PINES
// ==========================================

#define BMP_ADDR 0x76
#define MPU_ADDR 0x68

#define DHT_PIN PORTCbits.RC0
#define DHT_DIR TRISCbits.TRISC0

uint8_t estadoLED = 0;
uint8_t estadoBuzzer = 0;

// ==========================================
// CONTROL DE SALIDAS
// LED: RB0 - PIN 33
// BUZZER: RB1 - PIN 34
// ==========================================

void Actualizar_Salidas(void)
{
    PORTB = (estadoLED ? 1 : 0) |
            (estadoBuzzer ? 2 : 0);
}

// ==========================================
// COMUNICACION UART
// TX: RC6 - PIN 25
// RX: RC7 - PIN 26
// VELOCIDAD: 9600 BAUDIOS
// ==========================================

void UART_Init(void)
{
    TRISCbits.TRISC6 = 0;
    TRISCbits.TRISC7 = 1;

    TXSTA = 0x24;
    RCSTA = 0x90;

    BAUDCTL = 0x00;

    SPBRG = 51;
}

// ==========================================
// RECIBIR COMANDOS DE LA ESP32
// ==========================================

void UART_Comandos(void)
{
    char comando;

    // Recuperar UART si existe desbordamiento

    if (RCSTAbits.OERR)
    {
        RCSTAbits.CREN = 0;
        RCSTAbits.CREN = 1;
    }

    while (PIR1bits.RCIF)
    {
        if (RCSTAbits.FERR)
        {
            comando = RCREG;

            continue;
        }

        comando = RCREG;

        // Encender LED

        if (comando == '1')
        {
            estadoLED = 1;

            Actualizar_Salidas();
        }

        // Apagar LED

        else if (comando == '0')
        {
            estadoLED = 0;

            Actualizar_Salidas();
        }
    }
}

// ==========================================
// TRANSMITIR CARACTER UART
// ==========================================

void UART_Char(char dato)
{
    while (!PIR1bits.TXIF)
    {
        UART_Comandos();
    }

    TXREG = dato;
}

// ==========================================
// TRANSMITIR TEXTO UART
// ==========================================

void UART_Text(const char *texto)
{
    while (*texto)
    {
        UART_Char(*texto++);
    }
}

// ==========================================
// TRANSMITIR BYTE HEXADECIMAL
// ==========================================

void UART_Hex(uint8_t dato)
{
    const char hex[] = "0123456789ABCDEF";

    UART_Char(hex[dato >> 4]);

    UART_Char(hex[dato & 0x0F]);
}

// ==========================================
// TRANSMITIR TRAMA DE DATOS
// ==========================================

void UART_Trama(char identificador,
                uint8_t *datos,
                uint8_t cantidad)
{
    uint8_t i;

    UART_Char(identificador);

    UART_Char(':');

    for (i = 0; i < cantidad; i++)
    {
        UART_Hex(datos[i]);
    }

    UART_Text("\r\n");
}

// ==========================================
// ESPERA CON ATENCION DE COMANDOS
// ==========================================

void Espera_Activa(uint16_t tiempo)
{
    while (tiempo--)
    {
        UART_Comandos();

        __delay_ms(1);
    }
}

// ==========================================
// CONVERSOR ANALOGICO DIGITAL
// RA0 - PIN 2
// ==========================================

void ADC_Init(void)
{
    // Habilitar solamente AN0

    ANSEL = 0x01;
    ANSELH = 0x00;

    TRISAbits.TRISA0 = 1;

    // Resultado justificado a la derecha
    // Referencias VDD y VSS

    ADCON1 = 0x80;

    ADCON0 = 0x81;
}

// ==========================================
// LEER ADC
// ==========================================

uint16_t ADC_Read(void)
{
    __delay_us(30);

    ADCON0 |= 0x02;

    while (ADCON0 & 0x02)
    {
    }

    return ((uint16_t)ADRESH << 8) |
           ADRESL;
}

// ==========================================
// ENVIAR MEDICION ADC
// ==========================================

void ADC_Send(void)
{
    uint16_t adc;

    uint8_t datos[2];

    adc = ADC_Read();

    datos[0] = (uint8_t)(adc >> 8);

    datos[1] = (uint8_t)adc;

    UART_Trama('A', datos, 2);
}

// ==========================================
// COMUNICACION I2C
// SCL: RC3 - PIN 18
// SDA: RC4 - PIN 23
// FRECUENCIA: 100 kHz
// ==========================================

void I2C_Init(void)
{
    TRISCbits.TRISC3 = 1;
    TRISCbits.TRISC4 = 1;

    SSPSTAT = 0x80;

    SSPCON = 0x28;

    SSPCON2 = 0x00;

    SSPADD = 19;
}

// ==========================================
// ESPERAR FINAL DE OPERACION I2C
// ==========================================

uint8_t I2C_Wait(void)
{
    uint16_t timeout = 60000;

    while ((SSPCON2 & 0x1F) ||
           (SSPSTAT & 0x04))
    {
        if (--timeout == 0)
        {
            return 0;
        }
    }

    return 1;
}

// ==========================================
// GENERAR CONDICION START
// ==========================================

uint8_t I2C_Start(void)
{
    if (!I2C_Wait())
    {
        return 0;
    }

    SSPCON2bits.SEN = 1;

    return I2C_Wait();
}

// ==========================================
// GENERAR CONDICION STOP
// ==========================================

void I2C_Stop(void)
{
    if (I2C_Wait())
    {
        SSPCON2bits.PEN = 1;

        I2C_Wait();
    }
}

// ==========================================
// ESCRIBIR BYTE I2C
// ==========================================

uint8_t I2C_Write(uint8_t dato)
{
    uint16_t timeout = 60000;

    if (!I2C_Wait())
    {
        return 0;
    }

    SSPCONbits.WCOL = 0;

    PIR1bits.SSPIF = 0;

    SSPBUF = dato;

    if (SSPCONbits.WCOL)
    {
        return 0;
    }

    // Esperar transmision completa

    while (!PIR1bits.SSPIF)
    {
        if (--timeout == 0)
        {
            return 0;
        }
    }

    PIR1bits.SSPIF = 0;

    if (!I2C_Wait())
    {
        return 0;
    }

    // Verificar reconocimiento ACK

    if (SSPCON2bits.ACKSTAT)
    {
        return 0;
    }

    return 1;
}

// ==========================================
// LEER BYTE I2C
// ==========================================

uint8_t I2C_Read(uint8_t *dato,
                 uint8_t ultimo)
{
    uint16_t timeout = 60000;

    if (!I2C_Wait())
    {
        return 0;
    }

    SSPCON2bits.RCEN = 1;

    while (!SSPSTATbits.BF)
    {
        if (--timeout == 0)
        {
            return 0;
        }
    }

    *dato = SSPBUF;

    if (!I2C_Wait())
    {
        return 0;
    }

    // ACK para continuar
    // NACK para el ultimo byte

    SSPCON2bits.ACKDT = ultimo ? 1 : 0;

    SSPCON2bits.ACKEN = 1;

    return I2C_Wait();
}

// ==========================================
// ESCRIBIR REGISTRO DE UN SENSOR
// ==========================================

uint8_t WriteReg(uint8_t direccion,
                 uint8_t registro,
                 uint8_t valor)
{
    uint8_t correcto;

    correcto = (uint8_t)
    (
        I2C_Start() &&
        I2C_Write((uint8_t)(direccion << 1)) &&
        I2C_Write(registro) &&
        I2C_Write(valor)
    );

    I2C_Stop();

    return correcto;
}

// ==========================================
// LEER REGISTROS DE UN SENSOR
// ==========================================

uint8_t ReadRegs(uint8_t direccion,
                 uint8_t registro,
                 uint8_t *datos,
                 uint8_t cantidad)
{
    uint8_t i;

    if (!I2C_Start() ||
        !I2C_Write((uint8_t)(direccion << 1)) ||
        !I2C_Write(registro))
    {
        I2C_Stop();

        return 0;
    }

    // Generar START repetido

    SSPCON2bits.RSEN = 1;

    if (!I2C_Wait() ||
        !I2C_Write(
            (uint8_t)((direccion << 1) | 1)
        ))
    {
        I2C_Stop();

        return 0;
    }

    // Leer todos los registros solicitados

    for (i = 0; i < cantidad; i++)
    {
        if (!I2C_Read(
                &datos[i],
                (uint8_t)(i == cantidad - 1)
            ))
        {
            I2C_Stop();

            return 0;
        }
    }

    I2C_Stop();

    return 1;
}

// ==========================================
// SENSOR BMP280
// PRESION Y ALTITUD
// ==========================================

uint8_t BMP_Init(void)
{
    uint8_t id;

    // Verificar identificacion

    if (!ReadRegs(BMP_ADDR,
                  0xD0, &id, 1))
    {
        return 0;
    }

    if (id != 0x58)
    {
        return 0;
    }

    // Colocar sensor en reposo

    if (!WriteReg(BMP_ADDR,
                  0xF4, 0x00))
    {
        return 0;
    }

    // Configuracion del sensor

    if (!WriteReg(BMP_ADDR,
                  0xF5, 0xA0))
    {
        return 0;
    }

    // Activar modo normal

    if (!WriteReg(BMP_ADDR,
                  0xF4, 0x27))
    {
        return 0;
    }

    return 1;
}

// ==========================================
// LEER Y ENVIAR DATOS BMP280
// ==========================================

uint8_t BMP_Send(void)
{
    uint8_t datos[30];

    // Leer coeficientes de calibracion

    if (!ReadRegs(BMP_ADDR,
                  0x88, datos, 24))
    {
        UART_Text("BMP:ERROR\r\n");

        return 0;
    }

    // Leer presion y temperatura crudas

    if (!ReadRegs(BMP_ADDR,
                  0xF7, datos + 24, 6))
    {
        UART_Text("BMP:ERROR\r\n");

        return 0;
    }

    UART_Trama('B', datos, 30);

    return 1;
}

// ==========================================
// SENSOR MPU6050
// ACELEROMETRO Y GIROSCOPIO
// INICIALIZACION CORREGIDA
// ==========================================

uint8_t MPU_Init(void)
{
    uint8_t id;

    uint8_t registro;

    // Verificar identificacion del sensor

    if (!ReadRegs(MPU_ADDR,
                  0x75, &id, 1))
    {
        return 0;
    }

    if (id != 0x68)
    {
        return 0;
    }

    // Reiniciar completamente el MPU6050

    if (!WriteReg(MPU_ADDR,
                  0x6B, 0x80))
    {
        return 0;
    }

    Espera_Activa(150);

    // Salir del modo reposo
    // Seleccionar reloj del giroscopio

    if (!WriteReg(MPU_ADDR,
                  0x6B, 0x01))
    {
        return 0;
    }

    Espera_Activa(100);

    // Habilitar los seis ejes

    if (!WriteReg(MPU_ADDR,
                  0x6C, 0x00))
    {
        return 0;
    }

    // Configurar filtro digital

    if (!WriteReg(MPU_ADDR,
                  0x1A, 0x03))
    {
        return 0;
    }

    // Configurar frecuencia de muestreo

    if (!WriteReg(MPU_ADDR,
                  0x19, 0x09))
    {
        return 0;
    }

    // Giroscopio: +/-250 grados/s

    if (!WriteReg(MPU_ADDR,
                  0x1B, 0x00))
    {
        return 0;
    }

    // Acelerometro: +/-2g

    if (!WriteReg(MPU_ADDR,
                  0x1C, 0x00))
    {
        return 0;
    }

    // Verificar registro de alimentacion

    if (!ReadRegs(MPU_ADDR,
                  0x6B, &registro, 1))
    {
        return 0;
    }

    if (registro != 0x01)
    {
        return 0;
    }

    // Verificar habilitacion de los ejes

    if (!ReadRegs(MPU_ADDR,
                  0x6C, &registro, 1))
    {
        return 0;
    }

    if (registro != 0x00)
    {
        return 0;
    }

    Espera_Activa(100);

    return 1;
}

// ==========================================
// LEER Y ENVIAR DATOS MPU6050
// ==========================================

uint8_t MPU_Send(void)
{
    uint8_t datos[14];

    uint8_t i;

    uint8_t hayDatos = 0;

    // Leer acelerometro, temperatura
    // interna y giroscopio

    if (!ReadRegs(MPU_ADDR,
                  0x3B, datos, 14))
    {
        UART_Text("MPU:ERROR\r\n");

        return 0;
    }

    // Verificar los registros de aceleracion

    for (i = 0; i < 6; i++)
    {
        if (datos[i] != 0)
        {
            hayDatos = 1;
        }
    }

    // Verificar los registros de giroscopio

    for (i = 8; i < 14; i++)
    {
        if (datos[i] != 0)
        {
            hayDatos = 1;
        }
    }

    // En las pruebas terrestres, los seis
    // ejes simultaneamente en cero indican
    // una posible lectura incorrecta

    if (!hayDatos)
    {
        UART_Text("MPU:ERROR\r\n");

        return 0;
    }

    // Enviar los 14 bytes originales

    UART_Trama('M', datos, 14);

    return 1;
}

// ==========================================
// TIMER1 PARA EL DHT22
// RESOLUCION: 1 MICROSEGUNDO
// ==========================================

void Timer1_Reset(void)
{
    T1CON = 0;

    TMR1H = 0;

    TMR1L = 0;

    PIR1bits.TMR1IF = 0;

    T1CON = 0x11;
}

// ==========================================
// SENSOR DHT22
// TEMPERATURA Y HUMEDAD
// RC0 - PIN 15
// ==========================================

uint8_t DHT_Read(uint8_t *datos)
{
    uint8_t i;

    uint8_t j;

    uint8_t ancho;

    T1CON = 0;

    // Limpiar arreglo de datos

    for (i = 0; i < 5; i++)
    {
        datos[i] = 0;
    }

    // Liberar linea de comunicacion

    DHT_DIR = 1;

    __delay_ms(20);

    if (!DHT_PIN)
    {
        return 1;
    }

    // Generar pulso inicial

    DHT_PIN = 0;

    DHT_DIR = 0;

    __delay_ms(5);

    if (DHT_PIN)
    {
        DHT_DIR = 1;

        return 2;
    }

    // Cambiar pin a entrada

    DHT_DIR = 1;

    Timer1_Reset();

    while (!DHT_PIN)
    {
        if (TMR1H)
        {
            return 3;
        }
    }

    // Esperar respuesta del sensor

    Timer1_Reset();

    while (DHT_PIN)
    {
        if (TMR1H)
        {
            return 4;
        }
    }

    Timer1_Reset();

    while (!DHT_PIN)
    {
        if (TMR1H)
        {
            return 5;
        }
    }

    Timer1_Reset();

    while (DHT_PIN)
    {
        if (TMR1H)
        {
            return 6;
        }
    }

    // Recibir los 40 bits del DHT22

    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 8; j++)
        {
            Timer1_Reset();

            // Esperar inicio del bit

            while (!DHT_PIN)
            {
                if (TMR1H)
                {
                    return 7;
                }
            }

            Timer1_Reset();

            // Medir duracion del pulso alto

            while (DHT_PIN)
            {
                if (TMR1H)
                {
                    return 8;
                }
            }

            ancho = TMR1L;

            datos[i] <<= 1;

            if (ancho > 40)
            {
                datos[i] |= 1;
            }
        }
    }

    T1CON = 0;

    // Verificar suma de comprobacion

    if ((uint8_t)(datos[0] +
                  datos[1] +
                  datos[2] +
                  datos[3]) != datos[4])
    {
        return 9;
    }

    return 0;
}

// ==========================================
// ENVIAR DATOS DHT22
// ==========================================

void DHT_Send(void)
{
    uint8_t datos[5];

    uint8_t error;

    error = DHT_Read(datos);

    DHT_DIR = 1;

    T1CON = 0;

    if (error == 0)
    {
        UART_Trama('D', datos, 5);
    }
    else
    {
        UART_Text("DHT:ERROR\r\n");
    }
}

// ==========================================
// BALIZA ACUSTICA DE ENCENDIDO
// RB1 - PIN 34
// ==========================================

void Baliza_Encendido(void)
{
    // Encender buzzer

    estadoBuzzer = 1;

    Actualizar_Salidas();

    // Mantener durante dos segundos

    Espera_Activa(2000);

    // Apagar buzzer

    estadoBuzzer = 0;

    Actualizar_Salidas();
}

// ==========================================
// CONFIGURACION GENERAL DEL SISTEMA
// ==========================================

void Sistema_Init(void)
{
    // Oscilador interno de 8 MHz

    OSCCON = 0x71;

    // Desactivar interrupciones

    INTCON = 0;

    // Configurar entradas analogicas

    ANSEL = 0x01;

    ANSELH = 0x00;

    // Desactivar comparadores

    CM1CON0 = 0;

    CM2CON0 = 0;

    // Desactivar Timer1

    T1CON = 0;

    // Configurar salidas

    PORTB = 0;

    TRISBbits.TRISB0 = 0;

    TRISBbits.TRISB1 = 0;

    estadoLED = 0;

    estadoBuzzer = 0;

    Actualizar_Salidas();

    // Configurar entrada DHT22

    DHT_DIR = 1;

    // Inicializar perifericos

    UART_Init();

    ADC_Init();

    I2C_Init();
}

// ==========================================
// PROGRAMA PRINCIPAL
// ==========================================

void main(void)
{
    uint8_t bmp_ok;

    uint8_t mpu_ok;

    uint8_t ciclo = 0;

    uint8_t estado[1];

    // Configuracion inicial

    Sistema_Init();

    // Activar baliza acustica

    Baliza_Encendido();

    // Esperar estabilizacion de sensores

    Espera_Activa(600);

    // Inicializar BMP280

    bmp_ok = BMP_Init();

    // Inicializar MPU6050

    mpu_ok = MPU_Init();

    Espera_Activa(100);

    // Indicar inicio del sistema

    UART_Text("BOOT\r\n");

    // ======================================
    // CICLO PRINCIPAL
    // ======================================

    while (1)
    {
        // Recibir comandos de la ESP32

        UART_Comandos();

        // Inicio de paquete

        UART_Text("INICIO\r\n");

        // ==================================
        // MEDICION ADC
        // ==================================

        ADC_Send();

        // ==================================
        // MEDICION BMP280
        // ==================================

        if (!bmp_ok)
        {
            bmp_ok = BMP_Init();
        }

        if (bmp_ok)
        {
            bmp_ok = BMP_Send();
        }
        else
        {
            UART_Text("BMP:ERROR\r\n");
        }

        // ==================================
        // MEDICION MPU6050
        // ==================================

        if (!mpu_ok)
        {
            mpu_ok = MPU_Init();
        }

        if (mpu_ok)
        {
            mpu_ok = MPU_Send();
        }
        else
        {
            UART_Text("MPU:ERROR\r\n");
        }

        // ==================================
        // MEDICION DHT22 CADA 20 CICLOS
        // ==================================

        if (ciclo == 0)
        {
            DHT_Send();
        }

        // ==================================
        // ESTADO DEL LED
        // ==================================

        UART_Comandos();

        estado[0] = estadoLED;

        UART_Trama('S', estado, 1);

        // ==================================
        // FINAL DEL PAQUETE
        // ==================================

        UART_Text("FIN\r\n");

        // Actualizar contador DHT22

        ciclo++;

        if (ciclo >= 20)
        {
            ciclo = 0;
        }

        // Espera entre mediciones

        Espera_Activa(100);
    }
}
