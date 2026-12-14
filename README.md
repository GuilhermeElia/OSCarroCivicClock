# OSCarroCivicClock

Relógio inteligente para o Honda Civic 2000: no lugar do relógio ao lado do som, uma telinha
(LilyGO **T-Display S3 Touch**, 1,9", 320×170) que mostra hora, música, ligações, dados do motor,
falhas do carro (scanner OBD2) e o GPS.

> **Estado:** v0.2 (em cima da v0.1). O código **ainda não foi compilado nem testado na placa**
> (veja "O que já foi testado"). As telas, a lógica de dados e o Bluetooth foram escritos e
> conferidos contra o código-fonte das bibliotecas, mas espere ajustes no primeiro teste real.

## Telas

Deslizar pro lado (ou o botão BOOT) troca de tela: **Relógio → Música → Navegação → Motor → Diagnóstico**.
Ligação e alerta do motor aparecem por cima de qualquer tela.
O desenho de referência (9 telas) está no quadro do Claude, "Civic 2000 — telas do relógio inteligente".

- **Música:** controla o que o iPhone está tocando (inclusive o Spotify): anterior, play/pausa, próxima.
  Deslizar pra cima/baixo muda o volume. O botão de lista abre as **Playlists** (veja "O que ainda não existe").
- **Navegação:** mostra o GPS (satélites e velocidade). A seta de curva só aparece com rota (ainda não existe).
- **Diagnóstico:** lê as falhas do motor (modo 03 do OBD2) e mostra o código e uma descrição curta.
  **Apagar** só funciona **segurando o dedo** no botão por cerca de 1 s (`TOUCH_HOLD_MS`).
- Os botões foram feitos com cerca de 8 mm de altura (57 px na tela real): a tela inteira tem só uns 23 mm.

## Peças

| Peça | Observação |
|---|---|
| LilyGO T-Display S3 **Touch** | a versão sem touch também roda, só com os 2 botões |
| Conversor 12 V → 5 V (mínimo 2 A) | ligado no conector do relógio original (12 V + terra) |
| Receptor Bluetooth com saída AUX | o som continua indo do iPhone pro rádio; a placa só controla |
| Leitor OBD2 **BLE** (opcional) | tem que ser Bluetooth Low Energy, não "clássico" |
| Módulo GPS NMEA (opcional) | tipo NEO-6M / NEO-M8N. TX do módulo no pino 44 da placa, alimentação 3,3 V ou 5 V conforme o módulo (`GPS_RX_PIN` em `include/config.h`; confirme no pinout da sua placa) |
| Retrovisor com tela (opcional) | pra câmera de ré: a câmera (RCA) vai nele, não na telinha |

## Compilar e gravar

Precisa do [PlatformIO](https://platformio.org/) (extensão do VS Code ou `pip install platformio`).

```
pio run -e demo -t upload     # bancada: valores de exemplo, sem Bluetooth
pio run -e real -t upload     # no carro: dados do iPhone e do OBD2
pio device monitor
```

No modo **demo**, pela serial: `c` liga/desliga uma ligação falsa, `a` dispara o alerta de motor
quente por 10 s, `n` troca de tela, `d` liga/desliga duas falhas de exemplo no Diagnóstico.

## Teste do toque (faça primeiro, na bancada)

A tela e o chip de toque podem estar girados um em relação ao outro. Com o ambiente `demo`:

1. Deslize o dedo da direita pra esquerda. Tem que ir pra tela seguinte (Música).
2. Toque nos botões da tela de Música. O botão tocado tem que ser o certo.

Se estiver invertido, ajuste em `include/config.h`: `TOUCH_SWAP_XY`, `TOUCH_FLIP_X`, `TOUCH_FLIP_Y`
(ponha `TOUCH_DEBUG 1` pra ver as coordenadas na serial). Se as **cores** saírem estranhas, veja o
comentário em `include/tft_setup.h`.

## Parear com o iPhone (ambiente `real`)

1. Grave o firmware `real`. A placa aparece como **Civic** no Bluetooth.
2. Se ela não aparecer em Ajustes → Bluetooth, use o app gratuito **nRF Connect** (ou LightBlue):
   procure "Civic" e toque em *Connect*.
3. Aceite o pedido de **pareamento** no iPhone.
4. Em Ajustes → Bluetooth → (i) ao lado de "Civic", ligue **Mostrar notificações do sistema**
   (sem isso o iPhone não avisa de ligações).
5. Depois do primeiro pareamento, o iPhone reconecta sozinho quando a placa liga.

O iPhone entrega pela própria Apple: **hora** (CTS), **música** (AMS) e **ligações** (ANCS).
Nenhum app precisa ficar aberto.

## O que ainda não existe

- **Spotify tocando na própria placa** (cspot) e **lista de playlists de verdade:** a tela de Playlists
  existe e funciona no modo demo, mas no carro ela mostra "Em breve". Hoje o iPhone toca o Spotify e a
  placa controla por Bluetooth (sem Wi-Fi nem Premium). Tocar sozinha exigiria Wi-Fi do celular,
  Spotify Premium e juntar o projeto cspot; nada disso está feito.
- **Rota do GPS (seta de curva):** o módulo GPS dá posição e velocidade, mas traçar a rota
  precisaria de Wi-Fi e uma API de rotas. A tela de Navegação com a seta já está desenhada;
  falta ligar a rota.
- **Som no rádio original:** a placa não toca áudio. O som do iPhone precisa entrar no rádio por FM,
  fita ou entrada auxiliar instalada no rádio.
- **Acentos:** a fonte da telinha não tem acento. "São Paulo" aparece como "Sao Paulo".
- **Moldura / encaixe no painel:** depende da medida do buraco do relógio (ainda não medida).
- **Brilho automático pela luz do painel:** hoje o brilho muda pela hora do iPhone (escurece depois das 18 h).

## OBD2: confira antes

O código lê temperatura, rotação, bateria e consumo estimado pelo leitor OBD2. Mas **não confirmamos
que o seu Civic 2000 tem a tomada OBD2 padrão de 16 pinos**. Verifique embaixo do painel, do lado do
motorista. Se não tiver, a tela "Motor" precisa de outra fonte de dados.
O **Diagnóstico** lê só falhas do motor e das emissões (o que o OBD2 padrão entrega); não lê ABS nem
airbag. A tabela de descrições (`dtcDescription` em `src/util.h`) é parcial, e os códigos que começam
com P1 (específicos da Honda) vieram de listas públicas, não do manual do seu carro. Respostas CAN com
vários quadros não foram testadas. **Apagar as falhas também zera o estado de prontidão do carro**
(importante se for passar em vistoria logo depois).
O consumo é uma **estimativa** (o motor D16 não tem sensor de fluxo de ar; calculamos pela pressão
do coletor) e deve ser calibrado com abastecimentos reais.

## O que já foi testado

- **No computador:** conversão de acentos, leitura das respostas do OBD2, decodificação das falhas
  (P0171, P0420...), frases do GPS e a conta do consumo
  (`g++ -std=c++11 test/test_util.cpp -Isrc -o t && ./t`). Passa.
- **Só a sintaxe:** o código da tela, do toque, do GPS e do OBD2 foi conferido contra bibliotecas de
  mentira (não é compilação de verdade).
- **Não testado:** compilação para o ESP32, tela, toque, Bluetooth com iPhone, GPS e OBD2 no carro.
  O PlatformIO não rodou no ambiente onde o código foi escrito.
  Pontos que mais podem precisar de ajuste no primeiro teste:
  `src/ios_ble.cpp` (o endereço da "chave" de notificações é assumido logo depois da característica),
  a orientação do toque e a cor da tela.

## Estrutura

```
include/config.h      ajustes (pinos, alertas, brilho, motor)
include/tft_setup.h   configuração da tela
src/main.cpp          loop principal, botões, alertas, modo demo
src/ui.cpp            desenho das telas
src/touch.cpp         toque (CST816): toque e deslizar
src/ios_ble.cpp       iPhone: hora, música, ligações
src/obd_ble.cpp       leitor OBD2 BLE (motor e falhas)
src/gps.cpp           módulo GPS (frases NMEA)
src/util.h            funções puras (testadas no computador)
test/test_util.cpp    testes
```
