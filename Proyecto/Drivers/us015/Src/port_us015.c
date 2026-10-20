/* Adaptacion STM32: conoce PA10, TIM1 y TIM3; la API publica no expone HAL.
 * Captura: inactivo -> subida CH3 -> bajada CH3 -> cierre y aviso al driver.
 * TIM1 captura instantes por hardware; la ISR cambia polaridad y valida.
 * No espera ECHO ni decide frecuencias del LED. */
#include "port_us015.h"
#include "stm32f1xx_hal.h"

/* Mapeo privado de este port STM32. No depende de main.h. */
#define PORT_US015_ECHO_GPIO GPIOA
#define PORT_US015_ECHO_PIN  GPIO_PIN_10

/* Handles generados usados exclusivamente por este port. */
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim3;
static bool s_listo;
static volatile bool s_armado;
static volatile bool s_subida;
static uint16_t s_inicio;
volatile port_us015_diag_t port_us015_diag;

/* Foto fisica del nivel, distinta de haber registrado una captura. Antes
 * del disparo detecta ECHO sostenido; en ISR ayuda a rechazar subida tardia. */
bool port_us015_echo_alto(void)
{
    return HAL_GPIO_ReadPin(PORT_US015_ECHO_GPIO, PORT_US015_ECHO_PIN) == GPIO_PIN_SET;
}

/* Core ya creo los handles. Ajusta ambos contadores a1MHz segun su reloj
 * real; si APB tiene prescaler, el reloj del timer se duplica. Configura
 * una vez captura CH3 y pulso OPM. Las llamadas a iniciar solo rearman.
 * Una IRQ de prioridad5 puede usar FromISR con el limite del proyecto. */
bool port_us015_init(void)
{
    s_listo = false;
    port_us015_diag.inicializado = false;
    port_us015_diag.razon = PORT_DIAG_ERROR_INIT;
    RCC_ClkInitTypeDef reloj;
    uint32_t latencia;
    HAL_RCC_GetClockConfig(&reloj, &latencia);
    uint32_t clk1 = HAL_RCC_GetPCLK2Freq();
    uint32_t clk3 = HAL_RCC_GetPCLK1Freq();
    if (reloj.APB2CLKDivider != RCC_HCLK_DIV1) clk1 *= 2U;
    if (reloj.APB1CLKDivider != RCC_HCLK_DIV1) clk3 *= 2U;
    if (clk1 % 1000000U != 0U || clk3 % 1000000U != 0U ||
        clk1 / 1000000U == 0U || clk3 / 1000000U == 0U) return false;

    port_us015_cancelar();
    __HAL_TIM_SET_PRESCALER(&htim1, clk1 / 1000000U - 1U);
    __HAL_TIM_SET_AUTORELOAD(&htim1, 65535U);
    TIM_IC_InitTypeDef ic = {0};
    ic.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
    ic.ICSelection = TIM_ICSELECTION_DIRECTTI;
    ic.ICPrescaler = TIM_ICPSC_DIV1;
    ic.ICFilter = 4U; /* 6 muestras a fDTS/2: aprox. 1,5 us a 8 MHz. */
    if (HAL_TIM_IC_ConfigChannel(&htim1, &ic, TIM_CHANNEL_3) != HAL_OK) return false;
    /* Esta placa dio CCR3==CCR4 en captura dual. Usar solo CH3/TI3:
     * primero subida, despues bajada. PA10 y la API no cambian. */
    CLEAR_BIT(htim1.Instance->CCER, TIM_CCER_CC4E);
    CLEAR_BIT(htim1.Instance->DIER, TIM_DIER_CC4IE);
    CLEAR_BIT(htim1.Instance->CCMR2, TIM_CCMR2_CC4S);
    htim1.Instance->EGR = TIM_EGR_UG;
    htim1.Instance->SR = 0U;

    /* PWM2 en un pulso: 2 us bajo + 50 us alto; vuelve a bajo al update. */
    __HAL_TIM_SET_PRESCALER(&htim3, clk3 / 1000000U - 1U);
    __HAL_TIM_SET_AUTORELOAD(&htim3, 51U);
    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode = TIM_OCMODE_PWM2;
    oc.Pulse = 2U;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_1) != HAL_OK) return false;
    SET_BIT(htim3.Instance->CR1, TIM_CR1_OPM);
    htim3.Instance->EGR = TIM_EGR_UG;
    htim3.Instance->SR = 0U;
    SET_BIT(htim3.Instance->CCER, TIM_CCER_CC1E);

    /* 5 es apta para APIs FromISR con los 3 bits NVIC medidos en esta placa. */
    HAL_NVIC_SetPriority(TIM1_CC_IRQn, 5U, 0U);
    HAL_NVIC_SetPriority(TIM1_UP_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(TIM1_CC_IRQn);
    HAL_NVIC_EnableIRQ(TIM1_UP_IRQn);
    s_listo = true;
    port_us015_diag.inicializado = true;
    port_us015_diag.razon = PORT_DIAG_LISTO;
    return true;
}

