# OSCarroCivicClock

Relógio inteligente para o Honda Civic 2000: no lugar do relógio ao lado do som, uma telinha
(LilyGO **T-Display S3 Touch**, 1,9", 320×170) que mostra hora, música, ligações, dados do motor e,
no futuro, a seta do GPS.

> **Estado:** primeira versão (v0.1). O código **ainda não foi compilado nem testado na placa**
> (veja "O que já foi testado"). As telas, a lógica de dados e o Bluetooth foram escritos e
> conferidos contra o código-fonte das bibliotecas, mas espere ajustes no primeiro teste real.

## Telas

Deslizar pro lado (ou o botão BOOT) troca de tela: **Relógio → Música → Navegação → Motor**.
Ligação e alerta do motor aparecem por cima de qualquer tela.
O desenho de referência (6 telas) está no quadro do Claude, "Civic 2000 — telas do relógio inteligente".

## Peças

| Peça | Observação |
|---|---|
| LilyGO T-Display S3 **Touch** | a versão sem touch também roda, só com os 2 botões |
| Conversor 12 V → 5 V (mínimo 2 A) | ligado no conector do relógio original (12 V + terra) |
| Receptor Bluetooth com saída AUX | o som continua indo do iPhone pro rádio; a placa só controla |
| Leitor OBD2 **BLE** (opcional) | tem que ser Bluetooth Low Energy, não "clássico" |

## Compilar e gravar

Precisa do [PlatformIO](https://platformio.org/) (extensão do VS Code ou `pip install platformio`).

```
pio run -e demo -t upload     # bancada: valores de exemplo, sem Bluetooth
pio run -e real -t upload     # no carro: dados do iPhone e do OBD2
pio device monitor
```

No modo **demo**, pela serial: `c` liga/desliga uma ligação falsa, `a` dispara o alerta de motor
quente por 10 s, `n` troca de tela.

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

- **Seta do GPS:** no iPhone só o app **Sygic** manda a rota por Bluetooth (recurso experimental
  dele). A tela de Navegação já está desenhada e mostra "Sem rota"; falta implementar o protocolo.
  O Apple Maps e o Google Maps não mandam a rota pra acessórios.
- **Acentos:** a fonte da telinha não tem acento. "São Paulo" aparece como "Sao Paulo".
- **Moldura / encaixe no painel:** depende da medida do buraco do relógio (ainda não medida).
- **Brilho automático pela luz do painel:** hoje o brilho muda pela hora do iPhone (escurece depois das 18 h).

## OBD2: confira antes

O código lê temperatura, rotação, bateria e consumo estimado pelo leitor OBD2. Mas **não confirmamos
que o seu Civic 2000 tem a tomada OBD2 padrão de 16 pinos**. Verifique embaixo do painel, do lado do
motorista. Se não tiver, a tela "Motor" precisa de outra fonte de dados.
O consumo é uma **estimativa** (o motor D16 não tem sensor de fluxo de ar; calculamos pela pressão
do coletor) e deve ser calibrado com abastecimentos reais.

## O que já foi testado

- **No computador:** conversão de acentos, leitura das respostas do OBD2 e a conta do consumo
  (`g++ -std=c++11 test/test_util.cpp -Isrc -o t && ./t`). Passa.
- **Não testado:** compilação para o ESP32, tela, toque, Bluetooth com iPhone, OBD2 no carro.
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
src/obd_ble.cpp       leitor OBD2 BLE
src/util.h            funções puras (testadas no computador)
test/test_util.cpp    testes
```
