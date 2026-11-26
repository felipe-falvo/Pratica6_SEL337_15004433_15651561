#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LED_PIN 2//led interno

//taks
TaskHandle_t task1Handle = NULL;
TaskHandle_t task2Handle = NULL;

void vTaskBlink(void *pvParameters);
void vTaskContador(void *pvParameters);

void setup() {
  Serial.begin(115200);
  delay(1000);

  //piscando led core 0
  xTaskCreatePinnedToCore(
    vTaskBlink,//funcao
    "Task_Blink",//nome
    2048,//pilha em bytes
    (void *)LED_PIN,//parametro para a task
    1,//prioridade baixa
    &task1Handle,//suspender ou retomar
    0//nucleo 0 
  );

  //contador no serial core 1
  xTaskCreatePinnedToCore(
    vTaskContador,//funcao
    "Task_Contador",//nome
    2048,//pilha em bytes
    NULL,//não tem parametros
    2,//prioridade 2, maior que a anterior
    &task2Handle,//task
    1//nucleo 1
  );
}

void loop() {
  //liberando a CPU enquanto a task está funcionando
  vTaskDelay(pdMS_TO_TICKS(3000));
}

//invertendo o estado do led
void vTaskBlink(void *pvParameters) {
  int pin = (int)pvParameters;
  pinMode(pin, OUTPUT);

  while (1) {
    digitalWrite(pin, !digitalRead(pin));//! serve para inverter
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}
//conta a cada 1segundo
void vTaskContador(void *pvParameters) {
  int cont = 0;

  while (1) {
    Serial.printf("Task 2 (Core %d) - Contagem: %d\n", xPortGetCoreID(), cont);

    if (cont == 10) {
      Serial.println("Suspendendo Task 1");
      vTaskSuspend(task1Handle);
    } else if (cont == 15) {
      Serial.println("Retomando Task 1");
      vTaskResume(task1Handle);
    }

    cont++;
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
