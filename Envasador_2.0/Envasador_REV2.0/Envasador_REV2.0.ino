#include "Nextion.h"
#include <Wire.h>
#include <VL53L0X.h>
#define LIMITE_DETECCAO 155  // mm


// DECLARAÇÕES DOS OBJETOS DO NEXTION:  [pageID, componentID, componentName]
NexDSButton btn15ml = NexDSButton(0, 4, "btn15ml");
NexDSButton btn10ml = NexDSButton(0, 5, "btn10ml");
NexButton btnIniciar = NexButton(0, 6, "btnIniciar");
NexButton btnRCont = NexButton(0, 3, "btnRCont");
NexDSButton btnEncher = NexDSButton(1, 5, "btnEncher");
//Objetos Nextion que terão interação de eventos touch
NexTouch *nex_listen_list[] = {
  &btn15ml,
  &btn10ml,
  &btnIniciar,
  &btnRCont,
  &btnEncher,
  NULL
};

VL53L0X sensor;

//Pinos arduino
uint8_t FimDeCursoTOF = 9;
uint8_t Bomba = 2;
uint8_t ValvulaSolenoide = 3;
uint8_t FimDeCurso = 4;
uint8_t Habilita = 5;
uint8_t Direcao = 6;
uint8_t Pulso = 7;
uint8_t Emergencia = 8;

//Variaveis
bool Selecao15ml = false;
bool Selecao10ml = false;
bool Inicializacao = false;
bool StatusEmergencia = false;
bool erroLeitura = false;
bool flaconeteDetectado = false;
bool motorEmMovimento = true;
bool jaEnviadopage4 = false; 
static bool posicaoHomeConfirmada = false; // Novo controle para evitar verificar o fim de curso sempre
static unsigned long tempoInicio = 0;
static bool envaseAtivo = false;
static int espacoAtual = 0;
const int Tempo15ml = 11300;  // tempo para encher o flaconete de 15ml (11,3 segundos)
const int Tempo10ml = 6800;   // tempo para encher o flaconete de 10ml (6,8 segundos)
int ContadorIHM = 0;
int tempoEnvase = 0;
int ultimoPercentualEnviado = -1;
int espacosVaziosSeguidos = 0;
int distanciaLida = 0;
const int totalEspacos = 10;
unsigned long tempoInicioEnchimento = 0;

struct Parametros {
  int passos;
  int velocidade; //quanto maior mais lento
};

// Parâmetros para 15ml e 10ml - mudar conforme teste ()
const Parametros ParametrosFlaconete = { 963, 300 }; //36° e 100ms de delay para velocidade
//const int distanciaSemFlaconete = 170;
//const int distanciaComFlaconete = 150;

char buffer1[30];
char buffer2[30];

void sendNextionCommand(const char *cmd) {
  Serial.print(cmd);
  Serial.write(0xFF);
  Serial.write(0xFF);
  Serial.write(0xFF);
}

void Callback15ml(void *ptr);
void Callback10ml(void *ptr);
void CallbackIniciar(void *ptr);
void CallbackReiniciarContador(void *ptr);
void CallbackEncherEsvaziar(void *ptr);
void girarMotor(Parametros param);
void retornarHome();

//----------------------------------------------------------------------------

int lerDistanciaFiltrada(int nLeituras = 5, int atraso = 10) {
  long soma = 0;
  for (int i = 0; i < nLeituras; i++) {
    soma += sensor.readRangeContinuousMillimeters();
    delay(atraso);
  }
  return soma / nLeituras; // média das leituras
}

