#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "inc/hw_memmap.h"
#include "inc/tm4c123gh6pm.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/interrupt.h"
#include "driverlib/timer.h"
#include "driverlib/adc.h"
#include "lcd.h"

// --- GLOBAL DEÐÝÞKENLER ---
// "volatile" çok önemli: Kesme içinde deðiþtikleri için iþlemciye "bunu önbelleðe alma" diyoruz.
volatile int sa = 12, dk = 30, sn = 0;
uint32_t adc_verisi[1];
char buffer[32];

// --- FONKSÝYON PROTOTÝPLERÝ ---
void Sistem_Ayarlari(void);
void ADC_Ayarlari(void);
uint32_t ADC_Oku(void);
void ftimerkesmesi(void);

int main(void)
{
    // 1. SAAT HIZI (40 MHz)
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_XTAL_16MHZ | SYSCTL_OSC_MAIN);

    // 2. DONANIM KURULUMLARI
    ADC_Ayarlari();    // Potansiyometre (PE3)
    LCD_Init();        // Ekran
    Sistem_Ayarlari(); // Zamanlayýcý (Timer)

    // Açýlýþ Temizliði
    LCD_Command(LCD_CLEARDISPLAY);

    while(1)
    {
        // --- BU DÖNGÜ SANÝYEDE 10 KEZ ÇALIÞACAK ---

        // 1. ADC DEÐERÝNÝ OKU (ANLIK)
        uint32_t pot_deger = ADC_Oku();

        // 2. EKRANI GÜNCELLE
        // Not: Ekraný temizlemiyoruz (Clear yapmýyoruz), çünkü titreme yapar.
        // Onun yerine set cursor yapýp üzerini yazýyoruz.

        // --- 1. Satýr: SAAT ---
        // Kesme arka planda sa,dk,sn deðiþkenlerini güncellediði için
        // burasý otomatik olarak yeni saati gösterecek.
        sprintf(buffer, "Saat: %02d:%02d:%02d  ", sa, dk, sn);
        LCD_SetCursor(0, 0);
        LCD_String(buffer);

        // --- 2. Satýr: POTANSÝYOMETRE ---
        // Potansiyometre deðeri anlýk olarak buraya yazýlýr.
        sprintf(buffer, "ADC Deg: %4u   ", pot_deger);
        LCD_SetCursor(1, 0);
        LCD_String(buffer);

        // 3. HIZ AYARI (GECÝKME)
        // Döngüyü biraz yavaþlatmalýyýz yoksa LCD yetiþemez.
        // Yaklaþýk 100ms bekleme (Saniyede 10 güncelleme demektir)
        // Bu hýzda potansiyometre çok akýcý görünür.
        SysCtlDelay(SysCtlClockGet() / 3 / 10);
    }
}

// --- ADC AYARLARI (PE3 PINI) ---
void ADC_Ayarlari(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);

    // Donaným uyanana kadar bekle (Çok önemli)
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0));

    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3); // PE3 Analog Giriþ

    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0, ADC_CTL_CH0 | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 3);
    ADCIntClear(ADC0_BASE, 3);
}

// --- ADC OKUMA FONKSÝYONU ---
uint32_t ADC_Oku(void)
{
    ADCProcessorTrigger(ADC0_BASE, 3);
    while(!ADCIntStatus(ADC0_BASE, 3, false)); // Cevap gelene kadar bekle
    ADCIntClear(ADC0_BASE, 3);
    ADCSequenceDataGet(ADC0_BASE, 3, adc_verisi);
    return adc_verisi[0];
}

// --- ZAMANLAYICI AYARLARI (1 SANÝYE) ---
void Sistem_Ayarlari(void)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);

    // 40 MHz iþlemci hýzý olduðu için 40.000.000 sayýnca 1 saniye geçer.
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);

    IntMasterEnable();
    IntEnable(INT_TIMER0A);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    TimerIntRegister(TIMER0_BASE, TIMER_A, ftimerkesmesi);
    TimerEnable(TIMER0_BASE, TIMER_A);
}

// --- TIMER KESMESÝ (SADECE SAATÝ ÝLERLETÝR) ---
// Bu fonksiyon her 1 saniyede bir otomatik çaðrýlýr.
void ftimerkesmesi(void)
{
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);

    sn++;
    if (sn >= 60) {
        sn = 0;
        dk++;
        if (dk >= 60) {
            dk = 0;
            sa++;
            if (sa >= 24) sa = 0;
        }
    }
}
