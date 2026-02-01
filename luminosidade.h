#ifndef LUMINOSIDADE_H
#define LUMINOSIDADE_H

#include "hardware/i2c.h"

void bh1750_init(i2c_inst_t *i2c_port);
float bh1750_read_lux(i2c_inst_t *i2c_port);

#endif // LUMINOSIDADE_H