void setup() {

  Serial.begin(9600);
  Wire.begin();
  sensor.init();
  sensor.setTimeout(500);
  sensor.startContinuous();

  nexInit();  //inicializa a comunicação com o nextion

  //Pinos arduino
  pinMode(Bomba, OUTPUT);
  pinMode(ValvulaSolenoide, OUTPUT);
  pinMode(FimDeCurso, INPUT_PULLUP);
  pinMode(Habilita, OUTPUT);
  pinMode(Direcao, OUTPUT);
  pinMode(Pulso, OUTPUT);
  pinMode(Emergencia, INPUT_PULLUP);  // Mantém HIGH até ser pressionado
  pinMode(FimDeCursoTOF, INPUT_PULLUP);
  
  digitalWrite(Habilita, LOW);  // Ativa o driver (motor ligado)

  btn15ml.attachPop(Callback15ml, &btn15ml);                          //callback para o evento de release do botão 15ml
  btn10ml.attachPop(Callback10ml, &btn10ml);                          //callback para o evento de release do botão 10ml
  btnIniciar.attachPop(CallbackIniciar, &btnIniciar);                 //callback para o evento de release do botão iniciar
  btnRCont.attachPop(CallbackReiniciarContador, &btnRCont);           //callback para o evento de release do botão reiniciar contador
  btnEncher.attachPop(CallbackEncherEsvaziar, &btnEncher);


  digitalWrite(Bomba, HIGH);
  digitalWrite(ValvulaSolenoide, HIGH);

}

void loop() {
  nexLoop(nex_listen_list);  // Mantém a comunicação com o Nextion
  verificarEmergencia();  // Verifica se a emergência foi acionada
  verificaPosicaoSensor();


if (!envaseAtivo && !motorEmMovimento) {
    distanciaLida = sensor.readRangeContinuousMillimeters();
    Serial.print("TOF rápido: ");
    Serial.println(distanciaLida);
}

  // Só lê o sensor TOF se NÃO estiver em envase
  if (!envaseAtivo || !motorEmMovimento) {
    distanciaLida = sensor.readRangeContinuousMillimeters();
    flaconeteDetectado = (distanciaLida <= LIMITE_DETECCAO);
    Serial.print("TOF: ");
    Serial.print(distanciaLida);
    Serial.print(" mm -> flaconeteDetectado = ");
    Serial.println(flaconeteDetectado ? "SIM" : "NÃO");
  }


  Envase();
}


void verificarEmergencia() {
  if (digitalRead(Emergencia) == HIGH && !StatusEmergencia) { //Em emergencia!
    StatusEmergencia = true;
    Inicializacao = false;
    Serial.print(F("Emergencia acionada"));
    sendCommand("btn15ml.val=0");
    sendCommand("btn10ml.val=0");
    sendCommand("page 2");
    digitalWrite(Habilita, HIGH);
    digitalWrite(Bomba, HIGH);
    digitalWrite(ValvulaSolenoide, HIGH);
  }

  if (digitalRead(Emergencia) == LOW && StatusEmergencia == true) { //Emergencia ok
    StatusEmergencia = false;
    sendCommand("page 0");
    digitalWrite(Habilita, LOW);
    if(digitalRead(FimDeCurso) == HIGH) retornarHome();
  }
}


void verificaPosicaoSensor() {
    int posicaoSensorFotoeletrico = digitalRead(FimDeCursoTOF);

    if ((Selecao15ml && posicaoSensorFotoeletrico == HIGH) ||
        (Selecao10ml && posicaoSensorFotoeletrico == LOW)) {
        jaEnviadopage4 = false; // volta a permitir enviar page4 no futuro
        return;
    }

    if (!jaEnviadopage4 && 
       ((Selecao15ml && posicaoSensorFotoeletrico == LOW) ||
        (Selecao10ml && posicaoSensorFotoeletrico == HIGH))) {

        sendCommand("btn15ml.val=0");
        sendCommand("btn10ml.val=0");
        sendCommand("page 4");
        Inicializacao = false;

        jaEnviadopage4 = true; // garante que só envia uma vez
    }
}

