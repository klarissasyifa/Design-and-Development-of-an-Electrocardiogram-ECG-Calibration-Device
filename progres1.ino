#include <MCUFRIEND_kbv.h>
#include <TouchScreen.h>
#include "SPI.h"
#include <Wire.h>
#include "ecg_data.h"

MCUFRIEND_kbv tft;

// Color definitions
#define BLACK   0x0000
#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0
#define WHITE   0xFFFF

// Touchscreen calibration
#define MINPRESSURE 190
#define MAXPRESSURE 1000
#define TS_MINX 166
#define TS_MINY 181
#define TS_MAXX 919
#define TS_MAXY 927

// Touchscreen pins
const int XP = 6, XM = A2, YP = A1, YM = 7;
TouchScreen ts = TouchScreen(XP, YP, XM, YM, 300);

// State machine constants
#define INIT      0
#define IDLE      1
#define QRS       2

// Touch timing constants
unsigned long lastTouchCheck = 0;
const unsigned long TOUCH_CHECK_INTERVAL = 50;
unsigned long lastButtonPress = 0;
const unsigned long DEBOUNCE_DELAY = 300;

// BPM configuration
const int allowedBPMs[] = {30, 60, 90, 120, 180, 240};
const int numBPMs = 6;
int currentBPMIndex = 1; // Default to 60 BPM

// Button dimensions
#define BTN_W 80
#define BTN_H 40
#define BTN_SPACING 20
#define BPM_BTN_X 225
#define BPM_BTN_Y 75
#define BTN_SENS_X 10
#define BTN_SENS_Y 150
#define BTN_SENS_W 60
#define BTN_SENS_H 40
#define BTN_SENS_SPACING 70

// Sensitivity enumeration
enum Sensitivity {
    SENS_HALF = 0,
    SENS_ONE = 1,
    SENS_TWO = 2
};
Sensitivity currentSensitivity = SENS_ONE;

// Global variables
unsigned int  QRSCount = 0;
unsigned int  IdleCount = 0;
unsigned long IdlePeriod = 0;
unsigned int  State = INIT;
unsigned int  tcnt2;

void setup() {
    Serial.begin(115200);
    
    // Initialize TFT
    uint16_t ID = tft.readID();
    tft.begin(ID);
    tft.setRotation(1);
    tft.fillScreen(BLACK);
    
    // Initialize interface
    drawInterface();
    
    // DAC setup
    pinMode(10, OUTPUT);
    pinMode(11, OUTPUT);
    pinMode(13, OUTPUT);

    // SPI configuration
    SPI.begin();
    SPI.setDataMode(0);
    SPI.setClockDivider(SPI_CLOCK_DIV64);
    SPI.setBitOrder(MSBFIRST);

    // Timer2 setup
    setupTimer2();
    updateECGParams(60); // Default 60 BPM
}

void updateSensitivity(Sensitivity newSensitivity) {
    currentSensitivity = newSensitivity;
    switch(newSensitivity) {
        case SENS_HALF:
            sense = 0.23;
            break;
        case SENS_ONE:
            sense = 0.46;
            break;
        case SENS_TWO:
            sense = 0.92;
            break;
    }
}

void setupTimer2() {
    TIMSK2 &= ~(1<<TOIE2);
    TCCR2A &= ~((1<<WGM21) | (1<<WGM20));
    TCCR2B &= ~(1<<WGM22);
    ASSR &= ~(1<<AS2);
    TIMSK2 &= ~(1<<OCIE2A);
    TCCR2B |= (1<<CS22) | (1<<CS20);
    TCCR2B &= ~(1<<CS21);
    tcnt2 = 131;
    TCNT2 = tcnt2;
    TIMSK2 |= (1<<TOIE2);
}

void loop() {
    if (millis() - lastTouchCheck >= TOUCH_CHECK_INTERVAL) {
        checkTouchInput();
        lastTouchCheck = millis();
    }
    
    static int lastBPMIndex = -1;
    if (currentBPMIndex != lastBPMIndex) {
        int currentBPM = allowedBPMs[currentBPMIndex];
        updateBPMDisplay(currentBPM);
        nilaiBPM = currentBPM;
        updateECGParams(currentBPM);
        
        noInterrupts();
        IdlePeriod = (unsigned int)((float)60000.0 / (BeatsPerMinute)) - (float)NumSamples;
        interrupts();
        
        lastBPMIndex = currentBPMIndex;
    }
}

