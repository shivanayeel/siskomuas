#ifndef MEMORY_MANAGER_H
#define MEMORY_MANAGER_H

#include "config.h"

SesiAbsensi* slotSesi[MAX_PESERTA];

void initMemoryManager() {
    for (int i = 0; i < MAX_PESERTA; i++) {
        slotSesi[i] = nullptr;
    }
}

int cariSlotNIM(const char* nim) {
    for (int i = 0; i < MAX_PESERTA; i++) {
        if (slotSesi[i] != nullptr && strcmp(slotSesi[i]->nim, nim) == 0) {
            return i;
        }
    }
    return -1;
}

int hitungHadir() {
    int count = 0;
    for (int i = 0; i < MAX_PESERTA; i++) {
        if (slotSesi[i] != nullptr) count++;
    }
    return count;
}

// Alokasi blok memori 16 KB di Heap untuk NIM yang melakukan Check-In
bool alokasiSesi(const char* nim) {
    for (int i = 0; i < MAX_PESERTA; i++) {
        if (slotSesi[i] == nullptr) {
            slotSesi[i] = (SesiAbsensi*) pvPortMalloc(sizeof(SesiAbsensi));
            if (slotSesi[i] != nullptr) {
                strncpy(slotSesi[i]->nim, nim, 15);
                slotSesi[i]->nim[15] = '\0';
                slotSesi[i]->waktuMasuk = millis() / 1000;
                return true;
            }
            return false;
        }
    }
    return false;
}

// Dealokasi blok memori dari Heap saat NIM melakukan Check-Out
bool bebaskanSesi(int index) {
    if (index >= 0 && index < MAX_PESERTA && slotSesi[index] != nullptr) {
        vPortFree(slotSesi[index]);
        slotSesi[index] = nullptr;
        return true;
    }
    return false;
}

uint32_t getSisaRAM_KB() {
    return esp_get_free_heap_size() / 1024;
}

#endif