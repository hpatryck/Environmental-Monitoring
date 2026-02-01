#ifndef QUALIDADE_AR_H
#define QUALIDADE_AR_H

#include "hardware/adc.h"
#include <stdint.h>

// Pino ADC do MQ135 (GPIO28, ADC2)
#define MQ135_ADC_PIN 28
#define MQ135_ADC_CHANNEL 2

// Faixas de Qualidade do Ar em PPM
#define AR_LIMPO_MAX_PPM 100.0f
#define AR_MODERADO_MAX_PPM 250.0f

/**
 * @brief Inicializa o pino do MQ135 como entrada ADC.
 */
void mq135_init(void);

/**
 * @brief Lê o valor de tensão do MQ135 e converte para PPM.
 * @return O valor de PPM.
 */
float mq135_read_quality_ppm(void);

/**
 * @brief Analisa o nível de qualidade do ar em PPM e determina o seu status.
 * @param ppm O valor da qualidade do ar em PPM.
 * @param status Uma string de caracteres para armazenar o status.
 */
void mq135_analyze_ppm(float ppm, char *status);

#endif // QUALIDADE_AR_H