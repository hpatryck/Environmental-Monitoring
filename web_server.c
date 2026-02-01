#include "web_server.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "lwip/pbuf.h"
#include "lwip/ip_addr.h"
#include "ruido.h"
#include "qualidade_ar.h"
#include "luminosidade.h"
#include "pressao.h"
#include "umidade_temp.h"

// Definição de constantes
#define TCP_PORT 80
#define DEBUG_printf printf
#define HTTP_GET "GET"
#define HTTP_RESPONSE_HEADERS "HTTP/1.1 %d OK\nContent-Length: %d\nContent-Type: text/html; charset=utf-8\nConnection: close\n\n"

// Variáveis de estado para os sensores
static float temp_c = 0.0f;
static float umid_pc = 0.0f;
static float press_hpa = 0.0f;
static float lux_value = 0.0f;
static float air_quality = 0.0f;
static float noise_level_raw = 0.0f;

// Variáveis do servidor
static TCP_SERVER_T *server_state;
static dhcp_server_t dhcp_server;
static dns_server_t dns_server;
static const char *ap_name = "picow_monitoramento";
static const char *password = "password";

static char http_response[2048]; // Buffer para a resposta HTTP

// Estrutura de estado de conexão
typedef struct TCP_CONNECT_STATE_T_ {
    struct tcp_pcb *pcb;
    int sent_len;
    char headers[128];
    char result[2048];
    int header_len;
    int result_len;
    ip_addr_t *gw;
} TCP_CONNECT_STATE_T;

// Função para atualizar os dados dos sensores
void update_sensor_data(float temp, float umid, float press, float lux, float air_q, float noise_level) {
    temp_c = temp;
    umid_pc = umid;
    press_hpa = press;
    lux_value = lux;
    air_quality = air_q;
    noise_level_raw = noise_level;
}

static void create_http_response() {
    const char *alertClass = "ok";
    const char *alertMessage = "✅ Todos os dados estão normais";

    if (temp_c > 45.0) {
        alertClass = "high-temp";
        alertMessage = "🔥 ALERTA: Temperatura acima do normal!";
    } else if (air_quality > 100.0) {
        alertClass = "bad-air";
        alertMessage = "⚠ Qualidade do ar ruim!";
    } else if (noise_level_raw > 80.0) {
        alertClass = "noise";
        alertMessage = "🔊 Ruído elevado!";
    } else if (lux_value > 1000.0) {
        alertClass = "light";
        alertMessage = "🌞 Luminosidade excessiva! Possível incêndio!";
    }

    snprintf(http_response, sizeof(http_response),
        "<!DOCTYPE html>"
        "<html lang='pt-br'>"
        "<head>"
        "  <meta charset='UTF-8'>"
        "  <meta name='viewport' content='width=device-width, initial-scale=1.0'>"
        "  <meta http-equiv='refresh' content='5'>"
        "  <title>Dashboard Ambiental</title>"
        "  <style>"
        "    body { font-family: Arial, sans-serif; background: #eef2f3; margin: 0; padding: 20px; }"
        "    h1 { text-align: center; color: #333; }"
        "    .dashboard { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 15px; margin-top: 20px; }"
        "    .card { background: white; padding: 15px; border-radius: 8px; box-shadow: 0 0 10px rgba(0,0,0,0.1); text-align: center; }"
        "    .card h3 { margin: 0; font-size: 1em; color: #666; }"
        "    .card p { font-size: 1.4em; margin: 8px 0; }"
        "    .alert { margin-top: 20px; padding: 15px; border-radius: 8px; font-weight: bold; text-align: center; }"
        "    .ok { background-color: #d4edda; color: #155724; }"
        "    .high-temp { background-color: #f8d7da; color: #721c24; }"
        "    .bad-air { background-color: #fff3cd; color: #856404; }"
        "    .noise { background-color: #d1ecf1; color: #0c5460; }"
        "    .light { background-color: #ffeeba; color: #856404; }"
        "  </style>"
        "</head>"
        "<body>"
        "<h1>Estação Inteligente de Monitoramento Ambiental</h1>"
        "<div class='dashboard'>"
        "  <div class='card'><h3>🌡 Temperatura</h3><p>%.2f °C</p></div>"
        "  <div class='card'><h3>💧 Umidade</h3><p>%.2f %%</p></div>"
        "  <div class='card'><h3>📊 Pressão</h3><p>%.2f hPa</p></div>"
        "  <div class='card'><h3>🔆 Luminosidade</h3><p>%.2f lux</p></div>"
        "  <div class='card'><h3>💨 Qualidade do Ar</h3><p>%.2f ppm</p></div>"
        "  <div class='card'><h3>🔊 Ruído</h3><p>%.2f dB</p></div>"
        "</div>"
        "<div class='alert %s'>%s</div>"
        "</body>"
        "</html>\r\n",
        temp_c, umid_pc, press_hpa, lux_value, air_quality, noise_level_raw,
        alertClass, alertMessage
);
}

