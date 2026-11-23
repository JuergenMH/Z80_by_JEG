#include <xc.h>
#include <stdint.h>

#pragma config FOSC = INTRCIO, WDTE = OFF, PWRTE = OFF, MCLR = OFF, CP = OFF, CPD = OFF, BOREN = OFF, IESO = OFF, FCMEN = OFF
#define _XTAL_FREQ 8000000

#define BUSY_OUT    PORTAbits.RA4
#define LED_OUT     PORTCbits.RC5

// Alle Test-Arrays exakt auf 16 Bytes normiert (32 Samples)
const uint8_t sine_250hz[]  = {0x8B, 0xCE, 0xEF, 0xFF, 0xFD, 0xCA, 0x85, 0x20, 0x00, 0x00, 0x24, 0x77, 0x00, 0x00, 0x00, 0x00}; // 1 Periode
const uint8_t sine_500hz[]  = {0x8C, 0xEF, 0xFD, 0x85, 0x20, 0x02, 0x57, 0x00, 0x8C, 0xEF, 0xFD, 0x85, 0x20, 0x02, 0x57, 0x00}; // 2 Perioden
const uint8_t sine_1000hz[] = {0x7D, 0xFD, 0x82, 0x02, 0x7D, 0xFD, 0x82, 0x02, 0x7D, 0xFD, 0x82, 0x02, 0x7D, 0xFD, 0x82, 0x02}; // 4 Perioden
const uint8_t sine_2000hz[] = {0x7F, 0x80, 0x7F, 0x80, 0x7F, 0x80, 0x7F, 0x80, 0x7F, 0x80, 0x7F, 0x80, 0x7F, 0x80, 0x7F, 0x80}; // 8 Perioden

// Zeiger und Längenregler für den Interrupt
volatile const uint8_t* active_wave = 0;
volatile uint8_t wave_length = 0;
volatile uint8_t current_index = 0;

volatile bit play_active = 0;
volatile bit nibble_select = 0;
volatile uint16_t led_counter = 0;
volatile uint16_t led_toggle_limit = 4000;

uint8_t read_z80_code(void) 
{
    uint8_t code = 0;
    if (PORTAbits.RA0) code |= 0x01;
    if (PORTAbits.RA1) code |= 0x02;
    if (PORTAbits.RA2) code |= 0x04;
    if (PORTBbits.RB5) code |= 0x08;
    return code;
}

void main(void) {
    OSCCONbits.IRCF = 0b111; // 8 MHz
    
    TRISA = 0b00000111; // RA0-RA2 Eingänge, RA4 Ausgang (BUSY)
    TRISB = 0b00100000; // RB5 Eingang
    ANSEL = 0x00; ANSELH = 0x00;
    
    // R-2R Ausgänge (RC0, RC1, RC2, RC6) und LED (RC5)
    TRISCbits.TRISC0 = 0; TRISCbits.TRISC1 = 0; TRISCbits.TRISC2 = 0;
    TRISCbits.TRISC6 = 0; TRISCbits.TRISC5 = 0;
    
    BUSY_OUT = 0; LED_OUT = 0;
    PORTC = (PORTC & 0b10111000); // R-2R auf 0 (Mitte/Stille bei Unsigned wäre eigentlich 0x07, hier zum Testen 0)

    // Timer1 für 8 kHz initialisieren
    T1CON = 0x00; TMR1H = 0xFF; TMR1L = 0x06;
    PIE1bits.TMR1IE = 1; INTCONbits.PEIE = 1; INTCONbits.GIE = 1;
    T1CONbits.TMR1ON = 1;

    uint8_t last_code = 0;

    while(1) {
        uint8_t current_code = read_z80_code();
        
        if (current_code != last_code) {
            if (current_code == 15 || current_code == 0) { 
                // Stopp oder Ruhezustand
                play_active = 0;
                PORTC = (PORTC & 0b10111000); // R-2R aus
                led_toggle_limit = 4000;      // Langsam blinken
                BUSY_OUT = 0;
            }
            else if (current_code >= 1 && current_code <= 4) {
                // Frequenz auswählen
                current_index = 0;
                nibble_select = 0;
                
                switch(current_code) {
                    case 1: active_wave = sine_250hz;  break;
                    case 2: active_wave = sine_500hz;  break;
                    case 3: active_wave = sine_1000hz; break;
                    case 4: active_wave = sine_2000hz; break;
                }                
                BUSY_OUT = 1;
                led_toggle_limit = 400; // Schnell blinken
                play_active = 1;
            }
            last_code = current_code;
        }
    }
}

void __interrupt() TMR1_ISR(void) 
{
  if (PIR1bits.TMR1IF) 
  {
    TMR1H = 0xFF; TMR1L = 0x0B;
    PIR1bits.TMR1IF = 0;        
    led_counter++;
    if (led_counter >= led_toggle_limit) 
    {
      led_counter = 0; LED_OUT = ~LED_OUT;
    }
        
    if (play_active && active_wave != 0) 
    {
      uint8_t output_sample;
      uint8_t current_byte = active_wave[current_index];
    
      if (nibble_select == 0) 
      {
        output_sample = (current_byte >> 4) & 0x0F; // High-Nibble
        nibble_select = 1;
      } 
      else 
      {
        output_sample = current_byte & 0x0F;        // Low-Nibble
        nibble_select = 0;
        
        // Symmetrischer Reset: Jedes Array ist genau 16 Bytes lang
        current_index++;
        if (current_index >= 16) 
        {
          current_index = 0;
        }
      }    
        // Ausgabe an das R-2R-Netzwerk (RC0, RC1, RC2, RC6)
        PORTC = (PORTC & 0b10111000) | 
                (output_sample & 0x07) | 
                ((output_sample & 0x08) << 3);
      }

    }
}
