#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <stdlib.h>

// ==================== TIMESTAMP ====================
#define TS_PRINTK(fmt, ...) \
    printk("[%8lld ms] " fmt, k_uptime_get(), ##__VA_ARGS__)

// ==================== BOTÃO ====================
#define BUTTON_NODE DT_NODELABEL(user_button_0)

static const struct gpio_dt_spec button =
    GPIO_DT_SPEC_GET(BUTTON_NODE, gpios);

static struct gpio_callback button_cb_data;

// ==================== SENSORES ====================
static const struct device *const accel =
    DEVICE_DT_GET(DT_NODELABEL(mma8451q));

static const struct device *adc_dev =
    DEVICE_DT_GET(DT_NODELABEL(adc0));

// ==================== VARIÁVEIS GLOBAIS ====================
volatile int modo = 1;
volatile bool button_event = false;

int32_t global_mv = 0;

struct sensor_value global_accel_x;
struct sensor_value global_accel_y;
struct sensor_value global_accel_z;

// ==================== ADC ====================
#define ADC_RESOLUTION        12
#define ADC_GAIN              ADC_GAIN_1
#define ADC_REFERENCE         ADC_REF_INTERNAL
#define ADC_ACQUISITION_TIME  ADC_ACQ_TIME_DEFAULT
#define ADC_CHANNEL_ID        0
#define ADC_VREF_MV           3300

static int16_t sample_buffer;
static struct adc_sequence sequence;

// ==================== THREADS ====================
#define STACK_SIZE 1024

// ------------------------------------------------
// ISR DO BOTÃO
// ------------------------------------------------
void button_isr(const struct device *dev,
                struct gpio_callback *cb,
                uint32_t pins)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);

    button_event = true;
}

// ------------------------------------------------
// THREAD ADC
// ------------------------------------------------
void adc_thread_entry(void *p1, void *p2, void *p3)
{
    TS_PRINTK("ADC thread iniciou\n");

    while (1) {

        if (device_is_ready(adc_dev)) {

            int err = adc_read(adc_dev, &sequence);

            if (err) {

                TS_PRINTK(
                    "Falha na leitura ADC: %d\n",
                    err);

            } else {

                int32_t mv = sample_buffer;

                adc_raw_to_millivolts(
                    ADC_VREF_MV,
                    ADC_GAIN,
                    ADC_RESOLUTION,
                    &mv);

                global_mv = mv;

                TS_PRINTK(
                    "ADC: %d raw | %d mV\n",
                    sample_buffer,
                    global_mv);
            }
        }

        k_sleep(K_MSEC(500));
    }
}

// ------------------------------------------------
// THREAD ACELERÔMETRO
// ------------------------------------------------
void acelerometro_thread_entry(void *p1, void *p2, void *p3)
{
    TS_PRINTK("Thread acelerometro iniciou\n");

    while (1) {

        if (modo == 1) {

            if (device_is_ready(accel)) {

                int ret = sensor_sample_fetch(accel);

                if (ret) {

                    TS_PRINTK(
                        "Erro ao ler acelerometro: %d\n",
                        ret);

                    k_sleep(K_MSEC(500));
                    continue;
                }

                sensor_channel_get(
                    accel,
                    SENSOR_CHAN_ACCEL_X,
                    &global_accel_x);

                sensor_channel_get(
                    accel,
                    SENSOR_CHAN_ACCEL_Y,
                    &global_accel_y);

                sensor_channel_get(
                    accel,
                    SENSOR_CHAN_ACCEL_Z,
                    &global_accel_z);

                TS_PRINTK(
                    "Acel - X:%d.%06d Y:%d.%06d Z:%d.%06d\n",
                    global_accel_x.val1,
                    abs(global_accel_x.val2),
                    global_accel_y.val1,
                    abs(global_accel_y.val2),
                    global_accel_z.val1,
                    abs(global_accel_z.val2));
            }

            k_sleep(K_MSEC(1000));
        }
        else {

            k_sleep(K_MSEC(100));
        }
    }
}

// ------------------------------------------------
// CRIAÇÃO DAS THREADS
// ------------------------------------------------
K_THREAD_DEFINE(adc_thread_id,
                STACK_SIZE,
                adc_thread_entry,
                NULL, NULL, NULL,
                20,
                0,
                0);

K_THREAD_DEFINE(acelerometro_thread_id,
                STACK_SIZE,
                acelerometro_thread_entry,
                NULL, NULL, NULL,
                20,
                0,
                0);

// ------------------------------------------------
// MAIN
// ------------------------------------------------
void main(void)
{
    TS_PRINTK("Sistema iniciado\n");

    // ==================== ACELERÔMETRO ====================
    if (!device_is_ready(accel)) {

        TS_PRINTK(
            "ERRO: acelerometro nao esta pronto!\n");

    } else {

        TS_PRINTK("Acelerometro pronto\n");
    }

    // ==================== ADC ====================
    if (!device_is_ready(adc_dev)) {

        TS_PRINTK("ERRO: ADC nao esta pronto\n");

    } else {

        TS_PRINTK("ADC pronto\n");

        struct adc_channel_cfg channel_cfg = {
            .gain = ADC_GAIN,
            .reference = ADC_REFERENCE,
            .acquisition_time = ADC_ACQUISITION_TIME,
            .channel_id = ADC_CHANNEL_ID,
            .differential = 0,
        };

        int err = adc_channel_setup(
            adc_dev,
            &channel_cfg);

        if (err) {

            TS_PRINTK(
                "Erro ao configurar ADC: %d\n",
                err);
        }

        sequence.channels = BIT(ADC_CHANNEL_ID);
        sequence.buffer = &sample_buffer;
        sequence.buffer_size = sizeof(sample_buffer);
        sequence.resolution = ADC_RESOLUTION;
    }

    // ==================== BOTÃO ====================
    if (!gpio_is_ready_dt(&button)) {

        TS_PRINTK(
            "ERRO: botao nao esta pronto!\n");

        return;
    }

    int err = gpio_pin_configure_dt(
        &button,
        GPIO_INPUT | GPIO_PULL_UP);

    if (err) {

        TS_PRINTK(
            "Erro ao configurar botao: %d\n",
            err);

        return;
    }

    err = gpio_pin_interrupt_configure_dt(
        &button,
        GPIO_INT_EDGE_FALLING);

    if (err) {

        TS_PRINTK(
            "Erro ao configurar interrupcao: %d\n",
            err);

        return;
    }

    gpio_init_callback(
        &button_cb_data,
        button_isr,
        BIT(button.pin));

    gpio_add_callback(
        button.port,
        &button_cb_data);

    TS_PRINTK(
        "Botao configurado: Porto %s, Pino %d\n",
        button.port->name,
        button.pin);

    TS_PRINTK(
        "Interrupcao do botao habilitada\n");

    // ==================== LOOP PRINCIPAL ====================
    while (1) {

        if (button_event) {

            button_event = false;

            modo = !modo;

            TS_PRINTK(
                "Botao Pressionado! Alterado para Modo: %d\n",
                modo);
        }

        k_sleep(K_MSEC(10));
    }
}