// Funções de controle de conexão e servidor TCP (mantidas)
static err_t tcp_close_client_connection(TCP_CONNECT_STATE_T *con_state, struct tcp_pcb *client_pcb, err_t close_err) {
    if (client_pcb) {
        assert(con_state && con_state->pcb == client_pcb);
        tcp_arg(client_pcb, NULL);
        tcp_poll(client_pcb, NULL, 0);
        tcp_sent(client_pcb, NULL);
        tcp_recv(client_pcb, NULL);
        tcp_err(client_pcb, NULL);
        err_t err = tcp_close(client_pcb);
        if (err != ERR_OK) {
            DEBUG_printf("close failed %d, calling abort\n", err);
            tcp_abort(client_pcb);
            close_err = ERR_ABRT;
        }
        if (con_state) {
            free(con_state);
        }
    }
    return close_err;
}

static void tcp_server_close(TCP_SERVER_T *state) {
    if (state->server_pcb) {
        tcp_arg(state->server_pcb, NULL);
        tcp_close(state->server_pcb);
        state->server_pcb = NULL;
    }
}

static err_t tcp_server_sent(void *arg, struct tcp_pcb *pcb, u16_t len) {
    TCP_CONNECT_STATE_T *con_state = (TCP_CONNECT_STATE_T*)arg;
    con_state->sent_len += len;
    if (con_state->sent_len >= con_state->header_len + con_state->result_len) {
        return tcp_close_client_connection(con_state, pcb, ERR_OK);
    }
    return ERR_OK;
}

static int test_server_content(const char *request, char *result, size_t max_result_len) {
    create_http_response();
    return snprintf(result, max_result_len, "%s", http_response);
}

static err_t tcp_server_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    TCP_CONNECT_STATE_T *con_state = (TCP_CONNECT_STATE_T*)arg;
    if (!p) {
        return tcp_close_client_connection(con_state, pcb, ERR_OK);
    }
    assert(con_state && con_state->pcb == pcb);
    if (p->tot_len > 0) {
        pbuf_copy_partial(p, con_state->headers, p->tot_len > sizeof(con_state->headers) - 1 ? sizeof(con_state->headers) - 1 : p->tot_len, 0);
        if (strncmp(HTTP_GET, con_state->headers, sizeof(HTTP_GET) - 1) == 0) {
            char *request = con_state->headers + sizeof(HTTP_GET);
            char *params = strchr(request, '?');
            if (params) {
                *params = 0;
            }
            con_state->result_len = test_server_content(request, con_state->result, sizeof(con_state->result));
            if (con_state->result_len > sizeof(con_state->result) - 1) {
                return tcp_close_client_connection(con_state, pcb, ERR_CLSD);
            }
            con_state->header_len = snprintf(con_state->headers, sizeof(con_state->headers), HTTP_RESPONSE_HEADERS, 200, con_state->result_len);
            if (con_state->header_len > sizeof(con_state->headers) - 1) {
                return tcp_close_client_connection(con_state, pcb, ERR_CLSD);
            }
            con_state->sent_len = 0;
            err_t err = tcp_write(pcb, con_state->headers, con_state->header_len, 0);
            if (err != ERR_OK) {
                return tcp_close_client_connection(con_state, pcb, err);
            }
            if (con_state->result_len) {
                err = tcp_write(pcb, con_state->result, con_state->result_len, 0);
                if (err != ERR_OK) {
                    return tcp_close_client_connection(con_state, pcb, err);
                }
            }
        }
        tcp_recved(pcb, p->tot_len);
    }
    pbuf_free(p);
    return ERR_OK;
}

