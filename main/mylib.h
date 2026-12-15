#ifndef MY_LIB
#define MY_LIB
#include <stdio.h>

//Estados.
typedef enum {
  ON = 0,
  SENSING = 1,
  ALARM = 2
}estados_t;

typedef struct {
  int t_cal;     //Tiempo calibracion.
  int t_off;    //Tiempo off.
  int c_lim;   //Limite de CO2.
  char SENSOR; //PIN ADC.
  char ALARMA; //PIN OUTPUT.
  char RELE; //PIN OUTPUT.
}variables_t;

#define RL_VALOR            1.0 //Resistencia fisica del MQ135
#define FACTOR_AIRE_LIMPIO  3.6
#define CURVA_A             110.47
#define CURVA_B             -2.862

//Prototipos de las funciones de estado.
variables_t f_inicio(void);
estados_t f_calentar(variables_t config);
estados_t f_sensado(variables_t config);
estados_t f_alarmado(variables_t config);

#endif // MY_LIB
