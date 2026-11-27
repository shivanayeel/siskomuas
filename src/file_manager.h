#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include <LittleFS.h>
#include <Preferences.h>
#include "memory_manager.h"

bool fsTersedia = false;
Preferences prefs;
String logCadanganRAM = "Waktu_Detik,NIM,Nama,Status,Sisa_RAM_KB\n";

struct DataPeserta {
    const char* nim;
    const char* nama;
};

// Master database NIM dan Nama anggota kelompok
const DataPeserta DAFTAR_PESERTA[] = {
    {"225443053", "Shiva Nayla Zahra"},
    {"225443006", "Dhia Athalla"},
    {"225443009", "Fatih Akmal"},
    {"225443010", "Joel Martunas L"},
    {"225443022", "Naufal Rabbani"}
};
const int JUMLAH_PESERTA_VALID = 5;

void initFileManager() {
    // Coba mount tanpa memformat dulu agar data tidak terhapus saat reboot
    if (LittleFS.begin(false) || LittleFS.begin(true)) {
        fsTersedia = true;
        if (!LittleFS.exists("/daftar_peserta.txt")) {
            File f = LittleFS.open("/daftar_peserta.txt", "w");
            if (f) {
                for (int i = 0; i < JUMLAH_PESERTA_VALID; i++) {
                    f.printf("%s,%s\n", DAFTAR_PESERTA[i].nim, DAFTAR_PESERTA[i].nama);
                }
                f.close();
            }
        }
        if (!LittleFS.exists("/log_absensi.csv")) {
            File f = LittleFS.open("/log_absensi.csv", "w");
            if (f) {
                f.println("Waktu_Detik,NIM,Nama,Status,Sisa_RAM_KB");
                f.close();
            }
        }

        // Inisialisasi cache buffer LittleFS sejak boot
        File fWarmup = LittleFS.open("/log_absensi.csv", "a");
        if (fWarmup) {
            fWarmup.close();
        }
    } else {
        fsTersedia = false;
    }
}

// Lookup nama peserta dari database berdasarkan NIM
String getNamaPeserta(const char* nim) {
    if (fsTersedia) {
        File f = LittleFS.open("/daftar_peserta.txt", "r");
        if (f) {
            while (f.available()) {
                String line = f.readStringUntil('\n');
                line.trim();
                int koma = line.indexOf(',');
                if (koma > 0) {
                    String fileNIM = line.substring(0, koma);
                    if (fileNIM.equals(nim)) {
                        String fileNama = line.substring(koma + 1);
                        f.close();
                        return fileNama;
                    }
                }
            }
            f.close();
            return "";
        }
    }

    for (int i = 0; i < JUMLAH_PESERTA_VALID; i++) {
        if (strcmp(DAFTAR_PESERTA[i].nim, nim) == 0) {
            return String(DAFTAR_PESERTA[i].nama);
        }
    }
    return "";
}

void simpanStatusHadir() {
    String daftarAktif = "";
    for (int i = 0; i < MAX_PESERTA; i++) {
        if (slotSesi[i] != nullptr) {
            daftarAktif += String(slotSesi[i]->nim) + "\n";
        }
    }

    // Simpan ke LittleFS (/status_hadir.txt)
    if (fsTersedia) {
        File f = LittleFS.open("/status_hadir.txt", "w");
        if (f) {
            f.print(daftarAktif);
            f.close();
        }
    }

    // Simpan juga ke partisi NVS Flash (tahan reboot di Wokwi maupun ESP32 fisik)
    prefs.begin("absensi", false);
    prefs.putString("hadir", daftarAktif);
    prefs.end();
}

void pulihkanStatusHadir() {
    String daftarAktif = "";

    // 1. Coba baca dari file /status_hadir.txt di LittleFS
    if (fsTersedia && LittleFS.exists("/status_hadir.txt")) {
        File f = LittleFS.open("/status_hadir.txt", "r");
        if (f) {
            while (f.available()) {
                daftarAktif += (char)f.read();
            }
            f.close();
        }
    }

    // 2. Jika LittleFS kosong saat simulasi reboot, ambil dari partisi NVS Flash
    if (daftarAktif.length() == 0) {
        prefs.begin("absensi", true);
        daftarAktif = prefs.getString("hadir", "");
        prefs.end();
    }

    // Alokasi ulang blok memori 16 KB untuk setiap NIM yang dipulihkan
    int start = 0;
    while (start < daftarAktif.length()) {
        int end = daftarAktif.indexOf('\n', start);
        if (end == -1) end = daftarAktif.length();

        String nim = daftarAktif.substring(start, end);
        nim.trim();
        start = end + 1;

        if (nim.length() > 0) {
            alokasiSesi(nim.c_str());
        }
    }
}

void catatLogCSV(const char* nim, const char* nama, const char* status) {
    char baris[96];
    snprintf(baris, sizeof(baris), "%lu,%s,%s,%s,%u\n", millis() / 1000, nim, nama, status, getSisaRAM_KB());
    logCadanganRAM += baris;

    if (fsTersedia) {
        File f = LittleFS.open("/log_absensi.csv", "a");
        if (f) {
            f.print(baris);
            f.close();
        }
    }
}

void cetakSemuaLog() {
    Serial.print("\r\n=== ISI FILE /log_absensi.csv ===\r\n");
    Serial.print("Waktu(s) | NIM       | Nama                 | Status    | Sisa RAM\r\n");
    Serial.print("-------------------------------------------------------------------\r\n");

    String sumberData = "";
    if (fsTersedia) {
        File f = LittleFS.open("/log_absensi.csv", "r");
        if (f) {
            while (f.available()) {
                sumberData += (char)f.read();
            }
            f.close();
        }
    } else {
        sumberData = logCadanganRAM;
    }

    int start = 0;
    while (start < sumberData.length()) {
        int end = sumberData.indexOf('\n', start);
        if (end == -1) end = sumberData.length();

        String baris = sumberData.substring(start, end);
        baris.trim();
        start = end + 1;

        if (baris.length() == 0 || baris.startsWith("Waktu_Detik")) continue;

        int c1 = baris.indexOf(',');
        int c2 = baris.indexOf(',', c1 + 1);
        int c3 = baris.indexOf(',', c2 + 1);
        int c4 = baris.indexOf(',', c3 + 1);

        if (c1 > 0 && c2 > c1 && c3 > c2 && c4 > c3) {
            String waktu  = baris.substring(0, c1);
            String nim    = baris.substring(c1 + 1, c2);
            String nama   = baris.substring(c2 + 1, c3);
            String status = baris.substring(c3 + 1, c4);
            String ram    = baris.substring(c4 + 1);

            Serial.printf("%-8s | %-9s | %-20s | %-9s | %s KB\r\n",
                          waktu.c_str(), nim.c_str(), nama.c_str(), status.c_str(), ram.c_str());
        }
    }
    Serial.print("===================================================================\r\n\r\n");
}

#endif