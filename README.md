# SEL0337 — Projetos em Sistemas Embarcados
## Prática 6: Introdução aos Sistemas Operacionais de Tempo Real (RTOS)

**Integrantes:**
- Felipe Assis Bernardes Falvo — Nº USP: 15004433
- Kayke Malaquias Gregorio — Nº USP: 15651561

---

## 1. Introdução

A Prática 6 usou o FreeRTOS no ESP32 para trabalhar com um sistema operacional de tempo real (RTOS). Ao contrário de sistemas comuns como o Linux, que dividem o tempo entre vários programas sem garantir prazos exatos, o RTOS deixa definir a prioridade de cada tarefa (task) para que as mais importantes rodem na hora certa.


- **Checkpoint 1: Familiarização com FreeRTOS**
  - **Bibliotecas:** `freertos/FreeRTOS.h`, `freertos/task.h`
  - **Ideia:** criação de tasks com `xTaskCreatePinnedToCore`, passagem de parâmetros para uma task, definição de prioridades e alocação de cada task em um núcleo distinto da ESP32, além de testes de suspensão/retomada de task com o `TaskHandle_t`.

- **Checkpoint 2: Processamento multitarefa e multinúcleo com RTOS e ESP32**
  - **Bibliotecas:** `freertos/FreeRTOS.h`, `freertos/task.h`, `freertos/semphr.h`
  - **Ideia:** aplicação de monitoramento de distância com sensor ultrassônico, dividida em duas tasks (leitura do sensor e envio ao serial) com prioridades diferentes, alocadas em núcleos diferentes e sincronizadas por mutex.

---

## 2. Materiais

**Materiais:** placa ESP32, sensor ultrassônico HC-SR04, LED, jumpers.

**Mapeamento de Pinos:**

- **Checkpoint 1:**
  - **LED:** GPIO 2 (led da placa)

- **Checkpoint 2:**
  - **HC-SR04 — Trigger:** GPIO 5
  - **HC-SR04 — Echo:** GPIO 18
  - **LED:** GPIO 2

---

## 3. Checkpoint 1: Familiarização com FreeRTOS

### 3.1 Objetivo

Testar o funcionamento básico de *tasks* no FreeRTOS com o ESP32:

- Criar duas tasks com prioridades diferentes
- Colocar cada uma em um núcleo diferente do ESP32
- Usar o `TaskHandle_t` para que uma task pause (`vTaskSuspend`) e volte a rodar (`vTaskResume`) a outra.

### 3.2 Funcionamento

- **`vTaskBlink` (núcleo 0, prioridade 1):** recebe o número do pino do LED como parâmetro (`pvParameters`) e inverte seu estado a cada 200 ms.
- **`vTaskContador` (núcleo 1, prioridade 2):** envia uma contagem a cada 1 segundo. Ao atingir a contagem 10, suspende a `Task_Blink` (`vTaskSuspend`); ao atingir 15, volta (`vTaskResume`).
- `xPortGetCoreID()` é usado para confirmar, em qual núcleo cada task está funcionando.

```cpp
xTaskCreatePinnedToCore(
  vTaskBlink,
  "Task_Blink",
  2048,
  (void *)LED_PIN,
  1,
  &task1Handle,
  0
);

xTaskCreatePinnedToCore(
  vTaskContador,
  "Task_Contador",
  2048,
  NULL,
  2,
  &task2Handle,
  1
);
```

```cpp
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
```

**Vídeo de comprovação:** [`video_check1.mp4`](Pratica6_checkpoint1/video_check1.mp4). O vídeo mostra o led piscando a cada 200 ms (Task_Blink no núcleo 0) e a contagem sendo mostrada no serial a cada 1 s (Task_Contador no núcleo 1), incluindo o momento em que a Task_Blink é suspensa na contagem 10 e retomada na contagem 15.

---

## 4. Checkpoint 2: Sistema de monitoramento de distância com RTOS

### 4.1 Objetivo

Criar um sistema no ESP32 usando FreeRTOS dividido em duas tasks:

- **Task 1 (Sensor):** Le a distância do HC-SR04 e acende um led se houver obstáculo próximo
- **Task 2 (Serial):** Mostra os dados de distância no serial.

As duas tasks funcionam em núcleos separados do ESP32 e usam um mutex para compartilhar as informações.

