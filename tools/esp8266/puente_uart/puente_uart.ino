/* Puente de prueba PC <-> NodeMCU ESP8266 <-> USART2 de STM32.
 * D5/GPIO14 RX <- PA2 TX; D6/GPIO12 TX -> PA3 RX; GND comun.
 * Monitor USB: 115200 baudios. Enlace STM32: 9600, 8N1.
 * Reenvia bytes, incluidos CR/LF: el protocolo lo interpreta la STM32.
 */
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>

static constexpr uint32_t BAUD_PC = 115200;
static constexpr uint32_t BAUD_STM = 9600;
static constexpr int PIN_RX_STM = D5; // GPIO14, recibe desde PA2.
static constexpr int PIN_TX_STM = D6; // GPIO12, transmite hacia PA3.

static EspSoftwareSerial::UART enlace_stm;

void setup()
{
    // No necesitamos radio para este puente. No guardar ajustes en flash.
    WiFi.persistent(false);
    WiFi.mode(WIFI_OFF);

    Serial.setRxBufferSize(512);
    Serial.begin(BAUD_PC, SERIAL_8N1);
    Serial.setDebugOutput(false);

    // Buffer de 256 bytes y de 512 transiciones de RX; lectura frecuente.
    enlace_stm.begin(BAUD_STM, SWSERIAL_8N1, PIN_RX_STM, PIN_TX_STM,
                     false, 256, 512);
    delay(200);
    Serial.println();
    if (!enlace_stm) {
        Serial.println(F("[ESP] ERROR: no se pudo iniciar SoftwareSerial."));
        while (true) {
            delay(1000);
        }
    }
    Serial.println(F("[ESP] LISTO: USB 115200; STM32 9600 8N1; RX D5; TX D6."));
    Serial.println(F("[ESP] Enviar PING con Nueva linea. Esperar PONG de STM32."));
}

void loop()
{
    // Alternar ambos sentidos. No vaciar una rafaga USB completa antes de RX:
    // USB es mas rapido y escribir por SoftwareSerial consume tiempo de CPU.
    // El monitor debe enviar una linea por vez, esperando su respuesta.
    if (enlace_stm.available() > 0 && Serial.availableForWrite() > 0) {
        const int b = enlace_stm.read();
        if (b >= 0) {
            Serial.write(static_cast<uint8_t>(b));
        }
    }

    if (Serial.available() > 0) {
        const int b = Serial.read();
        if (b >= 0) {
            enlace_stm.write(static_cast<uint8_t>(b));
        }
    }

    if (enlace_stm.overflow()) {
        Serial.println(F("\r\n[ESP] ERROR: perdida en RX del puente; repetir prueba."));
    }

    // Permitir atender el sistema del ESP8266, sin una demora fija por byte.
    yield();
}
