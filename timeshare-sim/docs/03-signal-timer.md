# 03 — Signal & Timer: Detail yang Sering Ditanya

Baca ±4 menit. Ini bagian paling "dalam"; menguasai ini bikin kamu terlihat
paham, bukan sekadar nempel kode.

## Signal apa saja yang dipakai

| Signal | Dikirim oleh | Guna |
|--------|--------------|------|
| `SIGALRM` | kernel (dari `setitimer`) | penanda satu *quantum* habis = satu tick |
| `SIGSTOP` | parent → child | *preempt*: bekukan proses yang jalan |
| `SIGCONT` | parent → child | *dispatch*: lanjutkan proses berikutnya |
| `SIGCHLD` | kernel → parent | ada anak yang keluar (selesai) |
| `SIGINT` | user (Ctrl+C) → parent | minta berhenti; kita *kill* semua anak |

`SIGSTOP` dan `SIGKILL` istimewa: **tidak bisa** di-*block* atau di-*handle*
oleh proses target — kernel yang menegakkannya. Itulah kenapa pakai keduanya:
jaminan proses benar-benar berhenti / mati.

## `setitimer(ITIMER_REAL)` — kenapa REAL?

`ITIMER_REAL` menghitung *wall-clock time* (waktu dinding) dan mengirim
`SIGALRM`. Dipilih `REAL` (bukan `VIRTUAL`/`PROF`) karena parent kebanyakan
**tidur** di `sigsuspend`, tidak memakai CPU. Timer berbasis waktu-CPU tidak akan
jalan saat parent idle; timer REAL tetap berdetak. `it_interval` di-set sama
dengan `it_value` supaya timer berulang otomatis tiap quantum.

Saat *dispatch* proses baru, timer di-**reset** (`arm_timer`) supaya proses itu
dapat quantum penuh, bukan sisa jatah proses sebelumnya.

## Async-signal-safety: kenapa handler-nya cuma 1 baris

Aturan penting: di dalam *signal handler* **hanya boleh** memanggil fungsi yang
"async-signal-safe". `printf`, `malloc`, mengubah banyak variabel — **tidak
aman**, karena handler bisa menyela program di tengah fungsi tersebut dan
merusak state.

Solusi standar (yang dipakai di sini):

```c
static volatile sig_atomic_t flag_alarm = 0;
static void h_alarm(int s){ (void)s; flag_alarm = 1; }   // cuma set flag
```

- `volatile` → compiler tidak boleh meng-*cache* nilainya; selalu baca ulang.
- `sig_atomic_t` → tipe yang dijamin dibaca/ditulis dalam satu operasi utuh,
  tidak setengah-setengah.

Handler hanya menaikkan flag. Semua kerja berat (print, ubah PCB, kirim signal)
dilakukan **main loop**, saat signal sedang di-*block* → aman dari *race*.

## `sigsuspend` vs `pause` — kenapa penting

Ada *race condition* klasik: kalau kita cek `if (flag) ...` lalu `pause()`,
signal bisa datang **di antara** keduanya; flag ke-set tapi kita sudah terlanjur
tidur dan ketinggalan. `sigsuspend(mask)` menyelesaikan ini secara **atomik**:
ia memasang *mask* dan tidur dalam satu langkah tak-terpisah.

Polanya:

1. Di awal, `sigprocmask(SIG_BLOCK, ...)` memblokir `SIGALRM`/`SIGCHLD`/`SIGINT`.
2. Main loop memanggil `sigsuspend(idle_mask)` dengan mask yang **membuka**
   signal itu — jadi signal hanya diterima tepat saat kita tidur, lalu
   otomatis di-block lagi begitu bangun. Tidak ada celah untuk kehilangan event.

## `waitpid`: dua mode, dua tujuan

- **`WUNTRACED` (saat start)** — setelah `fork()` + `raise(SIGSTOP)`, parent
  pakai `waitpid(pid, &st, WUNTRACED)` untuk **menunggu sampai anak benar-benar
  berhenti** sebelum menyalakan timer. Tanpa ini, bisa terjadi anak belum sempat
  berhenti saat scheduler sudah mulai → *race* di awal. Dengan ini, semua proses
  rapi di garis start.
- **`WNOHANG` (saat jalan)** — saat `SIGCHLD` datang, parent pakai
  `waitpid(-1, &st, WNOHANG)` dalam loop untuk **memanen semua** anak yang sudah
  keluar tanpa ikut tertahan/*blocking*. Ini mencegah *zombie process* (anak
  yang sudah mati tapi belum di-*reap* induknya).

## Clean shutdown (Ctrl+C)

Saat `SIGINT`, parent: matikan timer, lalu untuk tiap anak yang masih hidup
kirim `SIGCONT` **lalu** `SIGKILL`. Kenapa `SIGCONT` dulu? Proses yang sedang
`SIGSTOP` tidak akan memproses `SIGKILL` sampai ia "berjalan" lagi — jadi kita
bangunkan dulu baru bunuh. Hasilnya: tidak ada *orphan* (anak tanpa induk) atau
*zombie* yang tertinggal. Bisa dibuktikan dengan `ps` setelah Ctrl+C.
