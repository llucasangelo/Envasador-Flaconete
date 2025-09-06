#include "Nextion.h"
#include <Wire.h>
#include <VL53L0X.h>
#define LIMITE_DETECCAO 155  // mm


// DECLARAÇÕES DOS OBJETOS DO NEXTION:  [pageID, componentID, componentName]
NexDSButton btn15ml = NexDSButton(0, 6, "btn15ml");
NexDSButton btn10ml = NexDSButton(0, 7, "btn10ml");
NexButton btnIniciar = NexButton(0, 10, "btnIniciar");
NexButton btnRCont = NexButton(0, 4, "btnRCont");
NexButton btnLigaBomba = NexButton(1, 2, "btnLigaB");
NexButton btnDesligaBomba = NexButton(1, 3, "btnDesligaB");
NexDSButton btnEncher = NexDSButton(4, 6, "btnEncher");
NexButton btnVerificar = NexButton(4, 1, "btnVerificar");
NexPicture statusSistema = NexPicture(4, 8, "statusSistema");
NexNumber Contador = NexNumber(0, 8, "Cont");
NexText Percentual = NexText(0, 9, "Percentual");
//Objetos Nextion que terão interação de eventos touch
NexTouch *nex_listen_list[] = {
  &btn15ml,
  &btn10ml,
  &btnIniciar,
  &btnRCont,
  &btnLigaBomba,
  &btnDesligaBomba,
  &btnEncher,
  &btnVerificar,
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
bool jaEnviadoPage5 = false; 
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

void Callback15ml(void *ptr);
void Callback10ml(void *ptr);
void CallbackIniciar(void *ptr);
void CallbackLigaBomba(void *ptr);
void CallbackDesligaBomba(void *ptr);
void CallbackReiniciarContador(void *ptr);
void CallbackEncherEsvaziar(void *ptr);
void CallbackVerificar(void *ptr);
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
  btnLigaBomba.attachPop(CallbackLigaBomba, &btnLigaBomba);           //callback para o evento de release do botão liga bomba
  btnDesligaBomba.attachPop(CallbackDesligaBomba, &btnDesligaBomba);  //callback para o evento de release do botão liga bomba
  btnRCont.attachPop(CallbackReiniciarContador, &btnRCont);           //callback para o evento de release do botão reiniciar contador
  btnEncher.attachPop(CallbackEncherEsvaziar, &btnEncher);
  btnVerificar.attachPop(CallbackVerificar, &btnVerificar);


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
        jaEnviadoPage5 = false; // volta a permitir enviar page5 no futuro
        return;
    }

    if (!jaEnviadoPage5 && 
       ((Selecao15ml && posicaoSensorFotoeletrico == LOW) ||
        (Selecao10ml && posicaoSensorFotoeletrico == HIGH))) {

        sendCommand("btn15ml.val=0");
        sendCommand("btn10ml.val=0");
        sendCommand("page 5");
        Inicializacao = false;

        jaEnviadoPage5 = true; // garante que só envia uma vez
    }
}