void checkTouchInput() {
    uint8_t spcr = SPCR;
    uint8_t spsr = SPSR;
    
    TSPoint p = ts.getPoint();
    
    pinMode(XM, OUTPUT);
    pinMode(YP, OUTPUT);
    
    SPCR = spcr;
    SPSR = spsr;
    
    if (p.z > MINPRESSURE && p.z < MAXPRESSURE) {
        int16_t x = map(p.y, TS_MAXX, TS_MINX, 0, tft.width());
        int16_t y = map(p.x, TS_MAXY, TS_MINY, 0, tft.height());
        
        // BPM button handler
        if (x > BPM_BTN_X && x < (BPM_BTN_X + BTN_W) &&
            y > BPM_BTN_Y && y < (BPM_BTN_Y + BTN_H)) {
            if (millis() - lastButtonPress >= DEBOUNCE_DELAY) {
                currentBPMIndex = (currentBPMIndex + 1) % numBPMs;
                drawBPMButton();
                updateBPMDisplay(allowedBPMs[currentBPMIndex]);
                lastButtonPress = millis();
            }
        }

        // Sensitivity buttons handler
        if (y > BTN_SENS_Y && y < (BTN_SENS_Y + BTN_SENS_H)) {
            for(int i = 0; i < 3; i++) {
                if (x > (BTN_SENS_X + (i * BTN_SENS_SPACING)) && 
                    x < (BTN_SENS_X + (i * BTN_SENS_SPACING) + BTN_SENS_W)) {
                    if(currentSensitivity != (Sensitivity)i) {
                        currentSensitivity = (Sensitivity)i;
                        updateSensitivity((Sensitivity)i);
                        drawSensitivityButtons();
                    }
                }
            }
        }
    }
}

void drawInterface() {
    tft.setTextColor(WHITE);
    tft.setTextSize(3);
    tft.setCursor(10, 10);
    tft.print("Phantom ECG");
    
    tft.setTextSize(2);
    tft.setCursor(10, 50);
    tft.print("Heart Rate:");

    tft.setTextColor(WHITE);
    tft.setTextSize(2);
    tft.setCursor(10, 130);
    tft.print("Sens:");
    
    drawBPMButton();
    drawSensitivityButtons();
}

void drawBPMButton() {
    tft.fillRect(BPM_BTN_X, BPM_BTN_Y, BTN_W, BTN_H, BLUE);
    tft.setTextColor(WHITE);
    tft.setTextSize(2);
    
    int textWidth = 3 * 12;
    int textHeight = 14;
    int xPos = BPM_BTN_X + (BTN_W - textWidth) / 2;
    int yPos = BPM_BTN_Y + (BTN_H - textHeight) / 2;
    
    tft.setCursor(xPos, yPos);
    tft.print("SET");
}

void drawSensitivityButtons() {
    const char* sens_labels[] = {"0.5x", "1x", "2x"};
    
    for(int i = 0; i < 3; i++) {
        uint16_t btnColor = (i == currentSensitivity) ? RED : BLUE;
        tft.fillRect(BTN_SENS_X + (i * BTN_SENS_SPACING), BTN_SENS_Y, 
                    BTN_SENS_W, BTN_SENS_H, btnColor);
        tft.setTextColor(WHITE);
        tft.setTextSize(2);
        tft.setCursor(BTN_SENS_X + 10 + (i * BTN_SENS_SPACING), 
                     BTN_SENS_Y + 10);
        tft.print(sens_labels[i]);
    }
}

void updateBPMDisplay(int bpm) {
    tft.fillRect(10, 80, 200, 40, BLACK);
    tft.setTextColor(GREEN);
    tft.setTextSize(4);
    tft.setCursor(10, 80);
    tft.print(bpm);
    tft.print(" BPM");
}

ISR(TIMER2_OVF_vect) {
    TCNT2 = tcnt2;
    
    switch (State) {
        case INIT:
            QRSCount = 0;
            IdleCount = 0;
            State = QRS;
            break;
            
        case QRS:
            streamECGData(QRSCount);
            QRSCount++;
            TCNT2 = tcnt2; // Normal timing
            
            // Use NumSamples for all conditions
            if (QRSCount >= (unsigned int)NumSamples) {
                QRSCount = 0;
                State = IDLE;
            }
            break;
            
        case IDLE:
            IdleCount++;
            if (IdleCount >= IdlePeriod) {
                IdleCount = 0;
                State = QRS;
            }
            break;
            
        default:
            break;
    }
}