### 4.2 Arquitetura de tasks

* **`taskSensor` (Núcleo 1, Prioridade 3 - Alta):** Responsável por enviar o pulso de disparo, ler o retorno do HC-SR04, calcular a distância, acender o led e atualizar as variaveis compartilhadas.
* **`taskSerial` (Núcleo 0, Prioridade 1 - Baixa):** A cada 500 ms, le as variais compartilhadas e exibe no serial a distância atual, a mínima, a máxima e o estado.

**Justificativa das prioridades:** A `taskSensor` tem prioridade mais alta porque a leitura do sensor depende do tempo (o pulso e o cálculo precisam rodar a cada 100 ms para não perder as distâncias extremas nem atrasar o LED). Já a `taskSerial` apenas mostra as informações na tela, sendo uma tarefa menos importante que pode rodar em segundo plano e com um intervalo maior.

### 4.3 Leitura do sensor e cálculo da distância

```cpp
void taskSensor(void *p) {
  while (1) {
    digitalWrite(TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG, LOW);

    unsigned long dur = pulseIn(ECHO, HIGH, 30000);

    if (dur > 0) {
      float d = (dur * 0.0343f) / 2.0f;
      bool perigo = (d < 20.0f);
      digitalWrite(LED, perigo);

      if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        distAtual = d;
        alerta = perigo;
        if (d < distMin) distMin = d;
        if (d > distMax) distMax = d;
        novaLeitura = true;
        xSemaphoreGive(mutex);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
```

- A distância é obtida a partir da duração do pulso de echo, usando a velocidade do som (0,0343 cm/µs), dividida por 2 (ida e volta)
- Se a distância for menor que 20 cm, o led é aceso
- As variáveis compartilhadas (`distAtual`, `alerta`, `distMin`, `distMax`, `novaLeitura`) só são atualizadas dentro da seção pelo mutex.

### 4.4 Sincronização com mutex e condição de corrida

Como `taskSensor` e `taskSerial` rodam em núcleos diferentes e acessam as mesmas variaveis globais ao mesmo tempo (uma escrevendo, a outra lendo), existe risco, por exemplo, a `taskSerial` ler a distância no meio de uma atualização e obter um valor errado. Para evitar isso, foi utilizado um mutex (`SemaphoreHandle_t`):

```cpp
mutex = xSemaphoreCreateMutex();
```

```cpp
void taskSerial(void *p) {
  while (1) {
    vTaskDelay(pdMS_TO_TICKS(500));

    float d, dMin, dMax;
    bool al, ok = false;

    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      ok = novaLeitura;
      d = distAtual;
      dMin = distMin;
      dMax = distMax;
      al = alerta;
      novaLeitura = false;
      xSemaphoreGive(mutex);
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
```

O `xSemaphoreTake` com tempo limite (*timeout*) garante a exclusão mútua, no qual enquanto uma task está alterando ou lendo as variaveis protegidas (entre o `xSemaphoreTake` e o `xSemaphoreGive`), a outra task fica impedida de mexer nelas, evitando dados corrompidos ou leituras erradas.

### 4.5 Alocação multinúcleo

```cpp
xTaskCreatePinnedToCore(taskSensor, "Sensor", 4096, NULL, 3, NULL, 1);
xTaskCreatePinnedToCore(taskSerial, "Serial", 4096, NULL, 1, NULL, 0);
```

A taskSensor roda no núcleo 1 e a taskSerial no núcleo 0. Assim, o ESP32 consegue executar as duas ao mesmo tempo de verdade (paralelismo real), em vez de ficar dividindo a atenção de um único núcleo entre elas.

## 4.6 Diagrama e Conexões do Circuito

O circuito foi montado ligando o sensor ultrassônico HC-SR04 e o led aos pinos GPIO do ESP32:

* HC-SR04 Trigger: Conectado ao pino GPIO 5 (Saída Digital).
* HC-SR04 Echo: Conectado ao pino GPIO 18 (Entrada Digital).
* LED: Conectado ao pino GPIO 2.

<p align="center">
  <img src="Pratica6_checkpoint2/diagrama_circuito.png" width="600"><br>
  <sub>Diagrama de conexão entre ESP32, HC-SR04 e LED de alerta</sub>
</p>

### Funcionamento do Hardware