static err_t tcp_server_poll(void *arg, struct tcp_pcb *pcb) {
    TCP_CONNECT_STATE_T *con_state = (TCP_CONNECT_STATE_T*)arg;
    return tcp_close_client_connection(con_state, pcb, ERR_OK);
}

static void tcp_server_err(void *arg, err_t err) {
    TCP_CONNECT_STATE_T *con_state = (TCP_CONNECT_STATE_T*)arg;
    if (err != ERR_ABRT) {
        tcp_close_client_connection(con_state, con_state->pcb, err);
    }
}

static err_t tcp_server_accept(void *arg, struct tcp_pcb *client_pcb, err_t err) {
    TCP_SERVER_T *state = (TCP_SERVER_T*)arg;
    if (err != ERR_OK || client_pcb == NULL) {
        return ERR_VAL;
    }
    TCP_CONNECT_STATE_T *con_state = calloc(1, sizeof(TCP_CONNECT_STATE_T));
    if (!con_state) {
        return ERR_MEM;
    }
    con_state->pcb = client_pcb;
    con_state->gw = &state->gw;
    tcp_arg(client_pcb, con_state);
    tcp_sent(client_pcb, tcp_server_sent);
    tcp_recv(client_pcb, tcp_server_recv);
    tcp_poll(client_pcb, tcp_server_poll, 5 * 2);
    tcp_err(client_pcb, tcp_server_err);
    return ERR_OK;
}

static bool tcp_server_open(void *arg) {
    TCP_SERVER_T *state = (TCP_SERVER_T*)arg;
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) {
        return false;
    }
    err_t err = tcp_bind(pcb, IP_ANY_TYPE, TCP_PORT);
    if (err) {
        tcp_close(pcb);
        return false;
    }
    state->server_pcb = tcp_listen_with_backlog(pcb, 1);
    if (!state->server_pcb) {
        if (pcb) {
            tcp_close(pcb);
        }
        return false;
    }
    tcp_arg(state->server_pcb, state);
    tcp_accept(state->server_pcb, tcp_server_accept);
    return true;
}

// Inicializa o servidor web
void web_server_init() {
    server_state = calloc(1, sizeof(TCP_SERVER_T));
    if (!server_state) {
        printf("Failed to allocate server state\n");
        return;
    }
    if (cyw43_arch_init()) {
        printf("Failed to initialize cyw43_arch\n");
        return;
    }

    cyw43_arch_enable_ap_mode("picow_monitoramento", "password", CYW43_AUTH_WPA2_AES_PSK);

    ip4_addr_t mask;
    IP4_ADDR(&mask, 255, 255, 255, 0);
    
    // Configura o IP do Gateway com a sintaxe correta
    server_state->gw.addr = ipaddr_addr("192.168.4.1");

    dhcp_server_init(&dhcp_server, &server_state->gw, &mask);
    dns_server_init(&dns_server, &server_state->gw);

    if (!tcp_server_open(server_state)) {
        printf("Failed to open server\n");
    }

    printf("Access Point '%s' is up. Connect to get sensor data.\n", "picow_monitoramento");
    // Imprime o IP usando a nova sintaxe compatível
    uint32_t ip_addr_u32 = server_state->gw.addr;
    printf("IP: %d.%d.%d.%d\n",
           (ip_addr_u32) & 0xFF,
           (ip_addr_u32 >> 8) & 0xFF,
           (ip_addr_u32 >> 16) & 0xFF,
           (ip_addr_u32 >> 24) & 0xFF);
}

// Polling do servidor web
void web_server_poll() {
    cyw43_arch_poll();
}

// Desinicializa o servidor web
void web_server_deinit() {
    tcp_server_close(server_state);
    dns_server_deinit(&dns_server);
    dhcp_server_deinit(&dhcp_server);
    cyw43_arch_deinit();
    free(server_state);
}