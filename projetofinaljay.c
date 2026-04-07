#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/adc.h"
#include "hardware/i2c.h"
#include "pico/cyw43_arch.h"

//WI-FI
#define WIFI_SSID "JAYSSA MARIA"
#define WIFI_PASSWORD "JJM07042005"

//PINOS 
#define LED_PIN 25
#define ADC_PIN 26
#define BUZZER_PIN 15
#define Joystick_X_PIN 27
#define Joystick_Y_PIN 28

#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5

#define OLED_address 0x3C

//ESTADOS 
typedef enum {
    desligado,
    luz,
    alarme,
} estado_t;

estado_t estado = desligado;

//VARIÁVEIS 
volatile bool click_curto = false;
absolute_time_t tempo_inicio;
absolute_time_t tempo_fim;
float adc_value;
float joystick_x;

//OLED 
void oled_init() {
    i2c_init(i2c0, 400000);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    sleep_ms(100); // Aguarda o OLED inicializar

    oled_send_command(0xAE); // Display off
    oled_send_command(0x20); // Set memory addressing mode
    oled_send_command(0x00); // Horizontal addressing mode
    oled_send_command(0xB0); // Set page start address
    oled_send_command(0xC8); // COM output scan direction remapped
    oled_send_command(0x00); // Set low column address
    oled_send_command(0x10); // Set high column address
    oled_send_command(0x40); // Set start line address
    oled_send_command(0x81); // Set contrast
    oled_send_command(0x7F);
    oled_send_command(0xA1); // Segment remap
    oled_send_command(0xA6); // Normal display
    oled_send_command(0xA8); // Set multiplex ratio
    oled_send_command(0x3F);
    oled_send_command(0xD3); // Set display offset
    oled_send_command(0x00);
    oled_send_command(0xD5); // Set display clock divide ratio
    oled_send_command(0x80);
    oled_send_command(0xD9); // Set pre-charge period
    oled_send_command(0xF1);
    oled_send_command(0xDA); // Set COM pins hardware configuration
    oled_send_command(0x12);
    oled_send_command(0xDB); // Set VCOMH deselect level
    oled_send_command(0x40);
    oled_send_command(0x8D); // Enable charge pump regulator
    oled_send_command(0x14);
    oled_send_command(0xAF); // Display on

    oled_clear();
}

void oled_send_command(uint8_t command) {
    uint8_t buffer[2] = {0x00, command};
    i2c_write_blocking(i2c0, OLED_address, buffer, 2, false);
}

void oled_send_data(uint8_t data) {
    uint8_t buffer[2] = {0x40, data};
    i2c_write_blocking(i2c0, OLED_address, buffer, 2, false);
}

void oled_clear() {
    oled_set_cursor(0, 0);
    for (int i = 0; i < 128 * 8; i++) {
        oled_send_data(0x00);
    }
    oled_set_cursor(0, 0);
}

void oled_set_cursor(uint8_t x, uint8_t y) {
    oled_send_command(0xB0 | y); // Set page address
    oled_send_command(0x00 | (x & 0x0F)); // Set lower column address
    oled_send_command(0x10 | ((x >> 4) & 0x0F)); // Set higher column address
}

void oled_print(const char *str) {
    while (*str) {
        oled_send_data((uint8_t)*str++);
    }
}

void oled_texto(const char *texto) {
    oled_clear();
    oled_set_cursor(0, 0);
    oled_print(texto);
}

//BOTÃO
void button_callback(uint gpio, uint32_t events) {
    if (gpio == LED_PIN) {
        if (events & GPIO_IRQ_EDGE_FALL) {
            tempo_inicio = get_absolute_time();
        } else if (events & GPIO_IRQ_EDGE_RISE) {
            tempo_fim = get_absolute_time();
            int64_t duracao = absolute_time_diff_us(tempo_inicio, tempo_fim);
            click_curto = (duracao > 0 && duracao < 500000);
        }
    }
}

