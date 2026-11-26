#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

//definindo os pinos
#define TRIG 5
#define ECHO 18
#define LED 2

SemaphoreHandle_t mutex;

//variaveis entre as tarefas
float distAtual = 0, distMin = 999, distMax = 0;
bool alerta = false, novaLeitura = false;

//leitura do sensor ultrassônico e controle led
void taskSensor(void *p) {
  while (1) {
    //pulso a cada 10 microssegundos
    digitalWrite(TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG, LOW);

    //duração do pulso do echo
    unsigned long dur = pulseIn(ECHO, HIGH, 30000);

    //caso tenha tido leitura
    if (dur > 0) {
      float d = (dur * 0.0343f) / 2.0f;//calcula a distancia
      bool perigo = (d < 20.0f);
      digitalWrite(LED, perigo);//atualizando o led

      if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        distAtual = d;
        alerta = perigo;
        if (d < distMin) distMin = d;
        if (d > distMax) distMax = d;
        novaLeitura = true;
        xSemaphoreGive(mutex);//libera o mutex
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));//atraso de 100 ms
  }
}


//enviando para o serial
void taskSerial(void *p) {
  while (1) {
    //500ms cada serial
    vTaskDelay(pdMS_TO_TICKS(500));

    //variaveis locais
    float d, dMin, dMax;
    bool al, ok = false;

    //mutex para leitura das variais globais
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      ok = novaLeitura;
      d = distAtual;
      dMin = distMin;
      dMax = distMax;
      al = alerta;
      novaLeitura = false;
      xSemaphoreGive(mutex);//liberando mutex
    }

    if (ok) {
      Serial.printf(
        "[Core %d] Dist: %6.2f cm | Min: %6.2f cm | Max: %6.2f cm | Alerta: %s\n",
        xPortGetCoreID(), d, dMin, dMax, al ? "ATIVO (<20cm)" : "NORMAL"
      );
    } else {
      Serial.printf("[Core %d] Aguardando leitura valida do HC-SR04...\n", xPortGetCoreID());
    }
  }
}

void setup() {
  //iniciando serial
  Serial.begin(115200);
  //configurando pino
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(LED, OUTPUT);

  mutex = xSemaphoreCreateMutex();

  //task do sensor com prioridade 3
  xTaskCreatePinnedToCore(taskSensor, "Sensor", 4096, NULL, 3, NULL, 1);
  xTaskCreatePinnedToCore(taskSerial, "Serial", 4096, NULL, 1, NULL, 0);

  Serial.println("Sistema RTOS + HC-SR04 iniciado com sucesso!");
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
