# 02 — Arsitektur Program

Baca ±3 menit. Ini peta kode: siapa ngapain, dan alurnya.

## Peran proses

```
            ┌─────────────────────────────┐
            │   PARENT = SCHEDULER         │
            │   (src/scheduler.c)          │
            │   - punya tabel PCB          │
            │   - timer + handler signal   │
            │   - loop round-robin         │
            └───────────┬─────────────────┘
          fork()        │ kirim SIGSTOP / SIGCONT / SIGKILL
      ┌───────┬─────────┼─────────┬───────┐
      ▼       ▼         ▼         ▼       ...
   ┌─────┐ ┌─────┐   ┌─────┐   ┌─────┐
   │ P1  │ │ P2  │   │ P3  │   │ P4  │   CHILD = WORKER (src/worker.c)
   └──┬──┘ └──┬──┘   └──┬──┘   └──┬──┘   - kerja CPU-bound (hitung prima)
      └───────┴─────────┴─────────┘      - lapor progres lewat shared memory
                   mmap (SharedState)     - berhenti/jalan diatur kernel
```

- **Parent (scheduler)** tidak melakukan komputasi berat. Tugasnya: memutuskan
  giliran, mengirim signal, mencetak log, menghitung metrik.
- **Child (worker)** melakukan kerja nyata. Ia tidak tahu soal penjadwalan; ia
  cuma menghitung dan kebetulan di-*pause*/*resume* oleh kernel.

## Alur hidup program (urut)

1. **Setup** — pasang handler signal, buat *shared memory* (`mmap`), blokir
   signal (nanti hanya diterima saat tidur di `sigsuspend`).
2. **Create** — loop `fork()`. Tiap anak langsung `raise(SIGSTOP)` supaya
   berhenti di garis start. Parent menunggu tiap anak benar-benar berhenti
   (`waitpid(..., WUNTRACED)`) sebelum lanjut → tidak ada *race* saat start.
3. **Arm timer** — `setitimer` mulai memicu `SIGALRM` tiap *quantum*.
4. **Dispatch pertama** — proses `READY` pertama di-`SIGCONT`.
5. **Loop** — parent tidur di `sigsuspend` sampai ada signal:
   - `SIGALRM` → quantum habis → *preempt* yang jalan (`SIGSTOP`), pilih
     berikutnya (round-robin), *dispatch* (`SIGCONT`), reset timer.
   - `SIGCHLD` → ada anak selesai → *reap* (`waitpid WNOHANG`), lalu *early
     yield*: langsung dispatch berikutnya.
   - `SIGINT` (Ctrl+C) → *kill* semua anak, keluar bersih.
6. **Report** — cetak *Gantt chart* urutan eksekusi + tabel metrik.

## Process Control Block (PCB)

Didefinisikan di `include/pcb.h`. Satu entri per proses:

| Field | Guna |
|-------|------|
| `pid` | PID asli dari kernel |
| `name` | label `P1`..`Pn` |
| `state` | `NEW` / `READY` / `RUNNING` / `TERMINATED` |
| `work_total`, `work_done` | beban kerja & progres (dibaca dari shared mem) |
| `arrival_tick` | kapan proses masuk |
| `start_tick`, `finish_tick` | untuk metrik |
| `context_switches` | berapa kali dapat giliran CPU |

PCB adalah "catatan" OS tentang tiap proses — konsep inti di mata kuliah ini.

## Kenapa butuh shared memory (`mmap`)?

Setelah `fork()`, induk dan anak punya *address space* terpisah: variabel biasa
tidak terbagi. Supaya parent bisa membaca progres anak (untuk *progress bar* dan
mendeteksi anak hampir selesai), kita buat satu wilayah memori bersama dengan
`mmap(MAP_SHARED | MAP_ANONYMOUS)`. Anak menulis `work_done[slot]`, parent
membacanya. Ini contoh **IPC** (Inter-Process Communication) paling sederhana.

## State `NEW` dan arrival bertahap

Semua anak di-`fork()` di awal (biar PID-nya siap), tapi yang `arrival_tick`-nya
belum tiba diberi state `NEW` dan dibiarkan `SIGSTOP`. Tiap tick, scheduler
mengubah `NEW → READY` untuk yang waktunya sudah tiba (`admit_arrivals`).
Scheduler hanya memilih dari yang `READY`. Jadi proses yang "datang telat"
benar-benar tidak ikut dijadwalkan sampai waktunya — dan kalau belum ada yang
datang, CPU `IDLE` (wajar, bukan bug).
