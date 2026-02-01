#ifndef _PRESSAO_H_
#define _PRESSAO_H_

#include "hardware/i2c.h"

// Estrutura para armazenar os dados de temperatura e pressão
typedef struct {
    float temperature_celsius;
    float pressure_hpa;
} bmp280_data_t;

// Protótipos das funções
void bmp280_init(i2c_inst_t *i2c_port);
void bmp280_read_data(i2c_inst_t *i2c_port, bmp280_data_t *sensor_data);

#endif