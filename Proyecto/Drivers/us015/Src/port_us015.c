#include "port_us015.h"
#include "stm32f1xx_hal.h"

/* Mapeo privado de este port STM32. No depende de main.h. */
#define PORT_US015_ECHO_GPIO GPIOA
#define PORT_US015_ECHO_PIN  GPIO_PIN_10
#define PORT_US015_TRIG_GPIO GPIOA
#define PORT_US015_TRIG_PIN  GPIO_PIN_6

/* Handles generados usados exclusivamente por este port. */
extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim3;
static bool s_listo;
static volatile bool s_armado;
static volatile bool s_subida;
static uint16_t s_inicio;
volatile port_us015_diag_t port_us015_diag;

bool port_us015_echo_alto(void)
{
    return HAL_GPIO_ReadPin(PORT_US015_ECHO_GPIO, PORT_US015_ECHO_PIN) == GPIO_PIN_SET;
}

static void configurar_trig(uint32_t modo)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = PORT_US015_TRIG_PIN;
    gpio.Mode = modo;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    /* Preparar ODR bajo antes de dar al pin el control GPIO. */
    HAL_GPIO_WritePin(PORT_US015_TRIG_GPIO, PORT_US015_TRIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PORT_US015_TRIG_GPIO, &gpio);
}

port_us015_pines_t port_us015_leer_pines(void)
{
    return (port_us015_pines_t){
        .echo = port_us015_echo_alto() ? 1U : 0U,
        .trig = HAL_GPIO_ReadPin(PORT_US015_TRIG_GPIO, PORT_US015_TRIG_PIN) == GPIO_PIN_SET ? 1U : 0U,
        .echo_cfg = (PORT_US015_ECHO_GPIO->CRH >> 8U) & 0xFU,
        .trig_cfg = (PORT_US015_TRIG_GPIO->CRL >> 24U) & 0xFU,
        .remap = AFIO->MAPR
    };
}

bool port_us015_init(void)
{
    s_listo = false;
    port_us015_diag.inicializado = false;
    port_us015_diag.razon = PORT_DIAG_ERROR_INIT;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    /* Mantener la direccion de ambos pines explicita tambien al recuperar. */
    GPIO_InitTypeDef echo = {0};
    echo.Pin = PORT_US015_ECHO_PIN;
    echo.Mode = GPIO_MODE_INPUT;
    echo.Pull = GPIO_NOPULL; /* Divisor externo con 18 kOhm a GND. */
    HAL_GPIO_Init(PORT_US015_ECHO_GPIO, &echo);
    configurar_trig(GPIO_MODE_OUTPUT_PP);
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

bool port_us015_recuperar(void)
{
    /* Ambos timers pertenecen exclusivamente al sensor. Limpiar SR/CNT no
     * reconstruye configuracion ni el estado interno del prescaler/OPM. */
    port_us015_cancelar();
    HAL_NVIC_DisableIRQ(TIM1_CC_IRQn);
    HAL_NVIC_DisableIRQ(TIM1_UP_IRQn);
    __HAL_RCC_TIM1_FORCE_RESET();
    __HAL_RCC_TIM3_FORCE_RESET();
    __HAL_RCC_TIM1_RELEASE_RESET();
    __HAL_RCC_TIM3_RELEASE_RESET();
    bool ok = port_us015_init();
    if (ok) port_us015_diag.rearmes++;
    else port_us015_diag.fallos_rearme++;
    return ok;
}

port_inicio_t port_us015_iniciar(void)
{
    /* Foto del intento actual incluso si no llega a disparar. No conservar
     * timestamps/flags del intento anterior ante ECHO_ALTO o NO_LISTO. */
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
    /* PWM2 esta preparado en CNT=0 (nivel bajo). Conectar AF solo ahora,
     * despues de rechazar ECHO alto y justo antes del unico disparo. */
    configurar_trig(GPIO_MODE_AF_PP);
    SET_BIT(htim3.Instance->CR1, TIM_CR1_CEN);
    return PORT_INICIO_OK;
}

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
    /* Garantizar reposo bajo aunque TIM3 este parado, en reset o mal
     * configurado. ECHO conserva siempre su direccion de entrada. */
    configurar_trig(GPIO_MODE_OUTPUT_PP);
    __HAL_TIM_SET_COUNTER(&htim3, 0U);
    htim3.Instance->EGR = TIM_EGR_UG; /* Fuerza fase PWM2 baja al cancelar. */
    htim3.Instance->SR = 0U;
}

bool port_us015_hubo_subida(void) { return s_subida; }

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
