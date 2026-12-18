#ifndef MY_LIB
#define MY_LIB

#include <Arduino.h>

// Estados
typedef enum {
  ON = 0,
  SENSING = 1,
  ALARM = 2
} estados_t;

typedef struct {
  int t_cal;    // Tiempo calibracion (segundos)
  int t_off;    // Tiempo off (segundos)
  int c_lim;    // Limite de CO2 (ppm)
  char SENSOR;  // PIN ADC (Arduino UNO)
  char ALARMA;  // PIN OUTPUT (Buzzer)
  char RELE;    // PIN OUTPUT (Señal hacia INPUT del Relé)
} variables_t;

#define RL_VALOR            1.0 // Resistencia fisica del MQ135 (kOhm)
#define FACTOR_AIRE_LIMPIO  3.6
#define CURVA_A             110.47
#define CURVA_B             -2.862

// Prototipos de las funciones de estado
variables_t f_inicio(void);
estados_t f_calentar(variables_t config);
estados_t f_sensado(variables_t config);
estados_t f_alarmado(variables_t config);

#endif // MY_LIB