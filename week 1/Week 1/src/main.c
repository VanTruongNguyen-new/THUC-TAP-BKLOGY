#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "definitions.h"

#define LED1_Toggle()   GPIO_RH0_Toggle()
#define LED1_Get()      GPIO_RH0_Get()

#define LED2_Toggle()   GPIO_RH1_Toggle()
#define LED2_Get()      GPIO_RH1_Get()

#define LED3_Set()      GPIO_RH2_Set()
#define LED3_Clear()    GPIO_RH2_Clear()
#define LED3_Get()      GPIO_RH2_Get()

#define SW1_Get()       GPIO_RB12_Get()
#define SW1_PIN         GPIO_RB12_PIN

/* ---------- Bien dung chung ---------- */
volatile uint32_t g_tick_ms = 0;         // Tang moi 1 ms boi TMR2
volatile bool     g_flag_led1 = false;   // CP 1.1: co nhay LED1

volatile bool     g_flag_sw1 = false;    // CP 1.2: co nhan SW1 da chong doi
volatile uint32_t g_sw1_last_ms = 0;

uint8_t           g_rx_byte = 0;         // CP 1.3: byte vua nhan qua UART2
char              g_cmd_buf[32];
uint8_t           g_cmd_idx = 0;
volatile bool     g_cmd_ready = false;

/* ---------- CP 1.1: Callback Timer2 (1 ms) ---------- */
static void TMR2_Callback(uint32_t status, uintptr_t context)
{
    (void)status;
    (void)context;
    g_tick_ms++;
    if ((g_tick_ms % 500U) == 0U) {      // 500 ms dao LED1 mot lan (chu ky 1s)
        g_flag_led1 = true;
    }
}

/* ---------- CP 1.2: Callback nut nhan SW1 (RB12) + Debounce ---------- */
static void SW1_Callback(GPIO_PIN pin, uintptr_t context)
{
    (void)pin;
    (void)context;
    if (SW1_Get() == 0U) {                        // Active-LOW: nhan = muc 0
        if ((g_tick_ms - g_sw1_last_ms) >= 50U) { // Chong doi 50 ms
            g_sw1_last_ms = g_tick_ms;
            g_flag_sw1 = true;
        }
    }
}

/* ---------- CP 1.3: Callback nhan 1 byte UART2 ---------- */
static void UART2_ReadCallback(uintptr_t context)
{
    (void)context;
    char c = (char)g_rx_byte;

    if ((c == '\r') || (c == '\n')) {
        if (g_cmd_idx > 0U) {
            g_cmd_buf[g_cmd_idx] = '\0';
            g_cmd_idx = 0U;
            g_cmd_ready = true;
        }
    } else if (g_cmd_idx < (sizeof(g_cmd_buf) - 1U)) {
        g_cmd_buf[g_cmd_idx++] = c;
    }

    (void)UART2_Read(&g_rx_byte, 1U);
}

static void UART2_SendString(const char *str)
{
    while (UART2_WriteIsBusy());
    (void)UART2_Write((void *)str, strlen(str));
}

int main(void)
{
    SYS_Initialize(NULL);

    /* Khoi dong CP 1.1: Timer2 */
    TMR2_CallbackRegister(TMR2_Callback, 0U);
    TMR2_Start();

    /* Khoi dong CP 1.2: Ngat ngoai (CN) cho SW1 */
    CNPUBSET = (1U << 12);   // Bat dien tro keo len noi 3.3V cho SW1 (RB12)
    GPIO_PinInterruptCallbackRegister(SW1_PIN, SW1_Callback, 0U);
    GPIO_PinInterruptEnable(SW1_PIN);

    /* Khoi dong CP 1.3: UART2 nhan theo ngat */
    UART2_ReadCallbackRegister(UART2_ReadCallback, 0U);
    (void)UART2_Read(&g_rx_byte, 1U);
    UART2_SendString("\r\nPIC32MZ EF Week 1 Ready! Lenh: ON | OFF | STATUS\r\n");

    while (true)
    {
        SYS_Tasks();

        /* CP 1.1: Nhay LED1 bang co Timer */
        if (g_flag_led1) {
            g_flag_led1 = false;
            LED1_Toggle();
        }

        /* CP 1.2: Dao LED2 khi nhan SW1 */
        if (g_flag_sw1) {
            g_flag_sw1 = false;
            LED2_Toggle();
            UART2_SendString("SW1 Pressed -> LED2 Toggle\r\n");
        }

        /* CP 1.3: Xu ly lenh tu PC qua UART2 */
        if (g_cmd_ready) {
            g_cmd_ready = false;

            if (strcmp(g_cmd_buf, "ON") == 0) {
                LED3_Set();
                UART2_SendString("OK: LED3 ON\r\n");
            } else if (strcmp(g_cmd_buf, "OFF") == 0) {
                LED3_Clear();
                UART2_SendString("OK: LED3 OFF\r\n");
            } else if (strcmp(g_cmd_buf, "STATUS") == 0) {
                char msg[64];
                (void)sprintf(msg, "STATUS -> LED1:%d LED2:%d LED3:%d\r\n",
                              (int)LED1_Get(), (int)LED2_Get(), (int)LED3_Get());
                UART2_SendString(msg);
            } else {
                UART2_SendString("ERR: Dung ON / OFF / STATUS\r\n");
            }
        }
    }

    return EXIT_FAILURE;
}