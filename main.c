#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pico/time.h"
#include "pico/binary_info.h"
#include <string.h>

// Inclusão dos headers dos sensores
#include "umidade_temp.h"
#include "pressao.h"
#include "luminosidade.h"
#include "qualidade_ar.h"
#include "ruido.h" 
#include "web_server.h"

// Pinos e porta I2C
#define I2C_PORT i2c1
const uint I2C_SDA_PIN = 2;
const uint I2C_SCL_PIN = 3;

int main() {
    // Inicializa a comunicação serial via USB para depuração
    stdio_init_all();
    while (!stdio_usb_connected()) {
        sleep_ms(100);
    }
    sleep_ms(2000);

    // Inicializa a interface I2C com 100 kHz
    i2c_init(I2C_PORT, 100 * 1000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    // Inicializa o microfone
    printf("Inicializando microfone...\n");
    ruido_init();
    printf("Microfone inicializado com sucesso no pino 28.\n");

    // Inicialização do sensor de umidade e temperatura AHT10
    printf("Inicializando AHT10...\n");
    if (!aht10_init(I2C_PORT)) {
        printf("ERRO: Falha ao inicializar o sensor AHT10.\n");
        while (1) {
            tight_loop_contents();
        }
    }
    printf("AHT10 inicializado com sucesso.\n");

    // Inicialização do sensor de pressão BMP280
    printf("Iniciando BMP280...\n");
    bmp280_init(I2C_PORT);
    printf("BMP280 inicializado com sucesso.\n");

    // Inicialização do sensor de luminosidade BH1750
    printf("Iniciando BH1750...\n");
    bh1750_init(I2C_PORT);
    printf("BH1750 inicializado com sucesso.\n");

    // Inicialização do sensor de qualidade do ar MQ135
    printf("Iniciando MQ135...\n");
    mq135_init();
    printf("MQ135 inicializado com sucesso.\n");
    
    // Inicializa o servidor web (Access Point)
    printf("Inicializando o servidor web...\n");
    web_server_init();

    while (1) {
        // Variáveis para os dados dos sensores
        aht10_data_t aht10_data;
        bmp280_data_t bmp280_data;
        float lux;
        float quality_ppm;
        float noise_level_db;
        char noise_status[20];

        // Variáveis para as mensagens de status
        char temp_status[20];
        char umid_status[20];
        char press_status[20];
        char lux_status[20];
        char quality_status[20];

        // ------------------ Leitura e Análise dos Sensores ------------------

        // AHT10
        if (aht10_read_data(I2C_PORT, &aht10_data)) {
            // Análise da Temperatura
            if (aht10_data.temperature_celsius >= 20.0 && aht10_data.temperature_celsius <= 24.0) {
                strcpy(temp_status, "OK");
            } else if (aht10_data.temperature_celsius > 24.0) {
                strcpy(temp_status, "ALTA");
            } else {
                strcpy(temp_status, "BAIXA");
            }

            // Análise da Umidade
            if (aht10_data.humidity_percent >= 40.0 && aht10_data.humidity_percent <= 60.0) {
                strcpy(umid_status, "OK");
            } else if (aht10_data.humidity_percent > 70.0) {
                strcpy(umid_status, "ALTA");
            } else {
                strcpy(umid_status, "BAIXA");
            }
        } else {
            strcpy(temp_status, "ERRO");
            strcpy(umid_status, "ERRO");
        }

        // BMP280
        bmp280_read_data(I2C_PORT, &bmp280_data);
        // Análise da Pressão
        if (bmp280_data.pressure_hpa > 1020.0) {
            strcpy(press_status, "ALTA");
        } else if (bmp280_data.pressure_hpa < 1000.0) {
            strcpy(press_status, "BAIXA");
        } else {
            strcpy(press_status, "OK");
        }

        // BH1750
        lux = bh1750_read_lux(I2C_PORT);
        if (lux >= 0.0f) {
            if (lux > 500.0) {
                strcpy(lux_status, "MUITO CLARO");
            } else if (lux > 100.0) {
                strcpy(lux_status, "NORMAL");
            } else {
                strcpy(lux_status, "ESCURO");
            }
        } else {
            strcpy(lux_status, "ERRO");
        }

        // MQ135 (agora em PPM)
        quality_ppm = mq135_read_quality_ppm();
        mq135_analyze_ppm(quality_ppm, quality_status);

        // Sensor de Ruído
        noise_level_db = ruido_read_db();
        ruido_analyze_db(noise_level_db, noise_status);

        // ------------------ Envio dos Dados para o Servidor Web ------------------

        // Chama a função para atualizar os dados no servidor web
        update_sensor_data(aht10_data.temperature_celsius, aht10_data.humidity_percent, bmp280_data.pressure_hpa, lux, quality_ppm, noise_level_db);

        // ------------------ Impressão no Terminal ------------------

        printf("----------------------------------------\n");
        printf("AHT10 - Temp: %.2f C (%s) | Umid: %.2f %% (%s)\n", 
                 aht10_data.temperature_celsius, temp_status, aht10_data.humidity_percent, umid_status);
        printf("BMP280 - Pressao: %.2f hPa (%s)\n", 
                 bmp280_data.pressure_hpa, press_status);
        printf("BH1750 - Luminosidade: %.2f lux (%s)\n", 
                 lux, lux_status);
        printf("MQ135 - Qualidade do Ar: %.2f PPM (%s)\n", 
                 quality_ppm, quality_status);
        printf("Microfone - Ruido: %.2f dB (%s)\n", 
                 noise_level_db, noise_status);
        printf("----------------------------------------\n\n");

        web_server_poll();

        // Aguarda um tempo antes da próxima leitura e atualização
        sleep_ms(2000);
    }

    return 0;
}