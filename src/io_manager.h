#ifndef IO_MANAGER_H
#define IO_MANAGER_H

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include "config.h"

LiquidCrystal_I2C lcd(0x27, 16, 2);  // LCD 16 kolom x 2 baris
Servo pintuServo;
ESP32PWM buzzerPwm;  // buzzer lewat ESP32PWM supaya tidak bentrok dengan servo

volatile bool flagDaruratISR = false;
volatile unsigned long lastInterruptTime = 0;

void IRAM_ATTR handleTombolDarurat() {
    unsigned long now = millis();
    if (now - lastInterruptTime > 250) {
        flagDaruratISR = true;
        lastInterruptTime = now;
    }
}

// Mainkan nada pada buzzer (frekuensi 0 = diam)
void buzzerNada(uint16_t frekuensi) {
    if (frekuensi == 0) {
        buzzerPwm.write(0);
    } else {
        buzzerPwm.writeTone(frekuensi);
    }
}

void initIOManager() {
    pinMode(PIN_LED_HIJAU, OUTPUT);
    pinMode(PIN_LED_MERAH, OUTPUT);
    pinMode(PIN_BTN_DARURAT, INPUT_PULLUP);

    // Alokasikan semua timer PWM dulu (aturan ESP32Servo)
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);
    ESP32PWM::allocateTimer(2);
    ESP32PWM::allocateTimer(3);

    // Servo: pasang dulu, baru buzzer
    pintuServo.setPeriodHertz(50);
    pintuServo.attach(PIN_SERVO, 500, 2400);
    pintuServo.write(0);

    buzzerPwm.attachPin(PIN_BUZZER, 2000, 10);
    buzzerNada(0);

    attachInterrupt(digitalPinToInterrupt(PIN_BTN_DARURAT), handleTombolDarurat, FALLING);

    lcd.init();
    lcd.backlight();
    lcd.clear();
}

// Layout 16x2:
// Baris 0: H:03/20 RAM:250K   (hadir / kapasitas / sisa RAM)
// Baris 1: Ketik NIM + #      atau   NIM:225443053
void updateTampilanStandby(int hadir, uint32_t sisaRAM, const char* ketikanNIM = "") {
    lcd.setCursor(0, 0);
    lcd.printf("H:%02d/%02d RAM:%3uK", hadir, MAX_PESERTA, sisaRAM);
    lcd.setCursor(0, 1);
    if (strlen(ketikanNIM) == 0) {
        lcd.print("Ketik NIM + #   ");
    } else {
        lcd.printf("NIM:%-12.12s", ketikanNIM);
    }
}

void aksiAbsenBerhasil(const char* nim, const char* nama, const char* tipeAbsen, int hadir, uint32_t sisaRAM, bool darurat = false) {
    // Darurat -> LED merah menyala, absen normal -> LED hijau menyala
    digitalWrite(PIN_LED_HIJAU, darurat ? LOW : HIGH);
    digitalWrite(PIN_LED_MERAH, darurat ? HIGH : LOW);
    pintuServo.write(90);

    // Fase 1 (1,5 detik pertama): nama + jenis absen
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.printf("%-16.16s", nama);
    lcd.setCursor(0, 1);
    lcd.printf("%-16.16s", tipeAbsen);

    // Total 12 x 250 ms = 3 detik
    for (int i = 0; i < 12; i++) {
        if (darurat) {
            buzzerNada((i % 2 == 0) ? 1000 : 1500);
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }

    buzzerNada(0);
    pintuServo.write(0);
    digitalWrite(PIN_LED_HIJAU, LOW);
    digitalWrite(PIN_LED_MERAH, LOW);
    updateTampilanStandby(hadir, sisaRAM);
}

// Tampilkan dan berikan indikasi visual/audio ketika NIM tidak valid
// atau kapasitas ruangan sudah penuh.
void aksiAbsenGagal(int hadir, uint32_t sisaRAM) {
    pintuServo.write(0);
    digitalWrite(PIN_LED_HIJAU, LOW);
    digitalWrite(PIN_LED_MERAH, HIGH);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("AKSES DITOLAK");
    lcd.setCursor(0, 1);
    lcd.print("Coba lagi");

    buzzerNada(700);
    vTaskDelay(pdMS_TO_TICKS(700));
    buzzerNada(0);
    vTaskDelay(pdMS_TO_TICKS(300));

    digitalWrite(PIN_LED_MERAH, LOW);
    updateTampilanStandby(hadir, sisaRAM);
}

#endif