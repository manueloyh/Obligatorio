#include "stm32f1xx_hal.h"
#include "port_uart_driver.h"
#include <string.h>
volatile uint32_t test_checks,test_failed_line,test_done;
#define CHECK(x) do { ++test_checks; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while(0)
UART_HandleTypeDef huart2;
static unsigned habilitadas,deshabilitadas,prioridad,pendientes;
static unsigned inicios_rx,abortos_rx,abortos_tx,inicios_tx,irqs;
static unsigned bytes,errores,fallos_rearme,fin_tx;
static uint8_t *destino;
static uint8_t ultimo_byte;
static bool fallo_rx,fallo_tx;
void HAL_NVIC_EnableIRQ(IRQn_Type irq) { CHECK(irq==USART2_IRQn); habilitadas++; }
void HAL_NVIC_DisableIRQ(IRQn_Type irq) { CHECK(irq==USART2_IRQn); deshabilitadas++; }
void HAL_NVIC_ClearPendingIRQ(IRQn_Type irq) { CHECK(irq==USART2_IRQn); pendientes++; }
void HAL_NVIC_SetPriority(IRQn_Type irq,uint32_t p,uint32_t sub) { CHECK(irq==USART2_IRQn && sub==0); prioridad=p; }
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *h,uint8_t *p,uint16_t n) {
    CHECK(h==&huart2 && n==1); inicios_rx++; destino=p;
    if(fallo_rx) return HAL_BUSY;
    h->RxState=HAL_UART_STATE_BUSY_RX; h->ErrorCode=HAL_UART_ERROR_NONE;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *h,const uint8_t *p,uint16_t n) {
    CHECK(h==&huart2 && p && n==3); inicios_tx++; return fallo_tx ? HAL_BUSY : HAL_OK;
}
HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef *h) { CHECK(h==&huart2); abortos_tx++; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *h) { CHECK(h==&huart2); abortos_rx++; h->RxState=HAL_UART_STATE_READY; return HAL_OK; }
void HAL_UART_IRQHandler(UART_HandleTypeDef *h) { CHECK(h==&huart2); irqs++; }
void uart_fin_tx_desde_isr(bool ok) { CHECK(ok); fin_tx++; }
void uart_byte_desde_isr(uint8_t byte) { bytes++; ultimo_byte=byte; }
void uart_error_rx_desde_isr(bool rearme) { errores++; if(rearme) fallos_rearme++; }
int test_main(void) {
    CHECK(!port_uart_init());
    huart2.Instance=USART2; huart2.gState=HAL_UART_STATE_READY; huart2.RxState=HAL_UART_STATE_READY;
    huart2.Init.BaudRate=9600; huart2.Init.WordLength=UART_WORDLENGTH_8B;
    huart2.Init.StopBits=UART_STOPBITS_1; huart2.Init.Parity=UART_PARITY_NONE;
    huart2.Init.Mode=UART_MODE_TX_RX; huart2.Init.HwFlowCtl=UART_HWCONTROL_NONE;
    CHECK(port_uart_init() && prioridad==5 && pendientes==1 && deshabilitadas==1 && habilitadas==0);
    huart2.Init.BaudRate=115200; CHECK(!port_uart_init()); huart2.Init.BaudRate=9600;
    huart2.hdmarx=(void *)1; CHECK(!port_uart_init()); huart2.hdmarx=NULL;
    huart2.Init.Mode=UART_MODE_TX; CHECK(!port_uart_init()); huart2.Init.Mode=UART_MODE_TX_RX;
    CHECK(port_uart_activar_rx() && habilitadas==1 && abortos_rx==1);
    *destino='P'; huart2.RxState=HAL_UART_STATE_READY;
    HAL_UART_RxCpltCallback(&huart2);
    CHECK(bytes==1 && ultimo_byte=='P' && inicios_rx==2);
    huart2.ErrorCode=HAL_UART_ERROR_ORE;
    HAL_UART_RxCpltCallback(&huart2);
    CHECK(bytes==1 && inicios_rx==2); /* Byte con error no llega a la cola. */
    HAL_UART_ErrorCallback(&huart2);
    CHECK(errores==1 && fallos_rearme==0 && inicios_rx==3 && abortos_rx==2);
    CHECK(fin_tx==0 && abortos_tx==0); /* Error RX no aborta TX. */
    fallo_rx=true; HAL_UART_RxCpltCallback(&huart2);
    CHECK(bytes==2 && errores==2 && fallos_rearme==1);
    HAL_UART_ErrorCallback(&huart2); CHECK(fallos_rearme==2);
    CHECK(!port_uart_activar_rx());
    fallo_rx=false; CHECK(port_uart_activar_rx());
    unsigned rx_antes=inicios_rx, abortos_antes=abortos_rx, pending_antes=pendientes;
    const uint8_t mensaje[3]={'A','B','C'};
    CHECK(port_uart_iniciar_tx(mensaje,3));
    port_uart_cancelar_tx();
    CHECK(abortos_tx==1 && abortos_rx==abortos_antes && inicios_rx==rx_antes && pendientes==pending_antes);
    fallo_tx=true; CHECK(!port_uart_iniciar_tx(mensaje,3));
    HAL_UART_TxCpltCallback(&huart2); CHECK(fin_tx==1);
    UART_HandleTypeDef otro={0};
    HAL_UART_TxCpltCallback(&otro); HAL_UART_RxCpltCallback(&otro); HAL_UART_ErrorCallback(&otro);
    CHECK(fin_tx==1 && inicios_rx==rx_antes && errores==3);
    port_uart_irq(); CHECK(irqs==1 && inicios_tx==2);
    test_done=1; return 0;
}