void Envase() {
    static bool enchendo = false;       // controla se está enchendo agora
    static unsigned long tempoInicioEnchimento = 0;

    if (StatusEmergencia == false && Inicializacao == true) { 
        // Define o tempo de envase conforme seleção
        if (Selecao15ml && !Selecao10ml) {
            tempoEnvase = Tempo15ml;
        } else if (Selecao10ml && !Selecao15ml) {
            tempoEnvase = Tempo10ml;
        } else {
            return; // Nenhuma seleção válida
        }

        // Inicia ciclo
        if (!envaseAtivo) {  
            espacoAtual = 0;  
            envaseAtivo = true;  
        }
  
        // Confirma home antes de iniciar
        if (!posicaoHomeConfirmada) {
            if (digitalRead(FimDeCurso) == HIGH) {  
                posicaoHomeConfirmada = true;  
                Serial.println(F("Posição inicial confirmada!"));
            } else {
                return; // Aguarda até estar em home
            }
        }

        if (!envaseAtivo) {  
            espacoAtual = 0;  
            envaseAtivo = true;  
        }

        if (espacoAtual < totalEspacos) {
            if (flaconeteDetectado) {
                espacosVaziosSeguidos = 0;

                // Se ainda não começou o enchimento → inicia
                if (!enchendo) {
                    enchendo = true;
                    tempoInicioEnchimento = millis();
                    Serial.println(F("Flaconete detectado, iniciando envase..."));
                    digitalWrite(ValvulaSolenoide, LOW);
                    digitalWrite(Bomba, LOW);
                }

                // Verifica progresso do enchimento
                unsigned long decorrido = millis() - tempoInicioEnchimento;
                int percentual = (decorrido * 100) / tempoEnvase;
                if (percentual > 100) percentual = 100;

                // Atualiza Nextion só quando muda de 10 em 10%
                int percentualAjustado = (percentual / 10) * 10;
                if (percentualAjustado != ultimoPercentualEnviado) {
                    ultimoPercentualEnviado = percentualAjustado;
                    sprintf(buffer1, "Percentual.txt=\"%d%%\"", percentualAjustado);
                    sendNextionCommand(buffer1);
                }

                // Finaliza enchimento quando atingir o tempo
                if (decorrido >= tempoEnvase) {
                    digitalWrite(ValvulaSolenoide, HIGH);
                    digitalWrite(Bomba, HIGH);
                    enchendo = false;   // encerra ciclo
                    tempoInicioEnchimento = 0;

                    delay(200);
                    ContadorIHM++;
                    sendNextionCommand("Percentual.txt=\"0%\"");
                    sprintf(buffer2, "Contador.txt=\"%d\"", ContadorIHM);
                    sendNextionCommand(buffer2);                

                    ultimoPercentualEnviado = -1;  
                    girarMotor(ParametrosFlaconete);
                    espacoAtual++;
                }

                // Timeout de segurança: 2× tempoEnvase
                if (enchendo && decorrido > (tempoEnvase * 2)) {
                    Serial.println(F("⚠️ Timeout: envase forçado a parar!"));
                    digitalWrite(ValvulaSolenoide, HIGH);
                    digitalWrite(Bomba, HIGH);
                    enchendo = false;
                    tempoInicioEnchimento = 0;
                }
            } else {  
                // Espaço vazio
                if (enchendo) {
                    // Se estava enchendo mas o frasco sumiu → segurança
                    digitalWrite(ValvulaSolenoide, HIGH);
                    digitalWrite(Bomba, HIGH);
                    enchendo = false;
                    tempoInicioEnchimento = 0;
                    Serial.println(F("⚠️ Flaconete perdido durante envase, parada de segurança!"));
                }

                espacosVaziosSeguidos++;
                Serial.println(F("Espaço vazio detectado."));
                Serial.print(F("Vazios seguidos: ")); Serial.println(espacosVaziosSeguidos);

                if (espacosVaziosSeguidos >= 2) {
                    Serial.println(F("Dois flaconetes seguidos ausentes. Retornando ao home."));
                    retornarHome();

                    sendNextionCommand("Percentual.txt=\"0%\"");
                    ultimoPercentualEnviado = -1;

                    Inicializacao = false;
                    envaseAtivo = false;
                    posicaoHomeConfirmada = false;
                    enchendo = false;
                    tempoInicioEnchimento = 0;
                    return;
                }

                // Avança para o próximo espaço se vazio
                girarMotor(ParametrosFlaconete);
                espacoAtual++;   
            }
        } else {  
            // Finalizou todos os espaços
            retornarHome();
            Inicializacao = false;
            envaseAtivo = false;
            posicaoHomeConfirmada = false;
            enchendo = false;
            tempoInicioEnchimento = 0;
            espacoAtual = 0;
            espacosVaziosSeguidos = 0;
        }
    }
}


