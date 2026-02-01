#ifndef _WEB_SERVER_H_
#define _WEB_SERVER_H_

#include "pico/cyw43_arch.h"
#include "lwip/tcp.h"
#include "dhcpserver.h"
#include "dnsserver.h"
#include "lwip/ip_addr.h"

// Estruturas de controle para o servidor
typedef struct TCP_SERVER_T_ {
    struct tcp_pcb *server_pcb;
    bool complete;
    ip_addr_t gw;
} TCP_SERVER_T;

// Protótipos das funções
void web_server_init();
void web_server_poll();
void web_server_deinit();
void update_sensor_data(float temp, float umid, float press, float lux, float air_q, float noise_level);

#endif // _WEB_SERVER_H_