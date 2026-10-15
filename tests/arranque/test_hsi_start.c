/* Incluye el main real para probar su helper static, sin ejecutar main/HAL. */
#define main firmware_main
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "main.c"
#pragma GCC diagnostic pop
#undef main
volatile uint32_t test_checks, test_failed_line, test_done;
volatile uint32_t test_hsi_responde;
#define CHECK(x) do { test_checks++; if (!(x) && !test_failed_line) test_failed_line=__LINE__; } while(0)
int test_main(void)
{
  RCC->CFGR = 0x3f00U;
  FLASH->ACR = 0U;
  /* Estado informado por el usuario. Hardware simulado activa HSIRDY. */
  RCC->CR = 0x20000U;
  test_hsi_responde = 1U;
  CHECK(arranque_asegurar_hsi());
  CHECK((RCC->CR & (RCC_CR_HSION | RCC_CR_HSIRDY)) == 3U);
  CHECK((RCC->CR & RCC_CR_HSERDY) != 0U);
  CHECK(arranque_reloj_diag.cr_inicial == 0x20000U);
  CHECK(arranque_reloj_diag.estado == ARRANQUE_RELOJ_HSI_LISTO);
  CHECK(arranque_reloj_diag.comprobaciones > 0U && arranque_reloj_diag.comprobaciones < 100000U);
  CHECK(RCC->CFGR == 0x3f00U && FLASH->ACR == 0U);
  /* Arranque normal: ya estaba encendido y listo. */
  RCC->CR = 0x83U;
  CHECK(arranque_asegurar_hsi());
  CHECK(arranque_reloj_diag.cr_inicial == 0x83U && arranque_reloj_diag.cr_final == 0x83U);
  CHECK(arranque_reloj_diag.comprobaciones == 1U);
  /* Oscilador que no responde: salida finita y diagnostico explicito. */
  test_hsi_responde = 0U;
  RCC->CR = 0x20000U;
  CHECK(!arranque_asegurar_hsi());
  CHECK(arranque_reloj_diag.estado == ARRANQUE_RELOJ_HSI_NO_RESPONDE);
  CHECK(arranque_reloj_diag.comprobaciones == 100000U);
  CHECK(arranque_reloj_diag.cr_final == 0x20001U);
  CHECK(RCC->CFGR == 0x3f00U && FLASH->ACR == 0U);
  test_done=1U;
  return 0;
}
