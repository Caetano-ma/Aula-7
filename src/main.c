#include <zephyr/kernel.h>
#include <stdio.h>
#include "h_ultrasonic.h"

#define MAX_SAMPLES 20

int main(void)
{
    printf("=========================================================\n");
    printf("   Sensor Ultrassonico - Calculo pela Formula Literal    \n");
    printf("=========================================================\n");

    uint32_t acc_ticks = 0;
    uint8_t sample_count = 0;

    // 1. Cria o Trigger: TPM0, Canal 1, Frequência 40Hz, Duty 37 ticks, no pino PTA4
    create_trigger(TPM0, 1, 40, 37, GPIOA, 4);

    while (1)
    {
        // 2. Mede o Input Capture (Tempo em ticks)
        uint16_t current_ticks = create_input(2, GPIOA, 5);

        // =====================================================================
        // IMPLEMENTAÇÃO DA SUA FÓRMULA: Distância = (Tempo * Velocidade) / 2
        // =====================================================================
        
        // Passo A: Tempo do echo em nível alto (convertido de ticks para segundos)
        // Como cada tick vale 1 / 187500 segundos, usamos float aqui para o cálculo preciso
        float tempo_echo_segundos = (float)current_ticks / 375000.0f;

        // Passo B: Velocidade do som convertida para cm/s (343 m/s * 100 = 34300 cm/s)
        float velocidade_do_som_cms = 34300.0f;

        // Passo C: Aplicação direta da sua fórmula: (Tempo * Velocidade) / 2
        float distancia_precisa_cm = (tempo_echo_segundos * velocidade_do_som_cms) / 2.0f;

        // Passo D: Truque para exibição em inteiros (cm e mm) evitando o bug do *float*
        uint32_t total_mm = (uint32_t)(distancia_precisa_cm * 10.0f);
        uint32_t cm_part = total_mm / 10;
        uint32_t mm_part = total_mm % 10;

        // Print por amostragem
        printf("[AMOSTRA %02d] Tempo: %5d ticks | Distancia: %d.%d cm\n", 
               sample_count + 1, current_ticks, cm_part, mm_part);

        acc_ticks += current_ticks;
        sample_count++;

        // Processamento da Média Final do Bloco
        if (sample_count >= MAX_SAMPLES) {
            uint32_t avg_ticks = acc_ticks / MAX_SAMPLES;
            
            // Aplica a mesma fórmula para a média do bloco
            float avg_tempo_segundos = (float)avg_ticks / 375000.0f; // Clock de 375 KHz MHz
            float avg_distancia_precisa_cm = (avg_tempo_segundos * velocidade_do_som_cms) / 2.0f;

            uint32_t avg_total_mm = (uint32_t)(avg_distancia_precisa_cm * 10.0f);
            uint32_t avg_cm_part = avg_total_mm / 10;
            uint32_t avg_mm_part = avg_total_mm % 10;

            printf("\n---------------------------------------------------------\n");
            printf(">>> [MEDIA FINAL DA BIBLIOTECA] <<<\n");
            printf("    Tempo Medio: %d ticks\n", avg_ticks);
            printf("    Distancia Media: %d.%d cm\n", avg_cm_part, avg_mm_part);
            printf("---------------------------------------------------------\n\n");

            acc_ticks = 0;
            sample_count = 0;
        }
        
        k_msleep(10);
    }

    return 0;
}