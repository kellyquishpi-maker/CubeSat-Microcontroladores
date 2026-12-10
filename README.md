# Proyecto CubeSat – Microcontroladores

## Universidad del Cauca



## Descripción

Diseño e implementación de un prototipo CubeSat para la adquisición de variables físicas y ambientales, transmisión inalámbrica de telemetría y visualización de mediciones mediante una estación terrena.

## Arquitectura del sistema

- PIC16F887: adquisición de sensores y control.
- ESP32 TX: procesamiento matemático y transmisión de telemetría.
- ESP32 RX: recepción de datos, visualización LCD y envío de comandos.

## Componentes utilizados

- Microcontrolador PIC16F887.
- Dos módulos ESP32.
- Sensor DHT22.
- Sensor BMP280.
- Sensor MPU6050.
- Pantalla LCD 16×2.
- Interruptores DIP.
- Buzzer.
- LED.
- Divisor resistivo.

## Protocolos de comunicación

- I2C: comunicación con BMP280 y MPU6050.
- UART: comunicación entre PIC16F887 y ESP32.
- ESP-NOW: comunicación inalámbrica bidireccional entre las ESP32.

## Entornos de programación

- MPLAB X IDE 6.20.
- Compilador XC8 4.00.
- Arduino IDE para la comunicación mediante ESP32.

## Resultados experimentales

| Variable | Medición |
|---|---:|
| Temperatura | 25.2 °C |
| Humedad | 68.2 % |
| Presión | 82401 Pa |
| Altitud estimada | 1710.1 m |
| Voltaje estimado | 3.34 V |
| Aceleración X | 10.342 m/s² |
| Aceleración Y | -0.105 m/s² |
| Aceleración Z | -1.109 m/s² |
| Giroscopio X | -4.6 °/s |
| Giroscopio Y | 2.9 °/s |
| Giroscopio Z | 0.0 °/s |

La frecuencia nominal de transmisión de telemetría es de 4 Hz.

## Estación terrena

| Interruptor | Función |
|---|---|
| DIP 1 | Temperatura y humedad |
| DIP 2 | Presión y altitud |
| DIP 3 | Acelerómetro y giroscopio |
| DIP 4 | Voltaje estimado |
| DIP 5 | Control remoto del LED |

## Limitaciones

El magnetómetro no se encuentra disponible. Se utiliza un LED para demostrar el control remoto, sin representar mediciones reales de campo magnético.

La medición de voltaje corresponde a una estimación nominal. El mecanismo independiente de despliegue y la calibración de los sensores permanecen como trabajo futuro.

## Conclusión

Se logró implementar un prototipo funcional con adquisición de datos, procesamiento distribuido, comunicación inalámbrica bidireccional y visualización de telemetría en una estación terrena.

Universidad del Cauca — Popayán, Colombia, 2026.
