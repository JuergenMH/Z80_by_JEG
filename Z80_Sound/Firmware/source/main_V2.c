#include <xc.h>
#include <stdint.h>

// CONFIG-Register (Interner Oszillator, Watchdog aus, MCLR als Input für PICKit)
#pragma config FOSC = INTRCIO, WDTE = OFF, PWRTE = OFF, MCLR = OFF, CP = OFF, CPD = OFF, BOREN = OFF, IESO = OFF, FCMEN = OFF

#define _XTAL_FREQ 8000000  // 8 MHz interner Takt

// Hardware-Pin-Zuordnung laut finaler Netzliste
#define FLASH_CS    PORTCbits.RC3
#define BUSY_OUT    PORTAbits.RA4
#define LED_OUT     PORTCbits.RC5

// Konstanten für das Sound-Layout
#define SAMPLE_RATE     8000
#define SOUND_DURATION  2
#define BYTES_PER_SOUND (SAMPLE_RATE * SOUND_DURATION / 2) // 8000 Bytes pro Block

// Globale Variablen für den Interrupt
volatile uint32_t current_address = 0;
volatile uint32_t end_address = 0;
volatile uint8_t  current_byte = 0;
volatile bit      play_active = 0;
volatile bit      nibble_select = 0; // 0 = High-Nibble, 1 = Low-Nibble

// Variablen für die LED-Blinksteuerung im Interrupt
volatile uint16_t led_counter = 0;
volatile uint16_t led_toggle_limit = 4000; // Standard: Langsames Blinken (4000 * 125µs = 0,5s)

// SPI-Hardware-Übertragung
uint8_t spi_transfer(uint8_t data) {
    SSPBUF = data;
    while(!SSPSTATbits.BF);
    return SSPBUF;
}

void flash_start_read(uint32_t address) {
    FLASH_CS = 0;
    spi_transfer(0x03); // SPI Read Command
    spi_transfer((address >> 16) & 0xFF);
    spi_transfer((address >> 8) & 0xFF);
    spi_transfer(address & 0xFF);
}

void flash_stop_read(void) {
    FLASH_CS = 1;
}

// Hilfsfunktion: Liest die 4 Datenbits vom Z80 ein und baut das Nibble zusammen
uint8_t read_z80_code(void) {
    uint8_t code = 0;
    if (PORTAbits.RA0) code |= 0x01; // Bit 0
    if (PORTAbits.RA1) code |= 0x02; // Bit 1
    if (PORTAbits.RA2) code |= 0x04; // Bit 2
    if (PORTBbits.RB5) code |= 0x08; // Bit 3
    return code;
}

void main(void) {
    OSCCONbits.IRCF = 0b111; // 8 MHz
    
    // I/O Konfiguration laut Netzliste
    TRISA = 0b00000111; // RA0, RA1, RA2 als Eingang (D0, D1, D2). RA4 ist Ausgang (BUSY)
    TRISB = 0b00100000; // RB5 als Eingang (D3)
    
    ANSEL = 0x00;       // Alle analogen Funktionen aus
    ANSELH = 0x00;
    
    // PORTC Konfiguration für R-2R und SPI
    TRISCbits.TRISC0 = 0; // R-2R Bit 0
    TRISCbits.TRISC1 = 0; // R-2R Bit 1
    TRISCbits.TRISC2 = 0; // R-2R Bit 2
    TRISCbits.TRISC6 = 0; // R-2R Bit 3
    TRISCbits.TRISC3 = 0; // CS Ausgang
    TRISCbits.TRISC5 = 0; // LED Ausgang
    TRISCbits.TRISC7 = 0; // SDO Ausgang
    
    FLASH_CS = 1; // SPI-Flash schlafen legen
    BUSY_OUT = 0; // Z80 signalisieren: Bereit
    LED_OUT  = 0;
    
    // SPI initialisieren
    SSPSTAT = 0x40;
    SSPCON = 0x20;
    
    // Timer1 initialisieren für 8 kHz (125 Mikrosekunden)
    T1CON = 0x00; 
    TMR1H = 0xFF;
    TMR1L = 0x06;
    PIE1bits.TMR1IE = 1;
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
    
    T1CONbits.TMR1ON = 1; // Timer läuft dauerhaft (wichtig für das LED-Blinken!)

    uint8_t last_code = 0;

    while(1) {
        uint8_t current_code = read_z80_code();
        
        if (current_code != last_code) {
            if (current_code == 15) { 
                // --- CODE 15: SOFORTIGER STOPP ---
                if (play_active) {
                    play_active = 0;
                    flash_stop_read();
                    PORTC = (PORTC & 0b10111000); // R-2R auf 0 setzen
                }
                led_toggle_limit = 4000; // LED wieder langsam blinken lassen
                BUSY_OUT = 0;            // Z80 signalisieren, dass gestoppt wurde
            }
            else if (current_code >= 1 && current_code <= 14 && !play_active) {
                // --- CODES 1-14: SOUND STARTEN ---
                BUSY_OUT = 1;            // Sofort BUSY setzen für Z80-Handshake
                led_toggle_limit = 400;  // LED auf schnelles Blinken umstellen
                
                uint8_t sound_index = current_code - 1;
                current_address = (uint32_t)sound_index * BYTES_PER_SOUND;
                end_address = current_address + BYTES_PER_SOUND;
                
                flash_start_read(current_address);
                nibble_select = 0;
                play_active = 1;
            }
            last_code = current_code;
        }
    }
}

// Timer 1 Interrupt (Fest auf 8.000 Hz)
void __interrupt() TMR1_ISR(void) {
    if (PIR1bits.TMR1IF) {
        TMR1H = 0xFF;
        TMR1L = 0x0B; // Nachladen inkl. Latenzausgleich
        PIR1bits.TMR1IF = 0;
        
        // 1. Die LED-Blinksteuerung (reiner Software-Zähler)
        led_counter++;
        if (led_counter >= led_toggle_limit) {
            led_counter = 0;
            LED_OUT = ~LED_OUT; // LED umschalten
        }
        
        // 2. Die Audio-Wiedergabe
        if (play_active) {
            uint8_t output_sample;
            
            if (nibble_select == 0) {
                current_byte = spi_transfer(0x00); // Byte aus SPI lesen
                current_address++;
                output_sample = (current_byte >> 4) & 0x0F; // High-Nibble
                nibble_select = 1;
            } else {
                output_sample = current_byte & 0x0F; // Low-Nibble
                nibble_select = 0;
                
                if (current_address >= end_address) {
                    play_active = 0;
                    flash_stop_read();
                    led_toggle_limit = 400; // Bleibt schnell, bis Z80 Datenbus räumt? 
                    // Optional: Direkt auf 4000 (langsam), wenn BUSY abfällt:
                    led_toggle_limit = 4000; 
                    BUSY_OUT = 0; // Sound fertig -> BUSY fällt ab
                }
            }
            
            // Ausgabe auf das R-2R-Netzwerk (RC0, RC1, RC2, RC6)
            PORTC = (PORTC & 0b10111000) | 
                    (output_sample & 0x07) | 
                    ((output_sample & 0x08) << 3);
        }
    }
}
