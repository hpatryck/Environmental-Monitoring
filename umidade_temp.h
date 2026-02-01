#ifndef _UMIDADE_TEMP_H_
#define _UMIDADE_TEMP_H_

#include "hardware/i2c.h"
#define AHT10_ADDR 0x38 // Endereço I2C do AHT10

// Estrutura para armazenar os dados de temperatura e umidade
typedef struct {
    float temperature_celsius;
    float humidity_percent;
} aht10_data_t;

// Prototipos das funções
bool aht10_init(i2c_inst_t *i2c_port);
bool aht10_read_data(i2c_inst_t *i2c_port, aht10_data_t *sensor_data);

#endif