void Envase() {

    if (StatusEmergencia == false && Inicializacao == true) { 
                
        if (Selecao15ml && !Selecao10ml) {
        tempoEnvase = Tempo15ml;
        } else if (Selecao10ml && !Selecao15ml) {
          tempoEnvase = Tempo10ml;
        } else {
          return; // Nenhuma seleção válida
        } 


        // Usa TOTAL_ESPACOS diretamente
        if (!envaseAtivo) {  
            espacoAtual = 0;  
            envaseAtivo = true;  
        }
  
        // ⚠️ O fim de curso só é usado para confirmar a posição inicial (home)
        if (!posicaoHomeConfirmada) {
            if (digitalRead(FimDeCurso) == HIGH) {  
                posicaoHomeConfirmada = true;  // Marcamos que já passamos pelo home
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
            if (flaconeteDetectado == true) {
              espacosVaziosSeguidos = 0;
                 
                if (tempoInicio == 0) {  
                    Serial.println(F("Flaconete detectado, iniciando envase..."));
                    digitalWrite(ValvulaSolenoide, LOW);
                    digitalWrite(Bomba, LOW); 
                    tempoInicio = millis();
                }
                int percentual = ((millis() - tempoInicio) * 100) / tempoEnvase;
                if (percentual > 100) percentual = 100;

                // Arredonda para múltiplos de 10
                int percentualAjustado = (percentual / 10) * 10;

                if (percentualAjustado != ultimoPercentualEnviado) {
                  ultimoPercentualEnviado = percentualAjustado;

                  char buffer[5];
                  sprintf(buffer, "%d%%", percentualAjustado);
                  Percentual.setText(buffer);


                }

                if (millis() - tempoInicio >= tempoEnvase) {
                    digitalWrite(ValvulaSolenoide, HIGH);
                    digitalWrite(Bomba, HIGH); 
                   
                    delay(200);
                    ContadorIHM++;
                    Contador.setValue(ContadorIHM);
                    Percentual.setText("0%");
                    ultimoPercentualEnviado = -1;  // Reset para o próximo envase

                    girarMotor(ParametrosFlaconete);
                    tempoInicio = 0;
                    espacoAtual++;
               
                }
            } else {  
                      espacosVaziosSeguidos++;
                      Serial.println(F("Espaço vazio detectado."));
                      Serial.print(F("Vazios seguidos: ")); Serial.println(espacosVaziosSeguidos);

                      if (espacosVaziosSeguidos >= 2) {
                          Serial.println(F("Dois flaconetes seguidos ausentes. Retornando ao home com fim de curso."));
                          retornarHome();  // Agora o retorno usa o sensor para garantir a posição

                          Percentual.setText("0%");
                          ultimoPercentualEnviado = -1;

                          Inicializacao = false;
                          envaseAtivo = false;
                          posicaoHomeConfirmada = false;
                          return;
                      }

                      girarMotor(ParametrosFlaconete);  // Avança para o próximo espaço se vazio
                      tempoInicio = 0; // Garante que não inicia envase sem flaconete
                      espacoAtual++;   // Avança para o próximo espaço
                                          
                    }
            }
        } else {  
            retornarHome();
            Inicializacao = false;
            envaseAtivo = false;
            posicaoHomeConfirmada = false;
            tempoInicio = 0;
            espacoAtual = 0;
            espacosVaziosSeguidos = 0;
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

void CallbackLigaBomba(void *ptr) {  //callback do botão btnLigaBomba

  digitalWrite(Bomba, LOW);             //LIGA BOMBA PARA LIMPEZA
  digitalWrite(ValvulaSolenoide, LOW);  //LIGA VALVULA PARA LIMPEZA
  Serial.println(F("Botão Liga Bomba pressionado"));
}

void CallbackDesligaBomba(void *ptr) {  //callback do botão btnDesligaBomba

  digitalWrite(Bomba, HIGH);             //DESLIGA BOMBA PARA LIMPEZA
  digitalWrite(ValvulaSolenoide, HIGH);  //DESLIGA VALVULA PARA LIMPEZA
  Serial.println(F("Botão Desliga Bomba pressionado"));
}

void CallbackReiniciarContador(void *ptr) { //callback do botão btnRCont

  Contador.setValue(0);
  ContadorIHM = 0;
  Contador.setValue(ContadorIHM);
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

void CallbackVerificar(void *ptr) { //callback do botão btnVerificar


  Serial.println(F("Botão Verificar pressionado"));
  //Sistema OK
  if(posicaoHomeConfirmada == true && erroLeitura == false && (distanciaLida == 85)){
    statusSistema.setPic(10); // Imagem "Sistema OK"
  }else{
    statusSistema.setPic(9); // Imagem "Sisetma desalinhado"
  }
}