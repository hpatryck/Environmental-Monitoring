#include "luminosidade.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

// Endereço I2C do BH1750
#define BH1750_ADDR 0x23
// Comandos
#define BH1750_POWER_ON 0x01
#define BH1750_START_MEASUREMENT 0x10 // Modo de alta resolução (1 lx)

/**
 * @brief Inicializa o sensor BH1750.
 * @param i2c_port Ponteiro para a porta I2C.
 */
void bh1750_init(i2c_inst_t *i2c_port) {

    uint8_t power_on[] = {BH1750_POWER_ON};
    i2c_write_blocking(i2c_port, BH1750_ADDR, power_on, 1, false);

    sleep_ms(10); // Pequeno atraso para estabilização

    uint8_t start_measurement[] = {BH1750_START_MEASUREMENT};
    i2c_write_blocking(i2c_port, BH1750_ADDR, start_measurement, 1, false);
}

/**
 * @brief Lê a luminosidade do sensor BH1750.
 * @param i2c_port Ponteiro para a porta I2C.
 * @return O valor da luminosidade em Lux, ou -1.0f em caso de falha.
 */
float bh1750_read_lux(i2c_inst_t *i2c_port) {
    uint8_t data[2];
    
    int ret = i2c_read_blocking(i2c_port, BH1750_ADDR, data, 2, false);
    if (ret != 2) {
        return -1.0f; // Retorna erro
    }
    uint16_t raw_value = (data[0] << 8) | data[1];

    float lux = (float)raw_value / 1.2f;

    return lux;
}