#include "qualidade_ar.h"
#include "hardware/adc.h"
#include "pico/stdlib.h"
#include <math.h>
#include <string.h>

// Valores de calibração para o MQ135
// Pode ser necessário ajustar com base no seu sensor
#define RL_OHMS 10.0f  // Resistência de carga do sensor em kOhms
#define R0_OHMS 3.0f   // Resistência do sensor em ar limpo (kOhms)
#define A_CALIBRATION 100.0f // Parâmetro A da curva de calibração
#define B_CALIBRATION -2.5f  // Parâmetro B da curva de calibração

void mq135_init(void) {
    adc_init();
    adc_gpio_init(MQ135_ADC_PIN);
}

float mq135_read_quality_ppm(void) {
    adc_select_input(MQ135_ADC_CHANNEL);
    uint16_t raw_value = adc_read();

    // Converte o valor bruto do ADC para tensão (Volts)
    const float conversion_factor = 3.3f / (1 << 12);
    float VRL = raw_value * conversion_factor;
    
    // Calcula a resistência do sensor (RS)
    float RS = ((3.3f * RL_OHMS) / VRL) - RL_OHMS;

    // Calcula a razão RS/R0
    float RSR0 = RS / R0_OHMS;

    // Converte a razão para PPM usando a equação de potência (ppm = a * (RS/R0)^b)
    float ppm = A_CALIBRATION * pow(RSR0, B_CALIBRATION);
    
    return ppm;
}

void mq135_analyze_ppm(float ppm, char *status) {
    if (ppm > AR_MODERADO_MAX_PPM) {
        strcpy(status, "POLUÍDO");
    } else if (ppm > AR_LIMPO_MAX_PPM) {
        strcpy(status, "MODERADO");
    } else {
        strcpy(status, "BOA");
    }
}