/* Port real sobre registros emulados: no simula el tiempo electrico. */
#include "stm32f1xx_hal.h"
#include "port_us015.h"
volatile uint32_t test_checks,test_failed_line;
#define CHECK(x) do { test_checks++; if(!(x) && !test_failed_line) test_failed_line=__LINE__; } while(0)
TIM_HandleTypeDef htim1={.Instance=TIM1};
TIM_HandleTypeDef htim3={.Instance=TIM3};
static bool high,rising_config,pwm_config,fail_ic,fail_pwm;
static uint32_t clock_hz=8000000U;
static unsigned notices;
static unsigned af_trig_configs;
static port_eco_t last;
/* Modelo de GPIO: ECHO lo conduce el exterior, TRIG sigue ODR al quedar
 * como salida GPIO. No se emula una forma de onda del timer. */
static uint32_t pin_config(GPIO_TypeDef *p,unsigned bit) {
    return ((bit < 8U ? p->CRL : p->CRH) >> ((bit & 7U)*4U)) & 15U;
}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p,uint16_t pin) {
    if (p == GPIOA && pin == GPIO_PIN_10) {
        if (high) SET_BIT(p->IDR,pin); else CLEAR_BIT(p->IDR,pin);
    }
    return (p->IDR & pin) != 0U ? GPIO_PIN_SET : GPIO_PIN_RESET;
}
void HAL_GPIO_WritePin(GPIO_TypeDef *p,uint16_t pin,GPIO_PinState state) {
    CHECK(p!=GPIOA || (pin & GPIO_PIN_10)==0U); /* Nunca conducir ECHO. */
    if (state == GPIO_PIN_SET) SET_BIT(p->ODR,pin); else CLEAR_BIT(p->ODR,pin);
    for (unsigned bit=0;bit<16U;++bit) {
        uint32_t mask=1U<<bit;
        if ((pin & mask) != 0U && (pin_config(p,bit) & 3U) != 0U &&
            (pin_config(p,bit) & 12U) == 0U) {
            if ((p->ODR & mask) != 0U) SET_BIT(p->IDR,mask); else CLEAR_BIT(p->IDR,mask);
        }
    }
}
void HAL_GPIO_Init(GPIO_TypeDef *p,GPIO_InitTypeDef *c) {
    for (unsigned bit=0;bit<16U;++bit) {
        uint32_t mask=1U<<bit;
        if ((c->Pin & mask) == 0U) continue;
        if(p==GPIOA && bit==10U) CHECK(c->Mode==GPIO_MODE_INPUT);
        if(p==GPIOA && bit==6U) {
            if(c->Mode==GPIO_MODE_AF_PP) af_trig_configs++;
            if(c->Mode==GPIO_MODE_OUTPUT_PP) CHECK((p->ODR & mask)==0U);
        }
        uint32_t cfg;
        if (c->Mode == GPIO_MODE_INPUT) cfg=c->Pull==GPIO_NOPULL ? 4U : 8U;
        else if (c->Mode == GPIO_MODE_OUTPUT_PP) cfg=c->Speed & 3U;
        else if (c->Mode == GPIO_MODE_AF_PP) cfg=8U | (c->Speed & 3U);
        else { CHECK(false); continue; }
        volatile uint32_t *cr=bit < 8U ? &p->CRL : &p->CRH;
        uint32_t shift=(bit & 7U)*4U;
        *cr=(*cr & ~(15U<<shift)) | (cfg<<shift);
        if (p==GPIOA && bit==10U) {
            if(high) SET_BIT(p->IDR,mask); else CLEAR_BIT(p->IDR,mask);
        } else if (c->Mode == GPIO_MODE_OUTPUT_PP) {
            if(p->ODR & mask) SET_BIT(p->IDR,mask); else CLEAR_BIT(p->IDR,mask);
        }
    }
}
void HAL_RCC_GetClockConfig(RCC_ClkInitTypeDef *r,uint32_t *latency) {
    r->APB1CLKDivider=RCC_HCLK_DIV1;r->APB2CLKDivider=RCC_HCLK_DIV1;*latency=0;
}
uint32_t HAL_RCC_GetPCLK1Freq(void) { return clock_hz; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return clock_hz; }
HAL_StatusTypeDef HAL_TIM_IC_ConfigChannel(TIM_HandleTypeDef *h,const TIM_IC_InitTypeDef *c,uint32_t ch) {
    if(ch==TIM_CHANNEL_3) rising_config=c->ICPolarity==TIM_INPUTCHANNELPOLARITY_RISING && c->ICSelection==TIM_ICSELECTION_DIRECTTI && c->ICFilter==4;
    if(fail_ic) return HAL_ERROR;
    CHECK(ch==TIM_CHANNEL_3);
    CLEAR_BIT(h->Instance->CCER,TIM_CCER_CC3E | TIM_CCER_CC3P | TIM_CCER_CC3NP);
    MODIFY_REG(h->Instance->CCMR2,TIM_CCMR2_CC3S | TIM_CCMR2_IC3F | TIM_CCMR2_IC3PSC,
               c->ICSelection | (c->ICFilter<<4U) | c->ICPrescaler);
    SET_BIT(h->Instance->CCER,c->ICPolarity<<8U);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_TIM_PWM_ConfigChannel(TIM_HandleTypeDef *h,const TIM_OC_InitTypeDef *c,uint32_t ch) {
    pwm_config=ch==TIM_CHANNEL_1 && c->OCMode==TIM_OCMODE_PWM2 && c->Pulse==2;
    if(fail_pwm) return HAL_ERROR;
    CHECK(ch==TIM_CHANNEL_1);
    CLEAR_BIT(h->Instance->CCER,TIM_CCER_CC1E | TIM_CCER_CC1P);
    MODIFY_REG(h->Instance->CCMR1,TIM_CCMR1_OC1M | TIM_CCMR1_CC1S,c->OCMode);
    SET_BIT(h->Instance->CCMR1,TIM_CCMR1_OC1PE);
    h->Instance->CCR1=c->Pulse;
    SET_BIT(h->Instance->CCER,c->OCPolarity);
    return HAL_OK;
}
void HAL_NVIC_SetPriority(IRQn_Type irq,uint32_t p,uint32_t sub) {
    (void)irq;CHECK(p==5 && sub==0);
}
void HAL_NVIC_EnableIRQ(IRQn_Type irq) { (void)irq; }
void HAL_NVIC_DisableIRQ(IRQn_Type irq) { (void)irq; }
void HAL_NVIC_ClearPendingIRQ(IRQn_Type irq) { (void)irq; }
void us015_fin_desde_isr(const port_eco_t *e) { last=*e; notices++; }

static void arm(void) { high=false; CHECK(port_us015_iniciar()==PORT_INICIO_OK); }
static void rise(uint16_t value) {
    high=true; TIM1->SR=TIM_SR_CC3IF; TIM1->CCR3=value; port_us015_irq();
}
static void fall(uint16_t value) {
    high=false; TIM1->SR=TIM_SR_CC3IF; TIM1->CCR3=value; port_us015_irq();
}
static void comprobar_reposo(void) {
    CHECK(pin_config(GPIOA,6U)==2U && (GPIOA->ODR & GPIO_PIN_6)==0U);
    CHECK((GPIOA->IDR & GPIO_PIN_6)==0U);
    CHECK(!(TIM1->CR1 & TIM_CR1_CEN) && !(TIM3->CR1 & TIM_CR1_CEN));
}
int test_main(void) {
    CHECK(!port_us015_diag.inicializado && port_us015_diag.razon==PORT_DIAG_INACTIVO);
    CHECK(port_us015_iniciar()==PORT_INICIO_NO_LISTO);
    CHECK(port_us015_diag.razon==PORT_DIAG_ERROR_INIT);
    clock_hz=7500000U;
    CHECK(!port_us015_init() && !port_us015_diag.inicializado);
    CHECK(port_us015_diag.razon==PORT_DIAG_ERROR_INIT);
    clock_hz=8000000U; fail_ic=true;
    CHECK(!port_us015_init() && !port_us015_diag.inicializado);
    fail_ic=false; fail_pwm=true;
    CHECK(!port_us015_init() && !port_us015_diag.inicializado);
    fail_pwm=false;
    CHECK(port_us015_init());
    CHECK(port_us015_diag.inicializado && port_us015_diag.razon==PORT_DIAG_LISTO);
    CHECK(rising_config && pwm_config);
    CHECK(TIM1->PSC==7 && TIM1->ARR==65535 && TIM3->PSC==7 && TIM3->ARR==51);
    CHECK(TIM3->CR1 & TIM_CR1_OPM);
    CHECK((TIM1->CCMR2 & (TIM_CCMR2_CC3S | TIM_CCMR2_IC3F))==0x41U);
    CHECK((TIM3->CCMR1 & TIM_CCMR1_OC1M)==TIM_OCMODE_PWM2 && TIM3->CCR1==2U);
    CHECK(pin_config(GPIOA,10U)==4U);
    CHECK(af_trig_configs==0U); /* Init prepara PWM, no lo conecta al pin. */
    comprobar_reposo();
    arm(); CHECK((TIM1->DIER & (TIM_DIER_CC3IE|TIM_DIER_UIE))==(TIM_DIER_CC3IE|TIM_DIER_UIE));
    CHECK(pin_config(GPIOA,6U)==10U);
    CHECK(!(TIM1->CCER & TIM_CCER_CC4E) && !(TIM1->DIER & TIM_DIER_CC4IE));
    CHECK((TIM1->CR1 & TIM_CR1_CEN) && (TIM3->CR1 & TIM_CR1_CEN));
    rise(100); CHECK(port_us015_hubo_subida() && notices==0);
    CHECK((TIM1->CCER & TIM_CCER_CC3E) && (TIM1->CCER & TIM_CCER_CC3P));
    CHECK(port_us015_diag.razon==PORT_DIAG_ESPERA_BAJADA);
    fall(1100); CHECK(notices==1 && last.estado==PORT_ECO_OK && last.pulso_us==1000);
    CHECK(TIM1->DIER==0 && !(TIM1->CR1 & TIM_CR1_CEN) && !(TIM3->CR1 & TIM_CR1_CEN));
    comprobar_reposo();
    fall(2000); CHECK(notices==1); /* IRQ tardia, ya desarmado. */

    arm(); CHECK(!(TIM1->CCER & TIM_CCER_CC3P));
    rise(10); fall(128); CHECK(last.estado==PORT_ECO_OK && last.pulso_us==118);
    CHECK(port_us015_diag.inicio_us==10 && port_us015_diag.fin_us==128 && port_us015_diag.pulso_us==118);
    arm(); high=false;TIM1->SR=TIM_SR_CC3IF;TIM1->CCR3=20;port_us015_irq();
    CHECK(last.estado==PORT_ECO_INVALIDO && port_us015_diag.razon==PORT_DIAG_PULSO_YA_BAJO);
    arm(); TIM1->SR=TIM_SR_UIF;port_us015_irq();CHECK(last.estado==PORT_ECO_AUSENTE);
    arm();rise(100);TIM1->SR=TIM_SR_UIF;port_us015_irq();CHECK(last.estado==PORT_ECO_DESBORDE);
    arm();TIM1->SR=TIM_SR_CC3OF;port_us015_irq();CHECK(last.estado==PORT_ECO_INVALIDO);
    arm();fall(100);CHECK(last.estado==PORT_ECO_INVALIDO);
    arm();rise(60000);fall(100);CHECK(last.estado==PORT_ECO_INVALIDO);
    arm();TIM1->SR=TIM_SR_UIF|TIM_SR_CC3IF|TIM_SR_CC4IF;TIM1->CCR3=60000;TIM1->CCR4=100;
    port_us015_irq();CHECK(last.estado!=PORT_ECO_OK);
    arm();rise(50);fall(2050);CHECK(last.estado==PORT_ECO_OK && last.pulso_us==2000);
    unsigned before=notices;arm();port_us015_cancelar();fall(100);CHECK(notices==before);
    high=true;CHECK(port_us015_iniciar()==PORT_INICIO_ECHO_ALTO);CHECK(!(TIM1->CR1 & TIM_CR1_CEN));
    CHECK(port_us015_diag.razon==PORT_DIAG_ECHO_ALTO);
    CHECK(port_us015_diag.rechazos_echo_alto==1U);
    CHECK(port_us015_diag.desbordes_con_subida==1U);
    CHECK(port_us015_diag.capturas_ok==3U);
    CHECK(port_us015_diag.sin_eco==2U);
    CHECK(port_us015_diag.capturas_invalidas==4U);
    arm(); rise(100); fall(1100);
    CHECK(port_us015_diag.capturas_ok==4U && port_us015_diag.rechazos_echo_alto==1U);
    CHECK(port_us015_diag.razon==PORT_DIAG_OK && port_us015_diag.inicializado);
    /* Rechazo antes de TRIG: no reutilizar la foto del exito anterior,
     * ni conectar AF al pin mientras ECHO siga alto. */
    before=notices;
    uint32_t ok_before=port_us015_diag.capturas_ok;
    uint32_t rearmes_before=port_us015_diag.rearmes;
    unsigned af_before=af_trig_configs;
    for(unsigned i=0;i<3U;++i) {
        high=true;
        CHECK(port_us015_iniciar()==PORT_INICIO_ECHO_ALTO);
        CHECK(port_us015_diag.razon==PORT_DIAG_ECHO_ALTO);
        CHECK(port_us015_diag.flags==0U && port_us015_diag.inicio_us==0U &&
              port_us015_diag.fin_us==0U && port_us015_diag.pulso_us==0U &&
              port_us015_diag.echo_en_irq==0U && !port_us015_hubo_subida());
        CHECK(notices==before && port_us015_diag.capturas_ok==ok_before &&
              port_us015_diag.rearmes==rearmes_before && af_trig_configs==af_before);
        comprobar_reposo();
    }
    CHECK(port_us015_diag.rechazos_echo_alto==4U);
    arm(); rise(900); fall(1488);
    CHECK(last.estado==PORT_ECO_OK && last.pulso_us==588U);
    CHECK(port_us015_diag.capturas_ok==ok_before+1U &&
          port_us015_diag.rearmes==rearmes_before);
    /* Reponer una salida alterada al cancelar: se prepara ODR bajo antes
     * de hacerla salida y se preserva la entrada externa ECHO. */
    high=true; SET_BIT(GPIOA->IDR,GPIO_PIN_10 | GPIO_PIN_6);
    SET_BIT(GPIOA->ODR,GPIO_PIN_6);
    port_us015_cancelar();
    comprobar_reposo();
    CHECK((GPIOA->IDR & GPIO_PIN_10)!=0U);
    AFIO->MAPR=0x12340000U;
    port_us015_pines_t pines=port_us015_leer_pines();
    CHECK(pines.echo==1U && pines.trig==0U);
    CHECK(pines.echo_cfg==4U && pines.trig_cfg==2U && pines.remap==0x12340000U);
    high=false; CLEAR_BIT(GPIOA->IDR,GPIO_PIN_10);
    /* Reconstruccion del port conserva evidencia y no publica una medida. */
    ok_before = port_us015_diag.capturas_ok;
    uint32_t desb_before = port_us015_diag.desbordes_con_subida;
    before = notices;
    CHECK(port_us015_recuperar());
    CHECK(port_us015_diag.rearmes == 1U && port_us015_diag.fallos_rearme == 0U);
    CHECK(port_us015_diag.capturas_ok == ok_before &&
          port_us015_diag.desbordes_con_subida == desb_before && notices == before);
    CHECK(TIM1->PSC == 7U && TIM1->ARR == 65535U && TIM3->PSC == 7U && TIM3->ARR == 51U);
    CHECK(!(TIM1->CR1 & TIM_CR1_CEN) && !(TIM3->CR1 & TIM_CR1_CEN));
    comprobar_reposo();
    CHECK(pin_config(GPIOA,10U)==4U);
    CHECK(!(RCC->APB2RSTR & RCC_APB2RSTR_TIM1RST) && !(RCC->APB1RSTR & RCC_APB1RSTR_TIM3RST));
    arm(); rise(900); fall(1488);
    CHECK(last.estado == PORT_ECO_OK && last.pulso_us == 588U);
    fail_ic = true;
    CHECK(!port_us015_recuperar());
    CHECK(port_us015_diag.fallos_rearme == 1U && !port_us015_diag.inicializado);
    CHECK(port_us015_iniciar() == PORT_INICIO_NO_LISTO);
    fail_ic = false;
    CHECK(port_us015_recuperar());
    arm(); rise(900); fall(1488);
    CHECK(last.estado == PORT_ECO_OK);
    return test_failed_line!=0;
}
