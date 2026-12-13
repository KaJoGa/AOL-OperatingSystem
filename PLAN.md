# Project Plan: Simulasi Sistem Time-Sharing di Linux (C, Signals & Timers)

Dokumen ini berisi rencana teknis, arsitektur sistem, roadmap pengerjaan, dan skrip demo untuk tugas praktikum Sistem Operasi (FM-BINUS-AE-FSM-144/R1).

---

## 1. Ringkasan Tugas & Bobot Penilaian

* **Platform:** Linux / UNIX + GCC (bahasa C)
* **Topik:** Simulasi sistem *time-sharing* menggunakan *signals* dan *timers*
* **Deliverables:** Source code, executable hasil kompilasi, dan video demo + penjelasan (durasi 5–10 menit) dalam satu file `.zip` (atau link OneDrive universitas jika ukuran file melebihi batas Binusmaya).
* **Rubrik Penilaian:**
  * Instalasi Sistem Operasi: **30%**
  * Penulisan Program dalam Bahasa C: **40%**
  * Penjelasan Program secara Komprehensif: **30%**

---

## 2. Konsep Utama & Peningkatan Teknis (Upgrade)

Proyek ini menggunakan pendekatan **OS-level time-sharing nyata** (bukan simulasi *looping* di satu *thread*). *Parent process* berperan sebagai *Round-Robin Scheduler*, sedangkan *child processes* hasil `fork()` adalah proses nyata yang dijeda dan dilanjutkan oleh kernel Linux lewat sinyal `SIGSTOP` dan `SIGCONT`.

### Poin Teknis Kunci
1. **Async-Signal-Safety (`sigaction` + `sigsuspend`):**
   * *Signal handler* (`SIGALRM`, `SIGCHLD`, `SIGINT`) **tidak boleh** memanggil `printf()` atau memodifikasi *struct* PCB secara langsung.
   * *Handler* hanya mengubah *flag* bertipe `volatile sig_atomic_t`. *Main loop* pada *parent* menunggu sinyal dengan `sigsuspend()`, lalu mengeksekusi *context switch* dan mencetak log secara aman.
2. **Bebas *Race Condition* saat `fork()`:**
   * Setiap *child* langsung memanggil `raise(SIGSTOP)` di baris pertama setelah `fork()`.
   * *Parent* menunggu seluruh *child* benar-benar berhenti menggunakan `waitpid(pid, &status, WUNTRACED)` sebelum menyalakan *timer*, sehingga semua proses mulai dengan rapi di *state* `READY`.
3. **IPC dengan Shared Memory (`mmap`):**
   * Karena *child process* memiliki *address space* terpisah, gunakan `mmap(..., MAP_SHARED | MAP_ANONYMOUS, -1, 0)` untuk berbagi progres kerja (*work_done* vs *work_total*) ke *parent*.
   * *Child* melakukan komputasi nyata (misalnya perhitungan bilangan prima / iterasi CPU-bound) dan memperbarui progresnya secara berkala.
4. **Penggunaan `ITIMER_REAL`:**
   * Menggunakan `setitimer(ITIMER_REAL, ...)` agar *timer* berjalan berdasarkan *wall-clock time* meskipun *parent process* sedang tidur di `sigsuspend()`.
5. **Early Yield / Timer Reset saat `SIGCHLD`:**
   * Jika proses yang sedang `RUNNING` selesai sebelum *quantum* habis, `SIGCHLD` langsung membangunkan *parent*. *Parent* melakukan *reaping* dengan `waitpid(-1, &status, WNOHANG)` (mencegah *zombie process*), mereset *timer*, dan langsung men-*dispatch* proses berikutnya.
6. **Clean Shutdown (`SIGINT`):**
   * Jika user menekan `Ctrl+C`, *parent* mengirim `SIGKILL` ke semua *child* yang masih hidup agar tidak menyisakan *orphan process*.

---

## 3. Desain Arsitektur & Struktur File

### Struktur Direktori
```text
timeshare-sim/
├── include/
│   └── pcb.h           # Definisi struct PCB, SharedState, dan konstanta
├── src/
│   ├── main.c          # Parsing argumen CLI (-q), inisialisasi, dan entry point
│   ├── scheduler.c     # Signal handlers, setitimer, Round-Robin loop, logging & metrik
│   └── worker.c        # Logika komputasi nyata untuk child process
├── Makefile            # Build automation (gcc -Wall -Wextra -O2)
└── README.md           # Cara compile, menjalankan, dan penjelasan singkat
```

### Struktur Data PCB (Process Control Block)
* `pid_t pid`: Process ID dari kernel
* `char name[8]`: Label proses (`P1`, `P2`, `P3`, `P4`)
* `enum State`: `READY`, `RUNNING`, `TERMINATED`
* `long work_total`: Total beban kerja (dibuat heterogen: ringan, sedang, berat)
* `long work_done`: Dibaca dari *shared memory* (`mmap`)
* `int arrival_tick`, `start_tick`, `finish_tick`: Untuk menghitung metrik penjadwalan
* `int context_switches`: Jumlah perpindahan konteks yang dialami proses

### Format Output Terminal
Setiap *tick* `SIGALRM`, cetak log terstruktur dengan warna ANSI secukupnya:

```text
================ [ TICK #04 | t = 4.0s | Quantum = 1000ms ] ================
Event : SIGALRM -> Preempt P1 (SIGSTOP) | Dispatch P2 (SIGCONT)

PID     NAME   STATE       PROGRESS            SWITCHES
12401   P1     READY       [######----]  62%   2
12402   P2     RUNNING     [####------]  40%   2   <-- ACTIVE
12403   P3     READY       [##--------]  21%   1
12404   P4     TERMINATED  [##########] 100%   1   (reaped via SIGCHLD)
```

