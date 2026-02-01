#ifndef RUIDO_H
#define RUIDO_H

#include <stdint.h>

// Pino do microfone (ADC2, que corresponde ao GPIO28)
#define MIC_PIN 28

// Faixas de Ruído (valores ajustáveis)
// Estes valores serão para o dB agora
#define RUIDO_ACEITAVEL_MAX_DB 60.0f  // Ex: 60 dB
#define RUIDO_MODERADO_MAX_DB 80.0f   // Ex: 80 dB

/**
 * @brief Inicializa o pino do microfone como uma entrada ADC.
 */
void ruido_init(void);

/**
 * @brief Realiza a leitura do nível de ruído no microfone.
 * @return O valor bruto lido do ADC (0-4095).
 */
uint16_t ruido_read(void);

/**
 * @brief Lê e converte a leitura do ADC para decibéis (dB).
 * @return O valor aproximado de ruído em decibéis.
 */
float ruido_read_db(void);

/**
 * @brief Analisa o nível de ruído lido (em dB) e determina o seu status.
 * @param noise_db O valor de ruído em decibéis.
 * @param status Uma string de caracteres para armazenar o status.
 */
void ruido_analyze_db(float noise_db, char *status);

#endif