/* Desde el driver, con mutex y seccion critica tomados. Limpia el intento,
 * rechaza ECHO alto y arma TIM1 antes de lanzar TIM3 para no perder subida.
 * No cambia PA10 entre GPIO/AF, no resetea RCC y no espera a que llegue eco.
 * El resultado distingue rechazo por nivel alto de falta de inicializacion. */
port_inicio_t port_us015_iniciar(void)
{
    /* Limpiar el intento incluso si ECHO alto impide emitir TRIG. */
    s_subida = false;
    s_inicio = 0U;
    port_us015_diag.flags = 0U;
    port_us015_diag.inicio_us = 0U;
    port_us015_diag.fin_us = 0U;
    port_us015_diag.pulso_us = 0U;
    port_us015_diag.echo_en_irq = 0U;
    if (!s_listo) {
        port_us015_diag.razon = PORT_DIAG_ERROR_INIT;
        return PORT_INICIO_NO_LISTO;
    }
    if (port_us015_echo_alto()) {
        port_us015_diag.razon = PORT_DIAG_ECHO_ALTO;
        port_us015_diag.rechazos_echo_alto++;
        return PORT_INICIO_ECHO_ALTO;
    }
    port_us015_diag.razon = PORT_DIAG_ESPERA_SUBIDA;
    __HAL_TIM_SET_COUNTER(&htim1, 0U);
    htim1.Instance->SR = 0U;
    HAL_NVIC_ClearPendingIRQ(TIM1_CC_IRQn);
    HAL_NVIC_ClearPendingIRQ(TIM1_UP_IRQn);
    s_armado = true;
    CLEAR_BIT(htim1.Instance->CCER, TIM_CCER_CC3P | TIM_CCER_CC3E | TIM_CCER_CC4E);
    SET_BIT(htim1.Instance->CCER, TIM_CCER_CC3E);
    SET_BIT(htim1.Instance->DIER, TIM_DIER_CC3IE | TIM_DIER_UIE);
    SET_BIT(htim1.Instance->CR1, TIM_CR1_CEN);
    __HAL_TIM_SET_COUNTER(&htim3, 0U);
    htim3.Instance->SR = 0U;
    SET_BIT(htim3.Instance->CR1, TIM_CR1_CEN);
    return PORT_INICIO_OK;
}

/* Cierre idempotente usado por tarea o ISR: deshabilitar avisos/captura,
 * parar timers, limpiar flags/pending propios y devolver TRIG a fase baja.
 * Conserva razon y fotos del intento para debugger; no fuerza el nivel ECHO.
 * Desde tarea, el driver protege este cierre frente a las ISR con critica. */
void port_us015_cancelar(void)
{
    s_armado = false;
    CLEAR_BIT(htim1.Instance->DIER, TIM_DIER_CC3IE | TIM_DIER_CC4IE | TIM_DIER_UIE);
    CLEAR_BIT(htim1.Instance->CCER, TIM_CCER_CC3E | TIM_CCER_CC4E);
    CLEAR_BIT(htim1.Instance->CR1, TIM_CR1_CEN);
    htim1.Instance->SR = 0U;
    HAL_NVIC_ClearPendingIRQ(TIM1_CC_IRQn);
    HAL_NVIC_ClearPendingIRQ(TIM1_UP_IRQn);
    CLEAR_BIT(htim3.Instance->CR1, TIM_CR1_CEN);
    __HAL_TIM_SET_COUNTER(&htim3, 0U);
    htim3.Instance->EGR = TIM_EGR_UG; /* Fuerza fase PWM2 baja al cancelar. */
    htim3.Instance->SR = 0U;
}

