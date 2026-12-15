#include "mylib.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
#include "esp_spiffs.h"

static adc_oneshot_unit_handle_t adc1_handle;
static float r0_calibrada = -1.0;

static float obtener_rs_actual(variables_t config) {
    int adc_raw = 0;
    adc_oneshot_read(adc1_handle, (adc_channel_t)config.SENSOR, &adc_raw);

    float v_out = ((float)adc_raw / 4095.0) * 3.3;
    float v_sensor = v_out * ((4.7 + 10.0) / 10.0); //Compensación por divisor externo.

    //Filtro contra divisiones por cero o desbordamientos indeterminados.
    if (v_sensor < 0.1) v_sensor = 0.1;
    if (v_sensor >= 5.0) v_sensor = 4.99;

    return RL_VALOR * ((5.0 - v_sensor) / v_sensor);
}

variables_t f_inicio(void){
  FILE *fp;
  variables_t config = {180, 900, 1200, 6, 25, 26}; //Valores por defecto si falla la apertura de archivo.
  int temp_sensor = 0, temp_alarma = 0, temp_rele = 0;

  esp_vfs_spiffs_conf_t conf_spiffs = {
      .base_path = "/spiffs",
      .partition_label = "storage",
      .max_files = 5,
      .format_if_mount_failed = true
  };
  esp_vfs_spiffs_register(&conf_spiffs);

  if((fp = fopen("/spiffs/config.conf","r")) == NULL){
    printf("No se pudo abrir el archivo, usando valores por defecto");
  }
  else {
    if (fscanf(fp, " t_cal = %d", &config.t_cal) != 1 || fscanf(fp, " t_off = %d", &config.t_off) != 1 ||
      fscanf(fp, " c_lim = %d", &config.c_lim) != 1 || fscanf(fp, " SENSOR = %d", &temp_sensor) != 1 ||
      fscanf(fp, " ALARMA = %d", &temp_alarma) != 1 || fscanf(fp, " RELE = %d", &temp_rele) != 1 ){

      printf("Error al leer la configuracion\n");
    }
    else {
      config.SENSOR = (char)temp_sensor;
      config.ALARMA = (char)temp_alarma;
      config.RELE   = (char)temp_rele;
    }

    fclose(fp);
  }

  gpio_reset_pin((gpio_num_t)config.ALARMA);
  gpio_set_direction((gpio_num_t)config.ALARMA, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)config.ALARMA, 0); //Apagada al principio.

  gpio_reset_pin((gpio_num_t)config.RELE);
  gpio_set_direction((gpio_num_t)config.RELE, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)config.RELE, 0); //Apagado al principio.


  adc_oneshot_unit_init_cfg_t init_config1 = { .unit_id = ADC_UNIT_1 };
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));

  adc_oneshot_chan_cfg_t adc_config = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, (adc_channel_t)config.SENSOR, &adc_config));

  return config;
} // lee el archivo de configuración y carga las variables en config.

estados_t f_calentar(variables_t config){
  static int64_t t_inicio_estado = 0;
    
  if (t_inicio_estado == 0) {
      t_inicio_estado = esp_timer_get_time();
      gpio_set_level((gpio_num_t)config.RELE, 1); //Prende el RELE encendiendo el MQ135.
      //Inicia el precalentamiento.
  }

  int tiempo_transcurrido = (int)((esp_timer_get_time() - t_inicio_estado) / 1000000);

  // Muestreo constante para estabilizar R0
  float rs = obtener_rs_actual(config);
  r0_calibrada = rs / FACTOR_AIRE_LIMPIO;

  if (tiempo_transcurrido < config.t_cal) {
    return ON;
  } 
  else {
    //Fin de calibración.
    t_inicio_estado = 0; //Se reinicia para la próxima entrada futura al estado.
    return SENSING;
  }
}//Precalienta el sensor mientras t<t_cal y devuelve el siguiente estado SENSING.

estados_t f_sensado(variables_t config){
  static int64_t ultimo_muestreo = 0;
  int64_t t_actual = esp_timer_get_time();

  //Muestreo por segundo no bloqueante.
  if ((t_actual - ultimo_muestreo) >= 1000000 || ultimo_muestreo == 0) {
    float rs = obtener_rs_actual(config);
    if (r0_calibrada <= 0) r0_calibrada = 1.0;
    
    float ratio = rs / r0_calibrada;
    int ppm_local = (int)(CURVA_A * pow(ratio, CURVA_B));
    
    ultimo_muestreo = t_actual;

    // Evaluación de la condición limite de CO2.
    if (ppm_local > config.c_lim) {
      ultimo_muestreo = 0;
      return ALARM;
    }
  }

  return SENSING;
}//Lee el sensor mientras c<c_lim y devuelve el siguiente estado ALARM. --> NECESITA LEER PIN ADC ESP32 (Sensor CO2).

estados_t f_alarmado(variables_t config){
  static int64_t t_inicio_estado = 0;
  
  if (t_inicio_estado == 0) {
    t_inicio_estado = esp_timer_get_time();
    gpio_set_level((gpio_num_t)config.ALARMA, 1); //Prende el buzzer.
    gpio_set_level((gpio_num_t)config.RELE, 0);   // Apaga el MQ135 --> Estado de reposo.
  }

  int tiempo_transcurrido = (int)((esp_timer_get_time() - t_inicio_estado) / 1000000);

  if (tiempo_transcurrido < config.t_off) {
    return ALARM;// Retorna manteniendo el buzzer encendido.
  } 
  else {
    gpio_set_level((gpio_num_t)config.ALARMA, 0); //Apaga el buzzer.
    t_inicio_estado = 0; //Se reinicia el cronómetro estático.
    return ON;
  }
}// prende la alarma mientras t<t_off y vuelve al estado ON.