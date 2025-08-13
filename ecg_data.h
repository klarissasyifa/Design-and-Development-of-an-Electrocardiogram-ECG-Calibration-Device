#ifndef ECG_DATA_H
#define ECG_DATA_H

#include <Arduino.h>  // Untuk byte, digitalWrite, dll
#include <SPI.h>      // Untuk SPI
#include <avr/pgmspace.h>

// Data array declarations
extern const PROGMEM short source_low[587];
extern const PROGMEM short source_2[513];  
extern const PROGMEM short source_3[493];
extern const PROGMEM short source_4[517];

// Global variables
extern float pembagi;
extern float NumSamples;
extern uint8_t nilaiBPM;
extern float sense;
extern uint8_t gelombang;  // Tambahkan variabel gelombang
extern float BeatsPerMinute; // Tambahkan variabel BeatsPerMinute
extern unsigned int Bpm;     // Tambahkan variabel Bpm
extern unsigned int Bpmmap;  // Tambahkan variabel Bpmmap

// Function declarations
void streamECGData(uint16_t index);
void DTOA_Send(unsigned short DtoAValue);
void updateECGParams(uint8_t bpm);

#endif