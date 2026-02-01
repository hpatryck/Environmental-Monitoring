#include "ruido.h"
#include "hardware/adc.h"
#include "pico/time.h"
#include <string.h>
#include <math.h> // Incluído para a função log10

// Ajuste a tensão de referência do ADC (3.3V) e a faixa de valores (4095)
#define ADC_MAX_VALUE 4095.0f
#define ADC_REF_VOLTAGE 3.3f
// Valor de referência para o cálculo de dB (pode precisar de ajuste)
#define REFERENCE_VOLTAGE 0.001f // 1mV, um valor comum para referência de dBV

void ruido_init(void) {
    adc_init();
    adc_gpio_init(MIC_PIN);
    adc_select_input(2); // ADC2, que corresponde ao GPIO28
}

uint16_t ruido_read(void) {
    // Para uma conversão mais precisa, vamos ler a amplitude do sinal
    uint16_t max_val = 0;
    uint16_t min_val = ADC_MAX_VALUE;
    
    // Leitura rápida durante um curto período (ex: 500 amostras)
    for (int i = 0; i < 500; i++) {
        uint16_t val = adc_read();
        if (val > max_val) {
            max_val = val;
        }
        if (val < min_val) {
            min_val = val;
        }
    }
    
    // Retorna o valor de pico-a-pico do ADC
    return max_val - min_val;
}

float ruido_read_db(void) {
    uint16_t raw_amplitude = ruido_read();
    
    // Converte a leitura bruta para uma tensão
    float amplitude_voltage = (raw_amplitude / ADC_MAX_VALUE) * ADC_REF_VOLTAGE;

    // Fórmula aproximada para dBV (decibéis em relação a 1V)
    // O valor de 20 é porque dBV é baseado em tensão, não em potência (que usa 10)
    // A fórmula é 20 * log10(V_medido / V_referencia)
    if (amplitude_voltage > 0) {
        return 20.0f * log10(amplitude_voltage / REFERENCE_VOLTAGE);
    }
    return 0.0f; // Retorna 0 dB se a tensão for 0
}

void ruido_analyze_db(float noise_db, char *status) {
    if (noise_db > RUIDO_MODERADO_MAX_DB) {
        strcpy(status, "ALTO");
    } else if (noise_db > RUIDO_ACEITAVEL_MAX_DB) {
        strcpy(status, "MODERADO");
    } else {
        strcpy(status, "OK");
    }
}