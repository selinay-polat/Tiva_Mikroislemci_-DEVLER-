#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>      // sprintf kullanmak için
#include "inc/tm4c123gh6pm.h" // Register tanýmlarý için
#include "driverlib/uart.h"     // TivaWare UART kütüphanesi
#include "driverlib/sysctl.h"   // SysCtlClockGet() ve diðer fonksiyonlar için
#include "driverlib/gpio.h"     // GPIO tanýmlarý için
#include "driverlib/interrupt.h" // Kesmeleri yönetmek için
#include "lcd.h"        // Harici LCD kütüphaneniz (Deðiþtirilmeyecek)

// --- YAPISAL TANIMLAMALAR ---

typedef struct {
    uint8_t saat;
    uint8_t dakika;
    uint8_t saniye;
} Zaman;

// --- GLOBAL DEÐÝÞKENLER ---

// Saati 12:34:56'dan baþlatmak için
Zaman mevcut_zaman = {12, 34, 56};
// Sayacý baþlatmak için bayrak. C# komutu geldiðinde 1 olur.
volatile uint8_t saat_sayaci_aktif = 0;

// --- FONKSÝYON PROTOTÝPLERÝ ---

void UART0_Init(void);
void SysTick_Init(void);
void zaman_guncelle(void);
void zaman_goster(void);
void UART0_Handler(void);
void SysTick_Handler(void);

// === UART Baþlatma (PA0/PA1) ===
void UART0_Init(void)
{
    // Clock etkinleþtirme
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);

    // UART Pinlerini (PA0=RX, PA1=TX) yapýlandýr
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);

    // UART konfigürasyonu (9600 Baud)
    UARTConfigSetExpClk(
        UART0_BASE,
        SysCtlClockGet(),
        9600,
        (UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE)
    );

    // UART Alým (RX) kesmesini etkinleþtir
    UARTIntEnable(UART0_BASE, UART_INT_RX);

    // NVIC'de UART0 kesmesini etkinleþtir
    IntEnable(INT_UART0);
}

// === SysTick Baþlatma (1 Saniyelik Kesme) ===
void SysTick_Init(void)
{
    // SysTick'i devre dýþý býrak
    NVIC_ST_CTL_R = 0;

    // Yükleme deðeri (Sistem Saati / 1 Hz - 1)
    // lcd.c'deki PLL ayarýna göre 80MHz olduðu varsayýlmýþtýr.
    NVIC_ST_RELOAD_R = SysCtlClockGet() - 1;

    // Sayaç deðerini sýfýrla
    NVIC_ST_CURRENT_R = 0;

    // Saat kaynaðý: Sistem Saati, Kesme Etkin, SysTick Etkin
    NVIC_ST_CTL_R = NVIC_ST_CTL_CLK_SRC | NVIC_ST_CTL_INTEN | NVIC_ST_CTL_ENABLE;
}

// === UART Kesme Ýþleyicisi: Komutu Alýr ve Sayacý Baþlatýr ===
void UART0_Handler(void)
{
    uint32_t ui32Status;
    char veri;

    // Kesme durumunu oku ve temizle
    ui32Status = UARTIntStatus(UART0_BASE, true);
    UARTIntClear(UART0_BASE, ui32Status);

    // FIFO'daki tüm verileri iþle
    while(UARTCharsAvail(UART0_BASE))
    {
        veri = UARTCharGet(UART0_BASE);     // Veriyi oku

        if (veri == 'S') // C#'tan gelen 'S' (Baþlat) komutu
        {
            // Saati 12:34:56'ya ayarla
            mevcut_zaman.saat = 12;
            mevcut_zaman.dakika = 34;
            mevcut_zaman.saniye = 56;

            saat_sayaci_aktif = 1; // Sayacý baþlat
            zaman_goster();        // Anýnda LCD'ye yaz
        }
    }
}

// === SysTick Kesme Ýþleyicisi: Saati Ýlerletir ===
void SysTick_Handler(void)
{
    if (saat_sayaci_aktif) // Sadece baþlatma komutu geldiyse say
    {
        zaman_guncelle();
        zaman_goster();
    }
}

// === Saat Artýrma Mantýðý ===
void zaman_guncelle(void)
{
    mevcut_zaman.saniye++;
    if (mevcut_zaman.saniye > 59)
    {
        mevcut_zaman.saniye = 0;
        mevcut_zaman.dakika++;
        if (mevcut_zaman.dakika > 59)
        {
            mevcut_zaman.dakika = 0;
            mevcut_zaman.saat++;
            if (mevcut_zaman.saat > 23)
            {
                mevcut_zaman.saat = 0; // 24 saat formatý
            }
        }
    }
}

// === LCD'ye Yazdýrma Fonksiyonu ===
void zaman_goster(void)
{
    // HH:MM:SS formatý için string
    char saat_str[9];

    // Zamaný string'e dönüþtür (0 ile doldurarak iki haneli)
    sprintf(saat_str, "%02d:%02d:%02d",
            mevcut_zaman.saat,
            mevcut_zaman.dakika,
            mevcut_zaman.saniye);

    // lcd.h'deki fonksiyonlarý çaðýrýyoruz:
    LCD_SetCursor(0, 0); // 1. Satýr, 1. Sütun
    LCD_String(saat_str);
}

// === ANA FONKSÝYON ===
int main(void)
{
    // 1. LCD'yi Baþlat (lcd.c'deki bu fonksiyon, saat ayarlamasýný da yapar)
    LCD_Init();

    // 2. UART ve SysTick'i Baþlat
    UART0_Init();
    SysTick_Init();

    // 3. Global kesmeleri etkinleþtir
    IntMasterEnable();

    // 4. Baþlangýçta ayarlanmýþ saati LCD'ye yaz
    zaman_goster();

    // 5. Ana Döngü (tüm kritik iþlemler kesmelerle yapýlýr)
    while(1)
    {
        // Sonsuz döngü.
    }
}
