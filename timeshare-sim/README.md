# Time-Sharing System Simulation (C, Signals & Timers)

Tugas AOL Operating System.

Program ini mensimulasikan **time-sharing nyata** di Linux: sebuah *scheduler*
(proses induk) membagi CPU ke beberapa proses anak asli (`fork()`) secara
*round-robin*, memakai **timer** (`setitimer`/`SIGALRM`) dan **signal**
(`SIGSTOP`/`SIGCONT`/`SIGCHLD`/`SIGINT`).

## Build

```bash
sudo apt update && sudo apt install build-essential   # gcc + make
make
```

Kompilasi bersih tanpa warning (`-Wall -Wextra -O2`).

## Run

```bash
./timeshare                              # demo bawaan: -w 6,3,5,2, semua arrival 0
./timeshare -q 1000                      # quantum 1 detik (enak buat direkam)
./timeshare -q 1000 -w 4,2,3             # beban kerja kustom
./timeshare -q 1000 -w 5,3,4,2 -a 0,0,2,3   # proses datang bertahap (arrival)
make demo                                # shortcut skenario arrival bertahap
```

Opsi:

| Flag | Arti | Default |
|------|------|---------|
| `-q ms` | panjang *quantum* (ms) | 400 |
| `-w a,b,c` | beban kerja tiap proses (work unit) | `6,3,5,2` |
| `-a a,b,c` | *arrival tick* tiap proses | semua `0` |
| `-n` | matikan warna | warna otomatis di terminal |
| `-h` | bantuan | |

Jumlah proses mengikuti panjang `-w`. Satu *work unit* = menghitung bilangan
prima dalam satu jendela angka besar (kerja CPU nyata, bisa di-*preempt* kapan
saja oleh kernel).

## Struktur

```
timeshare-sim/
├── include/   pcb.h, scheduler.h, worker.h   # struct & kontrak antar modul
├── src/       main.c      # parse argumen (-q -w -a), bangun Config
│              scheduler.c # handler signal, timer, loop round-robin, metrik
│              worker.c    # kerja CPU-bound proses anak + lapor progres
├── Makefile
├── README.md
└── docs/      01..04 (panduan ringkas untuk dibaca & bahan video)
```

## Dokumentasi (baca sebelum rekam video)

- `docs/01-konsep.md` — apa itu time-sharing & round-robin, kenapa ini "nyata".
- `docs/02-arsitektur.md` — alur induk/anak, PCB, shared memory, diagram.
- `docs/03-signal-timer.md` — kenapa `sigaction`/`sigsuspend`, `WUNTRACED`, `WNOHANG`.
- `docs/04-demo-script.md` — skrip video 7–8 menit + trik demo *split-screen*.
- `docs/05-command-cheatsheet.md` — semua command siap copy-paste + kombinasi.
- `docs/06-kenapa-round-robin.md` — alasan pilih RR + perbandingan algoritma lain.

## Yang sudah diuji

- Kompilasi bersih tanpa warning di gcc 13 (Ubuntu).
- *Round-robin* + *preempt* saat quantum habis (`SIGSTOP`).
- *Early yield*: proses selesai sebelum quantum habis → `SIGCHLD` → langsung
  *dispatch* berikutnya, timer di-*reset*.
- *Arrival* bertahap: proses `NEW` baru masuk antrean saat tick kedatangannya;
  CPU bisa `IDLE` kalau belum ada yang datang.
- `Ctrl+C`: semua anak di-*kill*, tidak ada *orphan* / *zombie*.
