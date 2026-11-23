# Z80_by_JEG
A very own approach for a Z80 Retro computer.
Basic concept:
- Single board 100*160mm 
- Power Input 8-24V/DC (Switching regulator for +5V on board)
- Z80 CPU @7.xx MHz, 128KB SRAM, 32KB EProm, one address decoder in CPLD
- 16C552 for 2 * UART + Centronics
- additional port (e.g. 8255) as interface to sound module LED-Display and more
- bus with some decoded IO adresses for expansion

Folders
CPLD_Test:      First tests for Atmel CPLD ATF1504AS
Documents:      Planning documents, first ideas and more
Z80_Firmware:   This folder will contain the monitor software
Z80_Mainboard:  Design folder with datasheets, PCB data (KiCAD 10.x) 
Z80_Sound:      A small board to play some simple sounds for the Z80 mainboard

Sorry, some documents are available in German only ;-)