// Função para girar o motor de passo: girarMotor(200, 500); Gira 200 passos (1 rotação) com 500 microssegundos entre pulsos
void girarMotor(Parametros param) {
  motorEmMovimento = true;
  for (int i = 0; i < param.passos; i++) {
    digitalWrite(Pulso, HIGH);
    delayMicroseconds(param.velocidade);
    digitalWrite(Pulso, LOW);
    delayMicroseconds(param.velocidade);
  }
  motorEmMovimento = false; // sinaliza que o motor parou

  // Aguarda estabilização do frasco
  delay(200);

  // Faz a leitura filtrada
  distanciaLida = lerDistanciaFiltrada(5, 20);

  if (Selecao15ml) {
    flaconeteDetectado = (distanciaLida <= LIMITE_DETECCAO);
  } else if (Selecao10ml) {
    flaconeteDetectado = (distanciaLida <= 115);
  }

  Serial.print("TOF filtrado: ");
  Serial.print(distanciaLida);
  Serial.print(" mm -> flaconeteDetectado = ");
  Serial.println(flaconeteDetectado ? "SIM" : "NÃO");
}


void retornarHome() {

    // Girar até encontrar o fim de curso (pressionado = LOW)
    while (digitalRead(FimDeCurso) == LOW) {
        digitalWrite(Pulso, LOW);
        delayMicroseconds(700);
        digitalWrite(Pulso, HIGH);
        delayMicroseconds(100);
    }
}

void Callback15ml(void *ptr) {
    Selecao10ml = false;
    Selecao15ml = true;
    Serial.println(F("Botão 15ml pressionado"));
}

void Callback10ml(void *ptr) {
    Selecao15ml = false;
    Selecao10ml = true;
    Serial.println(F("Botão 10ml pressionado"));
}

void CallbackIniciar(void *ptr) {

    Inicializacao = true;  // Agora pode iniciar
    espacosVaziosSeguidos = 0;
    Serial.println(F("Botão Iniciar pressionado"));
}

void CallbackReiniciarContador(void *ptr) { //callback do botão btnRCont
  sendNextionCommand("Contador.txt=\"0\"");
  ContadorIHM = 0;
  sprintf(buffer2, "Contador.txt=\"%d\"", ContadorIHM);
  sendNextionCommand(buffer2);

  Serial.println(F("Botão Reiniciar Contador pressionado"));
}


void CallbackEncherEsvaziar(void *ptr) {
  // Verifica se os dados esperados chegaram
  while (Serial.available() >= 4) {
    if (Serial.read() == 0x71) { // 0x71 indica que é resposta de 'get'
      int estadoBtn = Serial.read(); // lê o valor do botão (0 ou 1)
      
      // Ignora os 3 bytes finais 0xFF
      for (int i = 0; i < 3; i++) Serial.read();

      if (estadoBtn == 1) {
        // Lógica para ENCHER
        digitalWrite(Bomba, LOW);
        digitalWrite(ValvulaSolenoide, LOW);
      } else {
        // Lógica para PARAR
        digitalWrite(Bomba, HIGH);
        digitalWrite(ValvulaSolenoide, HIGH);
      }

      break; // sai do while após tratar o valor
    } else {
      // descarta byte inesperado
      Serial.read();
    }
  }
}