Di akhir eksekusi, tampilkan:
* **ASCII Gantt Chart** urutan eksekusi proses per *tick*.
* **Summary Metrics:** *Turnaround Time*, *Waiting Time*, *Response Time*, dan total *Context Switches*.

### Perintah Split-Terminal untuk "Killer Demo"
Buka dua panel terminal berdampingan (`tmux` atau 2 jendela):
* **Panel Kiri:** `./timeshare -q 1000`
* **Panel Kanan:**
  ```bash
  watch -n 0.5 'ps -o pid,ppid,stat,pcpu,time,comm --ppid $(pgrep -f timeshare)'
  ```
  *Tujuan:* Memperlihatkan secara *live* bahwa kolom `STAT` pada kernel Linux benar-benar berubah antara **`R+` (Running)** dan **`T` (Stopped)**.

---

## 4. Roadmap & Checklist Pengerjaan

### Fase 1: Setup Linux & GCC (Target: 30% Nilai)
- [ ] Install Linux (Ubuntu/Debian) di Virtual Machine (VirtualBox / VMware).
- [ ] Ambil *screenshot* / klip singkat proses instalasi OS sebagai bukti.
- [ ] Install toolchain C: `sudo apt update && sudo apt install build-essential`.
- [ ] Verifikasi environment dengan `uname -a`, `lsb_release -a`, dan `gcc --version`.

### Fase 2: Core Prototype (IPC & Signals)
- [ ] Buat struktur direktori dan `Makefile`.
- [ ] Implementasikan *shared memory* dengan `mmap`.
- [ ] Implementasikan `fork()` + `raise(SIGSTOP)` + `waitpid(WUNTRACED)`.
- [ ] Uji coba *parent* menyalakan dan menghentikan satu *child* dengan `SIGCONT` / `SIGSTOP`.

### Fase 3: Timer, Scheduler & Visualisasi (Target: 40% Nilai)
- [ ] Registrasikan `sigaction()` untuk `SIGALRM`, `SIGCHLD`, dan `SIGINT`.
- [ ] Implementasikan `setitimer(ITIMER_REAL)` dan *main loop* berbasis `sigsuspend()`.
- [ ] Implementasikan antrean *Round-Robin* (*Circular Queue*) untuk 4 proses dengan beban kerja berbeda.
- [ ] Tambahkan parsing argumen CLI (`-q <ms>`) untuk mengatur *quantum*.
- [ ] Tambahkan tampilan tabel PCB, *progress bar*, *ASCII Gantt Chart*, dan *Summary Metrics*.
- [ ] Pastikan kompilasi bersih tanpa *warning* dengan `gcc -Wall -Wextra -O2`.

### Fase 4: Testing Edge Cases
- [ ] Uji perbandingan *quantum* besar (`-q 1000` / `2000`) vs kecil (`-q 300`).
- [ ] Verifikasi *early yield* saat *child* selesai sebelum *quantum* habis.
- [ ] Uji `Ctrl+C` di tengah eksekusi dan pastikan tidak ada *orphan/zombie process* di `ps`.
- [ ] Uji demo *split-screen* dengan `watch ps` untuk memastikan status `R`/`T` terbaca jelas.

### Fase 5: Rekaman Video & Packaging (Target: 30% Nilai)
- [ ] Rekam video 1080p dengan audio jelas (durasi target: **7–8 menit**).
- [ ] Siapkan paket `.zip` berisi: `src/`, `include/`, `Makefile`, `README.md`, *executable* `timeshare`, dan video (atau link OneDrive universitas).
- [ ] Cek ulang semua persyaratan di `Soal.pdf` sebelum upload ke Binusmaya.

---

## 5. Blueprint Video Demo & Penjelasan (Target: 7–8 Menit)

| Segmen | Durasi | Isi & Visual di Layar |
| :--- | :--- | :--- |
| **1. Intro & Bukti Instalasi OS** | 0:00 – 1:15 | Perkenalan singkat + tujuan proyek. Tampilkan *montage*/*slide* instalasi Linux VM dan instalasi `gcc`, lalu jalankan `uname -a`, `lsb_release -a`, dan `gcc --version` secara *live*. |
| **2. Konsep Arsitektur** | 1:15 – 2:30 | Tampilkan diagram alur sederhana: *Parent Scheduler* -> `fork()` -> *Child Processes*, kontrol via `SIGSTOP`/`SIGCONT`, pemicu `setitimer` (`SIGALRM`) & `SIGCHLD`, serta `mmap`. |
| **3. Walkthrough Kode C** | 2:30 – 5:15 | Buka kode dengan font besar. Fokus pada 4 blok inti: (1) `mmap` & `fork()` + `raise(SIGSTOP)`, (2) `sigaction()` & *async-signal-safety*, (3) `setitimer(ITIMER_REAL)` & `sigsuspend()`, (4) Logika *Round-Robin* & *reaping* `SIGCHLD` (`WNOHANG`). |
| **4. Live Demo (Split Screen)** | 5:15 – 7:30 | Jalankan `make clean && make`. Jalankan `./timeshare -q 1000` di panel kiri dan `watch ps` di panel kanan. Tunjuk transisi `R` <-> `T`, proses yang selesai duluan, hingga Gantt Chart & metrik muncul. Lakukan 1 kali *run* cepat dengan `-q 300`. |
| **5. Penutup** | 7:30 – 8:00 | Ringkas cara kerja *preemptive multitasking* menggunakan *signals* dan *timers*, lalu tutup. |