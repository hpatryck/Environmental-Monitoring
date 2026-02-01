#include "pressao.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"
#include <math.h>

// Endereço e coeficientes de calibração do BMP280
#define BMP280_ADDR 0x76

// Registradores importantes
#define BMP280_REG_CTRL_MEAS 0xF4
#define BMP280_REG_CONFIG 0xF5
#define BMP280_REG_CALIB_START 0x88
#define BMP280_REG_DATA_START 0xF7

// Variáveis de calibração (globais)
uint16_t dig_T1, dig_P1;
int16_t dig_T2, dig_T3, dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
int32_t t_fine; // Valor intermediário usado nas compensações

// Funções de escrita e leitura I2C
void bmp_write(i2c_inst_t *i2c_port, uint8_t reg, uint8_t val) {
    uint8_t buf[2] = {reg, val};
    i2c_write_blocking(i2c_port, BMP280_ADDR, buf, 2, false);
}

void bmp_read(i2c_inst_t *i2c_port, uint8_t reg, uint8_t *buf, uint8_t len) {
    i2c_write_blocking(i2c_port, BMP280_ADDR, &reg, 1, true);
    i2c_read_blocking(i2c_port, BMP280_ADDR, buf, len, false);
}

// Funções para ler valores de 16 bits
uint16_t read_u16(i2c_inst_t *i2c_port, uint8_t reg) {
    uint8_t buf[2];
    bmp_read(i2c_port, reg, buf, 2);
    return (buf[1] << 8) | buf[0];
}

int16_t read_s16(i2c_inst_t *i2c_port, uint8_t reg) {
    return (int16_t)read_u16(i2c_port, reg);
}

// Função para ler os coeficientes de calibração
void bmp280_read_calibration(i2c_inst_t *i2c_port) {
    dig_T1 = read_u16(i2c_port, 0x88);
    dig_T2 = read_s16(i2c_port, 0x8A);
    dig_T3 = read_s16(i2c_port, 0x8C);
    dig_P1 = read_u16(i2c_port, 0x8E);
    dig_P2 = read_s16(i2c_port, 0x90);
    dig_P3 = read_s16(i2c_port, 0x92);
    dig_P4 = read_s16(i2c_port, 0x94);
    dig_P5 = read_s16(i2c_port, 0x96);
    dig_P6 = read_s16(i2c_port, 0x98);
    dig_P7 = read_s16(i2c_port, 0x9A);
    dig_P8 = read_s16(i2c_port, 0x9C);
    dig_P9 = read_s16(i2c_port, 0x9E);
}

// Funções de compensação
int32_t bmp280_compensate_T(int32_t adc_T) {
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)dig_T1 << 1))) * ((int32_t)dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)dig_T1)) * ((adc_T >> 4) - ((int32_t)dig_T1))) >> 12) * ((int32_t)dig_T3)) >> 14;
    t_fine = var1 + var2;
    return (t_fine * 5 + 128) >> 8;
}

uint32_t bmp280_compensate_P(int32_t adc_P) {
    int64_t var1, var2, p;
    var1 = ((int64_t)t_fine) - 128000;
    var2 = var1 * var1 * (int64_t)dig_P6;
    var2 = var2 + ((var1 * (int64_t)dig_P5) << 17);
    var2 = var2 + (((int64_t)dig_P4) << 35);
    var1 = ((var1 * var1 * (int64_t)dig_P3) >> 8) + ((var1 * (int64_t)dig_P2) << 12);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dig_P1) >> 33;
    if (var1 == 0) {
        return 0; // Protege contra divisão por zero
    }
    p = 1048576 - adc_P;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = (((int64_t)dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)dig_P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (((int64_t)dig_P7) << 4);
    return (uint32_t)(p >> 8);
}

// Função de inicialização
void bmp280_init(i2c_inst_t *i2c_port) {
    bmp_write(i2c_port, 0xF4, 0x27); // ctrl_meas: oversampling x1, modo normal
    bmp_write(i2c_port, 0xF5, 0xA0); // config: tempo de espera 1000ms, filtro off
    bmp280_read_calibration(i2c_port);
}

// Função para ler os dados de temperatura e pressão
void bmp280_read_data(i2c_inst_t *i2c_port, bmp280_data_t *sensor_data) {
    uint8_t data[6];

    bmp_read(i2c_port, 0xF7, data, 6);

    int32_t adc_P = (data[0] << 12) | (data[1] << 4) | (data[2] >> 4);
    int32_t adc_T = (data[3] << 12) | (data[4] << 4) | (data[5] >> 4);

    int32_t temp_compensated = bmp280_compensate_T(adc_T);
    uint32_t press_compensated = bmp280_compensate_P(adc_P);

    sensor_data->temperature_celsius = temp_compensated / 100.0f;
    sensor_data->pressure_hpa = press_compensated / 100.0f;
}
