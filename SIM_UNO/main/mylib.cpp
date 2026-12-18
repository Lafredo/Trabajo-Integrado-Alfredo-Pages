#include "mylib.h"
#include <math.h>

static float r0_calibrada = -1.0;

static float obtener_rs_actual(variables_t config) {
    int adc_raw = analogRead((uint8_t)config.SENSOR);

    // Arduino UNO tiene ADC de 10 bits (0-1023) y referencia nativa de 5.0V
    float v_sensor = ((float)adc_raw / 1023.0) * 5.0;

    // Filtro contra divisiones por cero o desbordamientos indeterminados
    if (v_sensor < 0.1) v_sensor = 0.1;
    if (v_sensor >= 5.0) v_sensor = 4.99;

    return RL_VALOR * ((5.0 - v_sensor) / v_sensor);
}

variables_t f_inicio(void) {
  // Carga directa de valores por defecto adaptados a Arduino UNO
  // t_cal = 180s, t_off = 900s, c_lim = 1200ppm, SENSOR = A0, ALARMA = D8, RELE = D9
  // t_cal = 5s (PRUEBA), t_off = 5s (PRUEBA)
  variables_t config = {5, 5, 1200, A0, 8, 9};

  // Inicialización de pines de hardware de Arduino UNO
  pinMode((uint8_t)config.ALARMA, OUTPUT);
  digitalWrite((uint8_t)config.ALARMA, LOW); // Apagada al principio

  pinMode((uint8_t)config.RELE, OUTPUT);
  digitalWrite((uint8_t)config.RELE, LOW);   // Apagado al principio

  pinMode((uint8_t)config.SENSOR, INPUT);

  Serial.println("Sistema iniciado con configuracion por defecto.");
  return config;
}

estados_t f_calentar(variables_t config) {
  static unsigned long t_inicio_estado = 0;
    
  if (t_inicio_estado == 0) {
      t_inicio_estado = millis();
      digitalWrite((uint8_t)config.RELE, HIGH); // Prende el RELE encendiendo el MQ135
      Serial.println("[ESTADO ON] Precalentando MQ-135...");
  }

  int tiempo_transcurrido = (int)((millis() - t_inicio_estado) / 1000UL);

  // Muestreo constante para estabilizar R0
  float rs = obtener_rs_actual(config);
  r0_calibrada = rs / FACTOR_AIRE_LIMPIO;

  if (tiempo_transcurrido < config.t_cal) {
    return ON;
  } 
  else {
    Serial.print("[ON -> SENSING] Calibracion lista. R0 = ");
    Serial.println(r0_calibrada);
    t_inicio_estado = 0; // Se reinicia para la proxima entrada futura al estado
    return SENSING;
  }
}

estados_t f_sensado(variables_t config) {
  static unsigned long ultimo_muestreo = 0;
  unsigned long t_actual = millis();

  // Muestreo por segundo (1000 ms) no bloqueante
  if ((t_actual - ultimo_muestreo) >= 1000UL || ultimo_muestreo == 0) {
    float rs = obtener_rs_actual(config);
    if (r0_calibrada <= 0) r0_calibrada = 1.0;
    
    float ratio = rs / r0_calibrada;
    int ppm_local = (int)(CURVA_A * pow(ratio, CURVA_B));
    
    Serial.print("[SENSING] CO2: ");
    Serial.print(ppm_local);
    Serial.println(" ppm");

    ultimo_muestreo = t_actual;

    // Evaluacion de la condicion limite de CO2
    if (ppm_local > config.c_lim) {
      Serial.println("[SENSING -> ALARM] Limite excedido!");
      ultimo_muestreo = 0;
      return ALARM;
    }
  }

  return SENSING;
}

estados_t f_alarmado(variables_t config) {
  static unsigned long t_inicio_estado = 0;
  
  if (t_inicio_estado == 0) {
    t_inicio_estado = millis();
    digitalWrite((uint8_t)config.ALARMA, HIGH); // Prende el buzzer
    digitalWrite((uint8_t)config.RELE, LOW);    // Apaga el MQ135 -> Estado de reposo
    Serial.println("[ESTADO ALARM] Alarma activa. Sensor apagado.");
  }

  int tiempo_transcurrido = (int)((millis() - t_inicio_estado) / 1000UL);

  if (tiempo_transcurrido < config.t_off) {
    return ALARM; // Retorna manteniendo el buzzer encendido
  } 
  else {
    digitalWrite((uint8_t)config.ALARMA, LOW); // Apaga el buzzer
    Serial.println("[ALARM -> ON] Ventilacion finalizada. Reiniciando ciclo.");
    t_inicio_estado = 0; // Se reinicia el cronometro estatico
    return ON;
  }
}