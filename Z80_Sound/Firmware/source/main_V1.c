#include <xc.h>
#include <stdint.h>

// CONFIG-Register (Interner Oszillator, Watchdog aus, MCLR als Input)
#pragma config FOSC = INTRCIO, WDTE = OFF, PWRTE = OFF, MCLR = OFF, CP = OFF, CPD = OFF, BOREN = OFF, IESO = OFF, FCMEN = OFF

#define _XTAL_FREQ 8000000  // 8 MHz interner Takt

// Pins für SPI-Speicher
#define FLASH_CS  PORTCbits.RC3

// Konstanten für das Sound-Layout
#define SAMPLE_RATE     8000
#define SOUND_DURATION  2
#define BYTES_PER_SOUND (SAMPLE_RATE * SOUND_DURATION / 2) // 8000 Bytes pro 2 Sek (da gepackt)

// Globale Variablen für den Interrupt
volatile uint32_t current_address = 0;
volatile uint32_t end_address = 0;
volatile uint8_t  current_byte = 0;
volatile bit      play_active = 0;
volatile bit      nibble_select = 0; // 0 = High-Nibble, 1 = Low-Nibble

// Einfache SPI-Hardware-Übertragung
uint8_t spi_transfer(uint8_t data) {
    SSPBUF = data;
    while(!SSPSTATbits.BF);
    return SSPBUF;
}

// Startet das sequentielle Lesen aus dem Flash ab einer Adresse
void flash_start_read(uint32_t address) {
    FLASH_CS = 0; // Chip Select aktiv (Low)
    spi_transfer(0x03); // SPI Read Command
    spi_transfer((address >> 16) & 0xFF); // High Byte Adresse
    spi_transfer((address >> 8) & 0xFF);  // Middle Byte Adresse
    spi_transfer(address & 0xFF);         // Low Byte Adresse
}

void flash_stop_read(void) {
    FLASH_CS = 1; // Chip Select inaktiv (High)
}

void main(void) {
    // Oszillator auf 8 MHz einstellen
    OSCCONbits.IRCF = 0b111; 
    
    // I/O Konfiguration
    TRISA = 0b00000111; // RA0, RA1, RA2 als Eingang vom Z80
    ANSEL = 0x00;       // Alle analogen Pins auf Digital schalten
    ANSELH = 0x00;
    
    // PORTC Konfiguration: RC0-RC2 und RC6 für R-2R (Ausgänge), RC3 für /CS
    TRISC = 0b00110000; // SDO (RC7) und SCK (RC6 auf PORTB beim 689 beachten!) 
    // Korrektur für MSSP auf PIC16F689:
    // SCK ist auf RB6, SDI ist auf RB4, SDO ist auf RC7.
    TRISBbits.TRISB6 = 0; // SCK als Ausgang
    TRISBbits.TRISB4 = 1; // SDI als Eingang
    TRISCbits.TRISC7 = 0; // SDO als Ausgang
    TRISCbits.TRISC0 = 0; // R-2R Bit 0
    TRISCbits.TRISC1 = 0; // R-2R Bit 1
    TRISCbits.TRISC2 = 0; // R-2R Bit 2
    TRISCbits.TRISC6 = 0; // R-2R Bit 3
    TRISCbits.TRISC3 = 0; // CS Ausgang
    
    FLASH_CS = 1; // Speicher im Standby
    
    // SPI initialisieren (Master Mode, Fosc/4 = 2MHz SPI-Takt, Clock Idle Low)
    SSPSTAT = 0x40; // SMP = 0, CKE = 1
    SSPCON = 0x20;  // SSPEN = 1, CKP = 0, Mode 00
    
    // Timer1 initialisieren für 8 kHz (125 Mikrosekunden)
    // 8MHz Fosc -> 2MHz Timer-Takt (0.5µs pro Tick). 125µs = 250 Ticks.
    // Timer1 zählt aufwärts bis 65536. Startwert = 65536 - 250 = 65286 (0xFF06)
    T1CON = 0x00; // Prescaler 1:1, Timer aus
    TMR1H = 0xFF;
    TMR1L = 0x06;
    PIE1bits.TMR1IE = 1; // Timer1 Interrupt erlauben
    INTCONbits.PEIE = 1; // Peripheral Interrupts erlauben
    INTCONbits.GIE = 1;  // Globale Interrupts erlauben

    uint8_t last_z80_cmd = 0;

    while(1) {
        // Z80 Bus abfragen (RA0 bis RA2 maskieren)
        uint8_t z80_cmd = PORTA & 0x07; 
        
        if (z80_cmd != 0 && z80_cmd != last_z80_cmd && !play_active) {
            // Sound-ID wurde vom Z80 angelegt (1 bis 7)
            uint8_t sound_index = z80_cmd - 1; 
            
            // Start- und Endadresse im Flash berechnen
            current_address = (uint32_t)sound_index * BYTES_PER_SOUND;
            end_address = current_address + BYTES_PER_SOUND;
            
            // SPI-Streaming starten
            flash_start_read(current_address);
            
            // Abspiel-Flags setzen
            nibble_select = 0;
            play_active = 1;
            
            // Timer1 starten
            T1CONbits.TMR1ON = 1; 
        }
        last_z80_cmd = z80_cmd;
    }
}

// Timer 1 Interrupt – wird exakt mit 8.000 Hz aufgerufen
void __interrupt() TMR1_ISR(void) {
    if (PIR1bits.TMR1IF) {
        // Timer direkt für die nächsten 125µs nachladen
        TMR1H = 0xFF;
        TMR1L = 0x0B; // Leicht angepasst, um Interrupt-Latenz auszugleichen
        PIR1bits.TMR1IF = 0;
        
        if (play_active) {
            uint8_t output_sample;
            
            if (nibble_select == 0) {
                // 1. Sample: Neues Byte aus dem Flash lesen
                current_byte = spi_transfer(0x00); // Dummy-Byte senden, um Daten zu lesen
                current_address++;
                
                // High-Nibble isolieren (obere 4 Bit nach unten schieben)
                output_sample = (current_byte >> 4) & 0x0F;
                nibble_select = 1; // Nächstes Mal das Low-Nibble nehmen
            } else {
                // 2. Sample: Altes Byte wiederverwenden, Low-Nibble isolieren
                output_sample = current_byte & 0x0F;
                nibble_select = 0; // Nächstes Mal neues Byte holen
                
                // Prüfen ob Sound zu Ende
                if (current_address >= end_address) {
                    play_active = 0;
                    T1CONbits.TMR1ON = 0; // Timer stoppen
                    flash_stop_read();
                }
            }
            
            // Output auf die R-2R Pins mappen (RC0, RC1, RC2, RC6)
            // Wir löschen die betroffenen Bits im PORTC und schreiben das Sample passend hinein
            PORTC = (PORTC & 0b10111000) | 
                    (output_sample & 0x07) |          // Schreibt Bit 0,1,2 auf RC0,RC1,RC2
                    ((output_sample & 0x08) << 3);    // Schreibt Bit 3 auf RC6
        }
    }
}