/* El driver consulta esta bandera al vencer su espera software para
 * distinguir SIN_ECO de ECO_INCOMPLETO. No es una lectura del pin actual. */
bool port_us015_hubo_subida(void) { return s_subida; }

/* Solo dentro de ISR: contar, cerrar hardware y copiar fin al driver.
 * PORT_ECO_OK aqui significa pulso consistente; el driver aun puede rechazar
 * su distancia por rango. El dato local se copia antes de salir de la ISR. */
static void finalizar(port_eco_estado_t estado, uint32_t ancho)
{
    switch (estado) {
    case PORT_ECO_OK: port_us015_diag.capturas_ok++; break;
    case PORT_ECO_AUSENTE: port_us015_diag.sin_eco++; break;
    case PORT_ECO_DESBORDE: port_us015_diag.desbordes_con_subida++; break;
    default: port_us015_diag.capturas_invalidas++; break;
    }
    port_eco_t eco = {ancho, estado};
    port_us015_cancelar();
    us015_fin_desde_isr(&eco);
}

/* Entrada compartida por los handlers TIM1_CC y TIM1_UP de Core.
 * Orden de validacion: armado -> wrap -> sobrecaptura -> flanco.
 * UIF tiene precedencia aun si tambien hay captura: no aceptar ancho modulo
 * tras desborde. Primera captura guarda subida y arma bajada; la segunda
 * valida orden, calcula ancho entero y finaliza. ISR tardia no arma nada. */
void port_us015_irq(void)
{
    uint32_t flags = htim1.Instance->SR;
    if (!s_armado) {
        htim1.Instance->SR = 0U;
        return;
    }
    port_us015_diag.flags = flags;
    port_us015_diag.echo_en_irq = port_us015_echo_alto() ? 1U : 0U;
    if ((flags & TIM_SR_UIF) != 0U) {
        port_us015_diag.razon = s_subida ? PORT_DIAG_DESBORDE : PORT_DIAG_SIN_ECO;
        finalizar(s_subida ? PORT_ECO_DESBORDE : PORT_ECO_AUSENTE, 0U);
        return;
    }
    if ((flags & TIM_SR_CC3OF) != 0U) {
        port_us015_diag.razon = PORT_DIAG_SOBRECAPTURA;
        finalizar(PORT_ECO_INVALIDO, 0U);
        return;
    }
    if ((flags & TIM_SR_CC3IF) == 0U) return;
    uint16_t captura = (uint16_t)htim1.Instance->CCR3;
    if (!s_subida) {
        s_inicio = captura;
        s_subida = true;
        port_us015_diag.inicio_us = captura;
        /* Si ya bajo antes de atender la subida, la bajada se perdio.
         * Se rechaza en vez de medir hasta una bajada de otro pulso. */
        if (port_us015_diag.echo_en_irq == 0U) {
            port_us015_diag.razon = PORT_DIAG_PULSO_YA_BAJO;
            finalizar(PORT_ECO_INVALIDO, 0U);
            return;
        }
        /* Cambiar polaridad con el canal deshabilitado. Timer sigue contando.
         * No se hacen calculos ni llamadas RTOS en esta primera interrupcion. */
        CLEAR_BIT(htim1.Instance->CCER, TIM_CCER_CC3E);
        SET_BIT(htim1.Instance->CCER, TIM_CCER_CC3P);
        /* SR tiene flags que se borran escribiendo0: limpiar solo CC3IF
         * conserva otros avisos para la siguiente comprobacion de IRQ. */
        htim1.Instance->SR = ~TIM_SR_CC3IF;
        SET_BIT(htim1.Instance->CCER, TIM_CCER_CC3E);
        port_us015_diag.razon = PORT_DIAG_ESPERA_BAJADA;
    } else {
        port_us015_diag.fin_us = captura;
        if (captura <= s_inicio) {
            port_us015_diag.razon = PORT_DIAG_ORDEN;
            finalizar(PORT_ECO_INVALIDO, 0U);
            return;
        }
        uint32_t ancho = (uint32_t)captura - s_inicio;
        port_us015_diag.pulso_us = ancho;
        port_us015_diag.razon = PORT_DIAG_OK;
        finalizar(PORT_ECO_OK, ancho);
    }
}
