#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

#define MAX_PESERTA 20
#define UKURAN_BLOK_MEMORI 16384 // 16 KB per NIM aktif (alokasi dinamis Heap)

// Pin Hardware I/O
#define PIN_SERVO 18
#define PIN_LED_HIJAU 19
#define PIN_LED_MERAH 23
#define PIN_BTN_DARURAT 4  // Pin External Hardware Interrupt
#define PIN_BUZZER 17      // Buzzer alarm darurat

// Struktur data yang dialokasikan di Heap (hanya menyimpan NIM & waktu masuk)
struct SesiAbsensi {
    char nim[16];
    unsigned long waktuMasuk;
    uint8_t dummyPayload[UKURAN_BLOK_MEMORI - 24];
};

// Struktur pesan antar-Task menggunakan FreeRTOS Queue
struct PesanAntrean {
    char input[20];
};

#endif