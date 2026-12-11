#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>


#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);


const int pinX = 4;
const int pinY = 5;
const int sdaPin = 8;
const int sclPin = 9;


#define TAMANO_BLOQUE 4
#define MAX_X (SCREEN_WIDTH / TAMANO_BLOQUE) - 1
#define MAX_Y (SCREEN_HEIGHT / TAMANO_BLOQUE) - 1

typedef enum { ARRIBA, ABAJO, IZQUIERDA, DERECHA, NINGUNA } Direccion;

typedef struct NodoSerpiente {
  int x;
  int y;
  struct NodoSerpiente* siguiente;
} NodoSerpiente;


NodoSerpiente* cabeza = NULL;
int comidaX = 0;
int comidaY = 0;
bool juegoTerminado = false;


QueueHandle_t colaDireccion;
SemaphoreHandle_t mutexJuego;

void generarComida() {
  comidaX = random(0, MAX_X + 1);
  comidaY = random(0, MAX_Y + 1);
}

// =========================================================================
// TAREA 1: ENTRADA DE USUARIO (Ejes)
// =========================================================================
void TareaEntrada(void *pvParameters) {
  Direccion dirActual = DERECHA;
  Direccion nuevaDir = NINGUNA;

  while (1) {
    int valorX = analogRead(pinY); 
    int valorY = analogRead(pinX);

    // ARRIBA y ABAJO el movimiento de joystick
    if (valorY < 1000 && dirActual != ARRIBA) nuevaDir = ABAJO;
    else if (valorY > 3000 && dirActual != ABAJO) nuevaDir = ARRIBA;
    else if (valorX < 1000 && dirActual != DERECHA) nuevaDir = IZQUIERDA;
    else if (valorX > 3000 && dirActual != IZQUIERDA) nuevaDir = DERECHA;

    if (nuevaDir != NINGUNA && nuevaDir != dirActual) {
      xQueueSend(colaDireccion, &nuevaDir, (TickType_t)0);
      dirActual = nuevaDir;
      nuevaDir = NINGUNA; 
    }
    
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}
// =========================================================================
// TAREA 2: LÓGICA DEL JUEGO
// =========================================================================
void TareaLogica(void *pvParameters) {
  Direccion dirMovimiento = DERECHA;

  cabeza = (NodoSerpiente*)pvPortMalloc(sizeof(NodoSerpiente));
  cabeza->x = 5;
  cabeza->y = 5;
  cabeza->siguiente = NULL;
  generarComida();

  while (1) {
    if (!juegoTerminado) {
      Direccion dirRecibida;
      if (xQueueReceive(colaDireccion, &dirRecibida, 0) == pdPASS) {
        dirMovimiento = dirRecibida;
      }

      if (xSemaphoreTake(mutexJuego, portMAX_DELAY) == pdTRUE) {
        
        int sigX = cabeza->x;
        int sigY = cabeza->y;

        if (dirMovimiento == ARRIBA) sigY--;
        else if (dirMovimiento == ABAJO) sigY++;
        else if (dirMovimiento == IZQUIERDA) sigX--;
        else if (dirMovimiento == DERECHA) sigX++;

        if (sigX < 0 || sigX > MAX_X || sigY < 0 || sigY > MAX_Y) {
          juegoTerminado = true;
        } else {
          NodoSerpiente* tempCheck = cabeza;
          while (tempCheck != NULL) {
            if (tempCheck->x == sigX && tempCheck->y == sigY) {
              juegoTerminado = true;
              break;
            }
            tempCheck = tempCheck->siguiente;
          }
        }

        if (!juegoTerminado) {
          NodoSerpiente* nuevaCabeza = (NodoSerpiente*)pvPortMalloc(sizeof(NodoSerpiente));
          nuevaCabeza->x = sigX;
          nuevaCabeza->y = sigY;
          nuevaCabeza->siguiente = cabeza;
          cabeza = nuevaCabeza;

          if (sigX == comidaX && sigY == comidaY) {
            generarComida(); 
          } else {
            NodoSerpiente* temp = cabeza;
            while (temp->siguiente != NULL && temp->siguiente->siguiente != NULL) {
              temp = temp->siguiente;
            }
            if (temp->siguiente != NULL) {
              vPortFree(temp->siguiente); 
              temp->siguiente = NULL;
            }
          }
        }
        xSemaphoreGive(mutexJuego); 
      }
    } else {
      vTaskDelay(pdMS_TO_TICKS(3000));
      
      if (xSemaphoreTake(mutexJuego, portMAX_DELAY) == pdTRUE) {
        NodoSerpiente* actual = cabeza;
        while (actual != NULL) {
          NodoSerpiente* aBorrar = actual;
          actual = actual->siguiente;
          vPortFree(aBorrar);
        }
        
        cabeza = (NodoSerpiente*)pvPortMalloc(sizeof(NodoSerpiente));
        cabeza->x = 5;
        cabeza->y = 5;
        cabeza->siguiente = NULL;
        dirMovimiento = DERECHA;
        generarComida();
        juegoTerminado = false;
        
        xSemaphoreGive(mutexJuego);
      }
    }
    
    // Velocidad lenta de 250 ms
    vTaskDelay(pdMS_TO_TICKS(250)); 
  }
}

// =========================================================================
// TAREA 3: DIBUJO EN PANTALLA
// =========================================================================
void TareaPantalla(void *pvParameters) {
  while (1) {
    if (xSemaphoreTake(mutexJuego, portMAX_DELAY) == pdTRUE) {
      display.clearDisplay();
      
      if (juegoTerminado) {
        display.setTextSize(2);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(10, 20);
        display.println(F("GAME OVER"));
      } else {
        display.fillRect(comidaX * TAMANO_BLOQUE, comidaY * TAMANO_BLOQUE, TAMANO_BLOQUE, TAMANO_BLOQUE, SSD1306_WHITE);
        
        NodoSerpiente* actual = cabeza;
        while (actual != NULL) {
          display.fillRect(actual->x * TAMANO_BLOQUE, actual->y * TAMANO_BLOQUE, TAMANO_BLOQUE, TAMANO_BLOQUE, SSD1306_WHITE);
          actual = actual->siguiente;
        }
      }
      
      display.display();
      xSemaphoreGive(mutexJuego);
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// =========================================================================
// CONFIGURACIÓN INICIAL (Setup)
// =========================================================================
void setup() {
  Serial.begin(115200);

  Wire.begin(sdaPin, sclPin);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("Fallo al iniciar OLED"));
    for(;;);
  }
  display.clearDisplay();
  display.display();

  mutexJuego = xSemaphoreCreateMutex();
  colaDireccion = xQueueCreate(5, sizeof(Direccion));

  if (mutexJuego != NULL && colaDireccion != NULL) {
    xTaskCreate(TareaEntrada, "Entrada", 2048, NULL, 3, NULL);
    xTaskCreate(TareaLogica, "Logica", 4096, NULL, 2, NULL);
    xTaskCreate(TareaPantalla, "Pantalla", 4096, NULL, 1, NULL);
  }
}

void loop() {
  vTaskDelete(NULL);
}