//WI-FI SERVER
void wifi_init() {
    if (cyw43_arch_init()) {
        printf("Erro ao inicializar o Wi-Fi\n");
        return;
    }

    cyw43_arch_enable_sta_mode();

    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, CYW43_AUTH_WPA2_AES_PSK, 10000)) {
        printf("Erro ao conectar ao Wi-Fi\n");
        cyw43_arch_deinit();
        return;
    }

    printf("Conectado ao Wi-Fi: %s\n", WIFI_SSID);
}

//FUNCÃO PRINCIPAL
int main() {
    stdio_init_all();
    oled_init();
    wifi_init();

    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_IN);
    gpio_pull_up(LED_PIN);
    gpio_set_irq_enabled_with_callback(LED_PIN, GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE, true, button_callback);

    adc_init();
    adc_gpio_init(ADC_PIN);
    adc_gpio_init(Joystick_X_PIN);

    while (true) {
        adc_select_input(0);
        adc_value = adc_read() * 3.3f / (1 << 12); // Le o ADC no GPIO 26
        adc_select_input(1);
        joystick_x = adc_read() * 3.3f / (1 << 12); // Le o joystick X no GPIO 27

        if (estado == desligado && click_curto) {
            estado = luz;
            oled_texto("Luz Ligada");
        } else if (estado == luz && click_curto) {
            estado = alarme;
            oled_texto("Alarme Ativado");
        } else if (estado == alarme && click_curto) {
            estado = desligado;
            oled_texto("Sistema Desligado");
        }

        if (click_curto) {
            click_curto = false;
        }

        sleep_ms(100);
    }
}

//SETUP
void setup() {
    stdio_init_all();
    oled_init();
    wifi_init();

    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_IN);
    gpio_pull_up(LED_PIN);
    gpio_set_irq_enabled_with_callback(LED_PIN, GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE, true, button_callback);

    adc_init();
    adc_gpio_init(ADC_PIN);
    adc_gpio_init(Joystick_X_PIN);
}

//WI-FI CONECTAR
void conectar_wifi() {
    if (cyw43_arch_init()) {
        printf("Erro ao inicializar o Wi-Fi\n");
        return;
    }

    cyw43_arch_enable_sta_mode();

    if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD, CYW43_AUTH_WPA2_AES_PSK, 10000)) {
        printf("Erro ao conectar ao Wi-Fi\n");
        cyw43_arch_deinit();
        return;
    }

    printf("Conectado ao Wi-Fi: %s\n", WIFI_SSID);
}

//LOOP
void loop() {
    adc_select_input(0);
    adc_value = adc_read() * 3.3f / (1 << 12); // Le o ADC no GPIO 26
    adc_select_input(1);
    joystick_x = adc_read() * 3.3f / (1 << 12); // Le o joystick X no GPIO 27

    if (estado == desligado && click_curto) {
        estado = luz;
    } else if (estado == luz && click_curto) {
        estado = alarme;
    } else if (estado == alarme && click_curto) {
        estado = desligado;
    }

    if (click_curto) {
        click_curto = false;
    }

    atualizar_saidas();
    sleep_ms(100);
}

//ACOES
void atualizar_saidas() {
    switch (estado) {
    case desligado:
        gpio_put(LED_PIN, 0);
        gpio_put(BUZZER_PIN, 0);
        oled_texto("Sistema Desligado");
        break;
    case luz:
        gpio_put(LED_PIN, 1);
        gpio_put(BUZZER_PIN, 0);
        oled_texto("Luz Ligada");
        break;
    case alarme:
        gpio_put(LED_PIN, 0);
        gpio_put(BUZZER_PIN, 1);
        oled_texto("Alarme Ativado");
        break;
    }
}

//FUNÇÃO DE LEITURA DO ADC
float ler_adc() {
    return adc_read() * 3.3f / (1 << 12);
}

//FIM







