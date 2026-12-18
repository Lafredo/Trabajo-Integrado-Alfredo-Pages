#include "mylib.h"

variables_t config;
estados_t estado = ON; // Primer estado
estados_t (*fsm[])(variables_t) = {f_calentar, f_sensado, f_alarmado};

void setup() {
  Serial.begin(9600); // Habilita el Virtual Terminal en Proteus
  config = f_inicio();
}

void loop() {
  estado = (*fsm[estado])(config);
}