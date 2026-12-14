#pragma once
// ---------------------------------------------------------------------------
// Configuracao do relogio inteligente do Civic 2000
// ---------------------------------------------------------------------------

// 1 = valores de exemplo, sem Bluetooth (bancada). 0 = dados reais.
// Normalmente definido pelo ambiente do PlatformIO (demo / real).
#ifndef DEMO_MODE
#define DEMO_MODE 1
#endif

#define DEVICE_NAME "Civic"          // nome que aparece no Bluetooth do iPhone (max 8 letras)

// Tela (paisagem)
#define SCREEN_W 320
#define SCREEN_H 170

// Pinos da LilyGO T-Display S3 / S3 Touch
#define PIN_POWER_ON 15
#define PIN_BL       38
#define PIN_BTN_A    0               // botao BOOT
#define PIN_BTN_B    14

// Touch CST816 (so na versao Touch)
#define TOUCH_SDA  18
#define TOUCH_SCL  17
#define TOUCH_INT  16
#define TOUCH_RST  21
#define TOUCH_ADDR 0x15
// Orientacao do toque em relacao a tela. Se o deslize ou o toque estiver
// invertido, mude estes tres valores (veja o README, "Teste do toque").
#define TOUCH_SWAP_XY 1
#define TOUCH_FLIP_X  0
#define TOUCH_FLIP_Y  0
#define TOUCH_DEBUG   0              // 1 = imprime as coordenadas na serial

// Brilho: usa a hora do iPhone. De noite escurece.
#define BRIGHTNESS_DAY   255
#define BRIGHTNESS_NIGHT 70
#define NIGHT_START_H    18
#define NIGHT_END_H      6

// Alertas
#define TEMP_ALERT_C  105
#define VOLT_LOW      11.8f
#define VOLT_HIGH     15.2f
#define ALERT_REARM_MS 60000

// OBD2 por Bluetooth Low Energy (leitor ELM327 BLE)
// Se o seu leitor tem nome fixo, coloque aqui pra conectar so nele ("" = qualquer um que pareca OBD).
#define OBD_NAME_FILTER ""
#define OBD_POLL_PAUSE_MS 120

// Consumo estimado (o motor D16 do Civic 2000 nao tem sensor MAF, entao
// estimamos pela pressao do coletor: e so uma ideia, nao e preciso).
#define ENGINE_DISPLACEMENT_L 1.590f
#define VOLUMETRIC_EFF        0.80f
#define AIR_FUEL_RATIO        13.6f   // gasolina brasileira (E27)
#define FUEL_DENSITY_G_L      750.0f

// GPS (modulo NMEA, ex.: NEO-6M / NEO-M8N) na UART1. Ligue o TX do modulo no pino GPS_RX_PIN.
// Os pinos 43/44 sao os "TX/RX" do cabecalho da T-Display S3 (a USB nao usa eles). Confirme no seu pinout.
#define GPS_RX_PIN 44
#define GPS_TX_PIN 43
#define GPS_BAUD   9600
#define GPS_STALE_MS 3000          // sem frase por esse tempo = GPS "perdido"

// Diagnostico OBD2
#define DIAG_POLL_MS 15000         // de quanto em quanto tempo olha se apareceu falha nova
#define TOUCH_HOLD_MS 1200         // quanto tempo segurar o dedo pra apagar as falhas
