/* Prueba independiente US-015, sin STM32 ni SoftwareSerial.
 * NodeMCU 1.0 ESP-12E. D1/GPIO5 -> TRIG; D2/GPIO4 <- ECHO CON DIVISOR.
 * Sensor 5 V y GND comun. NO conectar ECHO de 5 V directamente al ESP.
 * Desconectar PA6/PA10 y UART de la STM32 antes de usar este montaje.
 * USB 115200. No implementa puente UART: volver al sketch puente_uart despues.
 */
#include <Arduino.h>
#include <ESP8266WiFi.h>

static constexpr uint8_t PIN_TRIG = D1;
static constexpr uint8_t PIN_ECHO = D2;
static constexpr uint32_t PERIODO_MS = 3000U;
static constexpr uint32_t LIMITE_US = 250000U;
static uint32_t numero;
static uint32_t proxima;

void setup()
{
    WiFi.persistent(false);
    WiFi.mode(WIFI_OFF);
    digitalWrite(PIN_TRIG, LOW);
    pinMode(PIN_TRIG, OUTPUT);
    pinMode(PIN_ECHO, INPUT);
    Serial.begin(115200);
    Serial.setDebugOutput(false);
    delay(200);
    Serial.println("ESP_US LISTO D1=TRIG D2=ECHO_DIV USB=115200 T=3000ms");
    proxima = millis() + 100U;
}

void loop()
{
    if (static_cast<int32_t>(millis() - proxima) < 0) {
        delay(1);
        return;
    }
    proxima = millis() + PERIODO_MS;
    ++numero;
    const bool antes = digitalRead(PIN_ECHO) == HIGH;
    if (antes) {
        Serial.printf("ESP_US n=%lu ALTO_ANTES no_disparo=1\r\n", (unsigned long)numero);
        return;
    }
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(3);
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(50);
    digitalWrite(PIN_TRIG, LOW);
    const uint32_t inicio = micros();
    const uint32_t pulso = pulseIn(PIN_ECHO, HIGH, LIMITE_US);
    const uint32_t espera = micros() - inicio;
    const bool despues = digitalRead(PIN_ECHO) == HIGH;
    if (pulso == 0U) {
        Serial.printf("ESP_US n=%lu TIMEOUT espera_us=%lu ahora=%u\r\n",
            (unsigned long)numero, (unsigned long)espera, despues ? 1U : 0U);
    } else {
        const uint32_t mm = (pulso * 17U + 50U) / 100U;
        Serial.printf("ESP_US n=%lu us=%lu mm=%lu largo65=%u ahora=%u\r\n",
            (unsigned long)numero, (unsigned long)pulso, (unsigned long)mm,
            pulso >= 65536U ? 1U : 0U, despues ? 1U : 0U);
    }
}