O pino GPIO 5 envia o pulso de disparo para o sensor. O tempo de retorno do eco é medido pelo pino GPIO 18 para calcular a distância em centímetros. Quando a distância lida for inferior a 20 cm, a `taskSensor` aciona o nível alto no pino GPIO 2, acendendo o led.

### 4.7 Montagem e vídeos de comprovação

**Vídeos de comprovação:**
- [`video_check2_1.mp4`](Pratica6_checkpoint2/video_check2_1.mp4) funcionamento normal, no qual tem a leitura contínua da distância no serial, com distância mínima e máxima sendo atualizadas.
- [`video_check2_2.mp4`](Pratica6_checkpoint2/video_check2_2.mp4) acionamento do alerta, no qual ao aproximar um objeto a menos de 20 cm do sensor, o LED acende e o serial envia "Alerta: ATIVO (<20cm)".

---

## 5. RTOS (FreeRTOS) vs. processos e threads no Linux

- **Escalonamento:** no Linux, o sistema divide o tempo da CPU entre os processos/threads sem se preocupar com prazos, no qual o importante é que todos funcionem, mesmo que às vezes um demore mais que o outro. Já o FreeRTOS funciona de um jeito mais rígido, no qual a task de prioridade mais alta sempre executa primeiro, então dá pra confiar que uma tarefa importante não vai esperar demais, por isso ele é usado em sistemas de tempo real.

- **Peso das tarefas:** uma task do FreeRTOS é bem mais leve que um processo do Linux, visto que no Linux, cada processo tem sua própria área de memória isolada, o que gasta mais recursos. No microcontrolador, na ESP32 nesse caso, isso nem existe, então as tasks são mais parecidas com threads simples, ocupando pouca memória e trocando de uma pra outra mais rápido.

- **Memória compartilhada:** tanto as tasks do FreeRTOS quanto as threads do Linux compartilham a mesma memória. Isso é prático, mas também perigoso, visto que se duas tasks mexerem na mesma variável ao mesmo tempo, pode dar erro, por isso que decidimos usar o mutex no projeto, que tem a mesma ideia do `threading.Lock()` do Python, só que para o FreeRTOS.

- **Pra que serve cada um:** o Linux (como na Raspberry Pi) é feito pra coisas de alto nível, como interface e processar dados, onde não tem problema se demorar um pouquinho mais às vezes. Já o FreeRTOS na ESP32 é feito pra controlar hardware, onde um atraso pode causar erro de verdade, como perder a leitura de algum sensor por exemplo.
---

## 6. Conceitos de FreeRTOS

- **Task (Tarefa):** É a unidade básica de execução no FreeRTOS. Funciona de forma parecida com uma thread, possuindo seu próprio contexto e espaço de memória (pilha), mas de forma mais leve.
- **Prioridade:** Cada task recebe um nível de prioridade. O escalonador do RTOS monitora o sistema e garante que a task pronta de maior prioridade seja executada primeiro pelo processador.
- **Multinúcleo (`xTaskCreatePinnedToCore`):** Função específica do FreeRTOS para a ESP32 que permite fixar uma task em um núcleo (Core 0 ou Core 1). Isso permite que duas tarefas rodem ao mesmo tempo em paralelismo.
- **Mutex:** Usado para proteger dados e variaveis compartilhadas. Ele garante que apenas uma task acesse uma região do código por vez, evitando que os dados sejam corrompidos.
- **Prevenção de Deadlock e Inversão de Prioridade:** Riscos de travamento em sistemas multitarefa quando as tasks disputam recursos podem ser evitados, definindo um tempo (timeout) na obtenção do mutex com `xSemaphoreTake` e ao manter as seções importatnes protegidas
- **Gerenciamento de Tasks (`vTaskSuspend` / `vTaskResume`):** Mecanismo de controle que utiliza o identificador da tarefa (`TaskHandle_t`) para pausar temporariamente (`vTaskSuspend`) a execução de uma task e depois voltar ela (`vTaskResume`) a partir de outra tarefa quando necessário.

---

### Arquivos dos Checkpoints

- **Checkpoint 1 — Blink + contador com prioridades e núcleos:** [`check1.ino`](Pratica6_checkpoint1/check1.ino)
- **Checkpoint 2 — Sensor ultrassônico + LED de alerta com mutex:** [`check2.ino`](Pratica6_checkpoint2/check2.ino)
