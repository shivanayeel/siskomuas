#include <Arduino.h>
#include <Keypad.h>
#include "config.h"
#include "memory_manager.h"
#include "file_manager.h"
#include "io_manager.h"

QueueHandle_t antreanAbsensi;

const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};
byte rowPins[ROWS] = {13, 12, 14, 27};
byte colPins[COLS] = {26, 25, 33, 32};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// CORE 0 (Prioritas Tinggi): Pembacaan Keypad 4x4 & Serial
void Task_InputAbsen(void* pvParameters) {
    String inputKeypad = "";
    String inputSerial = "";

    for (;;) {
        char key = keypad.getKey();
        if (key) {
            if (key == '#') {
                if (inputKeypad.length() > 0) {
                    PesanAntrean msg;
                    strncpy(msg.input, inputKeypad.c_str(), 19);
                    msg.input[19] = '\0';
                    xQueueSend(antreanAbsensi, &msg, portMAX_DELAY);
                    inputKeypad = "";
                }
            } else if (key == '*') {
                inputKeypad = "";
                updateTampilanStandby(hitungHadir(), getSisaRAM_KB(), "");
            } else if (key >= '0' && key <= '9') {
                if (inputKeypad.length() < 12) {
                    inputKeypad += key;
                    updateTampilanStandby(hitungHadir(), getSisaRAM_KB(), inputKeypad.c_str());
                }
            }
        }

        while (Serial.available() > 0) {
            char c = Serial.read();
            if (c == '\n' || c == '\r') {
                inputSerial.trim();
                if (inputSerial.length() > 0) {
                    PesanAntrean msg;
                    strncpy(msg.input, inputSerial.c_str(), 19);
                    msg.input[19] = '\0';
                    xQueueSend(antreanAbsensi, &msg, portMAX_DELAY);
                    inputSerial = "";
                }
            } else {
                inputSerial += c;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// CORE 1 (Prioritas Normal): Validasi Database, Alokasi Memori NIM, & Kendali Aktuator
void Task_ProsesDanAktuator(void* pvParameters) {
    PesanAntrean msg;
    for (;;) {
        if (flagDaruratISR) {
            flagDaruratISR = false;
            Serial.print("[INTERRUPT] Tombol Darurat Ditekan! Membuka pintu...\r\n");
            // Parameter terakhir (true) = aktifkan sirine buzzer
            aksiAbsenBerhasil("DARURAT-ISR", "Akses Darurat", "DARURAT", hitungHadir(), getSisaRAM_KB(), true);
        }

        if (xQueueReceive(antreanAbsensi, &msg, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (strcasecmp(msg.input, "LOG") == 0) {
                cetakSemuaLog();
                continue;
            }

            if (strcasecmp(msg.input, "RESET") == 0) {
                Serial.print("[SYSTEM] Melakukan reboot ESP32 untuk uji persistensi...\r\n");
                vTaskDelay(pdMS_TO_TICKS(500));
                esp_restart();
            }

            // Lookup nama di database berdasarkan NIM yang diinput
            String nama = getNamaPeserta(msg.input);
            if (nama.length() == 0) {
                Serial.printf("[GAGAL] NIM %s tidak terdaftar. Gagal, silahkan coba lagi.\r\n", msg.input);
                aksiAbsenGagal(hitungHadir(), getSisaRAM_KB());
                continue;
            }

            int idx = cariSlotNIM(msg.input);
            if (idx == -1) {
                // CHECK-IN: Alokasi blok memori 16 KB untuk NIM tersebut
                if (alokasiSesi(msg.input)) {
                    simpanStatusHadir();
                    catatLogCSV(msg.input, nama.c_str(), "CHECK-IN");
                    Serial.printf("[BERHASIL] Selamat pagi %s (%s) | Check-In | Sisa RAM: %u KB\r\n",
                                  nama.c_str(), msg.input, getSisaRAM_KB());
                    aksiAbsenBerhasil(msg.input, nama.c_str(), "CHECK-IN", hitungHadir(), getSisaRAM_KB());
                } else {
                    Serial.print("[GAGAL] Kapasitas ruangan penuh! Gagal, silahkan coba lagi.\r\n");
                    aksiAbsenGagal(hitungHadir(), getSisaRAM_KB());
                }
            } else {
                // CHECK-OUT: Bebaskan blok memori 16 KB milik NIM tersebut
                bebaskanSesi(idx);
                simpanStatusHadir();
                catatLogCSV(msg.input, nama.c_str(), "CHECK-OUT");
                Serial.printf("[BERHASIL] Selamat pagi %s (%s) | Check-Out | Sisa RAM: %u KB\r\n",
                              nama.c_str(), msg.input, getSisaRAM_KB());
                aksiAbsenBerhasil(msg.input, nama.c_str(), "CHECK-OUT", hitungHadir(), getSisaRAM_KB());
            }
        }
    }
}

void setup() {
    Serial.begin(115200);
    initMemoryManager();
    initFileManager();
    initIOManager();

    pulihkanStatusHadir();
    updateTampilanStandby(hitungHadir(), getSisaRAM_KB());

    Serial.print("\r\n=== SISTEM ABSENSI ESP32 + KEYPAD 4x4 SIAP ===\r\n");
    Serial.print("Ketik NIM di Keypad lalu '#', atau ketik LOG / RESET di Serial:\r\n");

    antreanAbsensi = xQueueCreate(5, sizeof(PesanAntrean));

    xTaskCreatePinnedToCore(Task_InputAbsen, "InputAbsen", 4096, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(Task_ProsesDanAktuator, "ProsesIO", 8192, NULL, 1, NULL, 1);
}

void loop() {
    vTaskDelete(NULL);
}