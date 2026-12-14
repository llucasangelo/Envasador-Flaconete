🇧🇷 Português | [🇺🇸 English](README.md)
 
# Envasador de Flaconetes
 
Máquina automática de envase de líquidos em flaconetes de **10 mL** e **15 mL**, desenvolvida para uma **farmácia de manipulação**. O equipamento posiciona os frascos em uma mesa giratória de 10 posições, detecta se há um flaconete em cada posição, dosifica o líquido por tempo de bombeamento e conta quantas unidades foram envasadas, tudo controlado por uma interface touch.
 
<!-- Foto principal da máquina -->
<p align="center">
  <img src="docs/images/maquina.jpg" alt="Envasador de Flaconetes" width="700">
</p>
 
## Sumário
 
- [Visão geral](#visão-geral)
- [Como funciona](#como-funciona)
- [Interface (IHM)](#interface-ihm)
- [Segurança](#segurança)
- [Hardware](#hardware)
- [Mapa de pinos](#mapa-de-pinos)
- [Software](#software)
- [Parâmetros e calibração](#parâmetros-e-calibração)
- [Como usar](#como-usar)
- [Estrutura do repositório](#estrutura-do-repositório)
- [Fotos](#fotos)
- [Autor e licença](#autor-e-licença)
 
## Visão geral
 
Na rotina de uma farmácia de manipulação, envasar pequenos volumes manualmente é lento e pouco padronizado. Este projeto automatiza essa etapa:
 
- Envase de **10 mL ou 15 mL**, escolhido na tela.
- **10 posições** na mesa giratória por ciclo.
- **Detecção automática** de presença do flaconete por sensor de distância (ToF), sem desperdiçar produto em posições vazias.
- **Contador** de unidades envasadas na tela.
- **Botão de emergência** que corta bomba, válvula e motor imediatamente.
- Modo **manual** para encher/esvaziar a linha (preparação e limpeza).
 
## Como funciona
 
### Ciclo automático
 
1. O operador seleciona o volume (**10 mL** ou **15 mL**) e toca em **Iniciar**.
2. A mesa confirma que está na posição inicial (*home*), usando o fim de curso.
3. Para cada uma das 10 posições:
   - O sensor ToF mede a distância e decide se há um flaconete ali.
   - **Se houver:** a válvula solenoide e a bomba são acionadas durante o tempo correspondente ao volume. A porcentagem do envase aparece na tela, atualizada de 10 em 10%.
   - Ao terminar, bomba e válvula são desligadas, o contador é incrementado e a mesa gira para a próxima posição.
   - **Se não houver:** nada é dosado e a mesa avança para a próxima posição.
4. Ao completar as 10 posições, a mesa **retorna ao home** e o ciclo termina.
 
```mermaid
flowchart TD
    A[Seleciona 10 mL / 15 mL] --> B[Toca em Iniciar]
    B --> C{Mesa em home?}
    C -- não --> C
    C -- sim --> D[Lê sensor ToF]
    D --> E{Flaconete detectado?}
    E -- sim --> F[Liga válvula + bomba]
    F --> G[Aguarda tempo do volume<br/>atualiza % na tela]
    G --> H[Desliga bomba + válvula<br/>contador +1]
    H --> I[Gira mesa para a próxima posição]
    E -- não --> J{2 vazios seguidos?}
    J -- sim --> K[Retorna ao home e encerra]
    J -- não --> I
    I --> L{Completou as 10 posições?}
    L -- não --> D
    L -- sim --> K
```
 
### Dosagem por tempo
 
O volume é controlado pelo **tempo de acionamento da bomba**, calibrado experimentalmente:
 
| Volume | Tempo de envase |
|--------|-----------------|
| 15 mL  | 11,3 s          |
| 10 mL  | 6,8 s           |
 
### Movimentação da mesa
 
A mesa é acionada por um **motor de passo** controlado por um driver com sinais de *enable*, *direção* e *pulso*. Cada avanço de posição equivale a **36°** (360° ÷ 10 posições) e é feito com 963 pulsos. Após cada giro, o sistema aguarda 200 ms para o frasco estabilizar e só então faz a leitura do sensor, usando a **média de 5 medições** para evitar leituras falsas.
 
### Detecção de flaconete
 
Um sensor **VL53L0X** (Time-of-Flight, I²C) mede a distância até a posição de envase. Se a distância é menor ou igual ao limite configurado (**155 mm**), considera-se que há um flaconete. Para o modo de 10 mL, após o giro da mesa o limite usado é de **115 mm**.
 
### Verificação do suporte (10 mL × 15 mL)
 
Um segundo sensor (entrada digital) informa qual suporte/posição mecânica está montada na máquina. Se a seleção feita na tela **não corresponde** ao suporte instalado, o envase é bloqueado e a IHM exibe uma tela de aviso, evitando dosar o volume errado.
 
## Interface (IHM)
 
A operação é feita em um display touch **Nextion**, comunicando-se com o Arduino pela serial (9600 baud).
 
| Página | Função |
|--------|--------|
| 0 | Tela principal: seleção 10/15 mL, **Iniciar**, **Reiniciar contador**, porcentagem do envase e contador de unidades |
| 1 | Modo manual: botão **Encher** liga/desliga bomba e válvula (priming e limpeza da linha) |
| 2 | Tela de **emergência** |
| 4 | Aviso de **volume selecionado incompatível** com o suporte instalado |
 
<!-- Fotos/prints da IHM -->
<p align="center">
  <img src="docs/images/ihm-principal.jpg" alt="Tela principal da IHM" width="320">
  <img src="docs/images/ihm-manual.jpg" alt="Tela do modo manual" width="320">
</p>
 
## Segurança
 
O firmware contém várias proteções:
 
- **Botão de emergência:** ao ser acionado, desliga bomba e válvula, desabilita o driver do motor (a mesa fica livre) e abre a tela de emergência. Ao ser liberado, a máquina volta à tela inicial, reabilita o driver e retorna ao home se necessário.
- **Flaconete perdido durante o envase:** se o frasco deixa de ser detectado com a bomba ligada, bomba e válvula são desligadas na hora.
- **Timeout de envase:** o envase é forçado a parar caso ultrapasse 2× o tempo previsto.
- **Dois espaços vazios seguidos:** o ciclo é encerrado e a mesa volta ao home, evitando rodar a mesa inteira sem frascos.
- **Verificação de suporte:** impede iniciar com volume diferente do suporte montado.
- **Bomba e válvula desligadas por padrão** na inicialização.
 
## Hardware
 
| Componente | Função |
|------------|--------|
| Microcontrolador Arduino | Controle geral <!-- informar o modelo (Uno, Mega, Nano...) --> |
| Display Nextion | Interface touch (IHM) |
| Sensor de distância VL53L0X | Detecção de presença do flaconete (I²C) |
| Motor de passo + driver | Rotação da mesa de 10 posições <!-- informar modelo do motor e do driver --> |
| Bomba | Dosagem do líquido <!-- informar tipo (peristáltica, diafragma...) --> |
| Válvula solenoide | Abertura/fechamento da linha de envase |
| Módulo de relés | Acionamento de bomba e válvula (nível lógico baixo liga) |
| Fim de curso | Referência de posição inicial (*home*) da mesa |
| Sensor de posição (fotoelétrico) | Identificação do suporte de 10/15 mL |
| Botão de emergência | Parada imediata |
 
<!-- Foto da parte eletrônica / painel -->
<p align="center">
  <img src="docs/images/painel-eletrico.jpg" alt="Painel elétrico" width="500">
</p>
 
## Mapa de pinos
 
| Pino | Nome no código | Tipo | Função |
|------|----------------|------|--------|
| D2 | `Bomba` | Saída | Aciona a bomba (LOW = ligada) |
| D3 | `ValvulaSolenoide` | Saída | Aciona a válvula (LOW = aberta) |
| D4 | `FimDeCurso` | Entrada (pull-up) | Fim de curso do home |
| D5 | `Habilita` | Saída | Enable do driver (LOW = motor ativo) |
| D6 | `Direcao` | Saída | Direção do motor |
| D7 | `Pulso` | Saída | Pulsos de passo |
| D8 | `Emergencia` | Entrada (pull-up) | Botão de emergência |
| D9 | `FimDeCursoTOF` | Entrada (pull-up) | Sensor de posição do suporte 10/15 mL |
| SDA / SCL | — | I²C | Sensor VL53L0X |
| TX / RX | — | Serial 9600 | Display Nextion |
 
## Software
 
O firmware está em um único sketch Arduino: [`Envasador_2.0/Envasador_REV2.0/Envasador_REV2.0.ino`](Envasador_2.0/Envasador_REV2.0/Envasador_REV2.0.ino).
 
### Bibliotecas
 
- **Nextion** (ITEAD): comunicação e eventos touch com a IHM.
- **VL53L0X** (Pololu): leitura do sensor de distância.
- **Wire**: barramento I²C (já inclusa na IDE).
 
### Organização do código
 
| Função | O que faz |
|--------|-----------|
| `setup()` | Inicializa serial, I²C, sensor, Nextion, pinos e callbacks dos botões |
| `loop()` | Atende a IHM, verifica emergência e suporte, lê o sensor e executa o envase |
| `Envase()` | Máquina de estados do ciclo de envase |
| `girarMotor()` | Avança a mesa uma posição e faz a leitura filtrada do sensor |
| `retornarHome()` | Gira a mesa até acionar o fim de curso |
| `verificarEmergencia()` | Trata o botão de emergência |
| `verificaPosicaoSensor()` | Confere se o volume escolhido bate com o suporte montado |
| `lerDistanciaFiltrada()` | Média de várias leituras do ToF |
| `Callback*()` | Eventos dos botões da IHM |
 
## Parâmetros e calibração
 
Os principais ajustes ficam no início do sketch:
 
```cpp
#define LIMITE_DETECCAO 155          // mm: distância máxima para considerar flaconete presente
const int Tempo15ml = 11300;         // ms de bombeamento para 15 mL
const int Tempo10ml = 6800;          // ms de bombeamento para 10 mL
const int totalEspacos = 10;         // posições da mesa
const Parametros ParametrosFlaconete = { 963, 300 };  // pulsos por posição, µs entre pulsos
```
 
- **Volume errado?** Ajuste `Tempo15ml` / `Tempo10ml` após medir o volume real dispensado.
- **Mesa muito rápida ou lenta?** Altere o segundo valor de `ParametrosFlaconete` (quanto maior, mais lento).
- **Mesa não para exatamente na posição?** Ajuste o número de pulsos (primeiro valor).
- **Detecção falhando?** Ajuste `LIMITE_DETECCAO` conforme a altura do sensor e do frasco.
 
## Como usar
 
1. Instale a [Arduino IDE](https://www.arduino.cc/en/software) e as bibliotecas **Nextion** e **VL53L0X**.
2. Grave o arquivo `.ino` na placa Arduino.
3. Carregue o projeto da interface no display Nextion.
4. Monte o suporte do volume desejado e coloque os flaconetes na mesa.
5. Com o líquido conectado, use o **modo manual** (página 1) para escorvar a bomba e preencher a linha.
6. Volte à tela principal, escolha **10 mL** ou **15 mL** e toque em **Iniciar**.
7. Acompanhe a porcentagem e o contador na tela. Ao final do ciclo, a mesa retorna ao home.
 
> Em caso de qualquer anormalidade, aperte o botão de **emergência**.
 
## Estrutura do repositório
 
```
Envasador-Flaconete/
├── Envasador_2.0/
│   └── Envasador_REV2.0/
│       └── Envasador_REV2.0.ino   # firmware Arduino
├── docs/
│   └── images/                    # fotos do projeto
├── LICENSE
├── README.md                      # inglês
└── README.pt-BR.md                # português
```
 
## Fotos
 
<!-- Adicione suas fotos em docs/images/ e ajuste os nomes abaixo -->
 
| | |
|---|---|
| ![Vista geral](docs/images/foto-1.jpg) | ![Mesa giratória](docs/images/foto-2.jpg) |
| ![Bico de envase](docs/images/foto-3.jpg) | ![Máquina em funcionamento](docs/images/foto-4.jpg) |
 
<!-- Opcional: vídeo de demonstração -->
<!-- [▶ Ver demonstração](URL_DO_VIDEO) -->
 
## Autor e licença
 
Desenvolvido por **Lucas Angelo**.
 
Distribuído sob a licença **MIT**. Veja o arquivo [LICENSE](LICENSE).
 
