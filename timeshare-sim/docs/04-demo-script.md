# 04 — Skrip Video Demo (target 7–8 menit)

Panduan rekaman. Angka waktu cuma patokan, santai saja.

## Persiapan sebelum rekam

- Terminal font besar (biar kebaca di video).
- Sudah `make` sekali (atau tunjukkan proses build di video).
- Quantum `1000` ms enak buat direkam (perpindahan kelihatan, tidak terlalu cepat).
- Kalau mau demo *split-screen* (opsional tapi keren), siapkan `tmux` atau dua
  jendela terminal berdampingan.

## Alur segmen

### 1. Intro + bukti OS (0:00–1:15)
Jelaskan tujuan: simulasi *time-sharing* — satu CPU dibagi ke banyak proses.
Lalu tunjukkan OS beneran:
```bash
uname -a
lsb_release -a
gcc --version
```
Ini mengcover kriteria **Instalasi OS (30%)**.

### 2. Konsep singkat (1:15–2:30)
Buka `docs/02-arsitektur.md`, tunjukkan diagram parent/child. Ucapkan kalimat
kunci: *"Timer memberi tahu kapan berpindah, signal mengerjakan perpindahannya,
round-robin menentukan giliran siapa."* Sebut 4 signal: SIGALRM, SIGSTOP,
SIGCONT, SIGCHLD.

### 3. Walkthrough kode (2:30–5:15)
Buka file, fokus 4 titik (jangan baca semua baris):
1. `src/scheduler.c` — `fork()` + `raise(SIGSTOP)` + `waitpid(WUNTRACED)`
   (semua proses mulai rapi di antrean).
2. `src/scheduler.c` — handler signal yang cuma set `flag` + `sigsuspend`
   (jelaskan async-signal-safety: kenapa `printf` tidak boleh di handler).
3. `src/scheduler.c` — `setitimer(ITIMER_REAL)` dan kenapa REAL.
4. `src/scheduler.c` — blok `flag_alarm` (preempt→dispatch) dan `flag_child`
   (reap `WNOHANG` → early yield). Tunjuk juga `mmap` di `worker.c`.

Bahan jawaban detail ada di `docs/03-signal-timer.md`.

### 4. Live demo (5:15–7:30)
Build ulang biar terlihat bersih:
```bash
make clean && make
```

**Demo A — round-robin + preempt + early yield (semua arrival 0):**
```bash
./timeshare -q 1000 -w 4,2,3
```
Tunjuk: P1 di-PREEMPT saat quantum habis, P2 EXIT lebih cepat (early yield),
lalu Gantt chart + metrik di akhir.

**Demo B — arrival bertahap (kasus kelas yang arrival-nya beda):**
```bash
./timeshare -q 1000 -w 5,3,4,2 -a 0,0,2,3
```
Tunjuk: P3/P4 masih `NEW` di awal, baru "arrived" saat tick kedatangannya;
bahkan bisa ada cell `idle` di Gantt saat belum ada proses yang datang. Bagus
untuk menunjukkan pemahaman.

**(Opsional) Demo C — bukti kernel benar-benar stop/continue (split-screen):**
Panel kiri:
```bash
./timeshare -q 2000 -w 10,10,10,10
```
Panel kanan:
```bash
watch -n 0.5 'ps -o pid,ppid,stat,comm --ppid $(pgrep -o -f "./timeshare")'
```
Tunjuk kolom `STAT` tiap anak berganti antara `R`/`R+` (running) dan `T`
(stopped). Ini bukti paling kuat bahwa ini time-sharing nyata, bukan simulasi.

**(Opsional) Demo D — clean shutdown:**
Jalankan run panjang, tekan `Ctrl+C`, lalu:
```bash
pgrep -a timeshare        # kosong = tidak ada orphan
```

### 5. Penutup (7:30–8:00)
Ringkas: *preemptive multitasking* dibangun dari **timer** (kapan) + **signal**
(bagaimana), dijadwalkan **round-robin** (giliran). Sebut bahwa proses anak
adalah proses OS asli yang di-*pause*/*resume* kernel. Selesai.

## Checklist sebelum upload
- [ ] Video 1080p, audio jelas, durasi 5–10 menit.
- [ ] Zip berisi: `src/`, `include/`, `Makefile`, `README.md`, `docs/`,
      executable `timeshare`, dan video (atau link OneDrive kampus).
- [ ] Cek ulang `Soal.pdf` sebelum submit ke Binusmaya.
