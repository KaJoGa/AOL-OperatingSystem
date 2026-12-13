# 01 — Konsep: Time-Sharing & Round-Robin

Baca ±3 menit. Tujuannya biar kamu bisa ngomong lancar soal "kenapa" di video.

## Apa itu time-sharing?

Satu CPU hanya bisa menjalankan satu proses pada satu waktu. **Time-sharing**
membuat banyak proses *seolah* jalan bersamaan dengan cara memberi tiap proses
jatah waktu kecil (*time slice* / *quantum*) secara bergiliran. Pergantian
terjadi sangat cepat sehingga terasa paralel. Inilah dasar *multitasking* di OS
modern.

Dua bahan yang dibutuhkan OS untuk melakukannya:

1. **Timer** — untuk tahu *kapan* jatah waktu sebuah proses habis.
2. **Mekanisme menghentikan & melanjutkan proses** — untuk *berpindah* dari satu
   proses ke proses lain (*context switch*).

Tugas ini memakai keduanya: `setitimer` sebagai timer, dan signal
`SIGSTOP`/`SIGCONT` sebagai mekanisme berhenti/lanjut.

## Kenapa ini "nyata", bukan simulasi pura-pura

Pendekatan gampang (tapi lemah) adalah satu program dengan satu `for` loop yang
pura-pura bergantian. Di sini tidak begitu:

- Tiap "proses" adalah **proses OS asli** hasil `fork()`, punya PID sendiri dan
  *address space* sendiri.
- Yang menghentikan & melanjutkan mereka adalah **kernel Linux**, lewat signal
  `SIGSTOP`/`SIGCONT`. Program kita cuma *memberi perintah*; kernel yang
  benar-benar men-*stop*/-*resume* proses.
- Bisa dibuktikan dari luar: jalankan `ps`, kolom `STAT` proses anak berubah
  antara `R` (running) dan `T` (stopped). Lihat `docs/04` untuk demo ini.

Jadi yang kita bangun adalah *preemptive multitasking* beneran di atas Linux,
bukan animasi.

## Round-Robin (RR)

Kebijakan penjadwalan yang dipakai: **giliran melingkar**. Semua proses yang
`READY` berbaris dalam satu lingkaran; tiap proses dapat satu *quantum*, lalu
giliran pindah ke proses berikutnya, terus berputar: P1 → P2 → P3 → P1 → ...

- Kalau sebuah proses **belum selesai** saat quantum habis → di-*preempt*
  (`SIGSTOP`), kembali ke belakang antrean.
- Kalau sebuah proses **selesai** sebelum quantum habis → *early yield*:
  langsung lepas CPU, proses berikutnya jalan (tidak perlu nunggu sisa waktu).

RR adalah kebijakan klasik untuk sistem *time-sharing* karena **adil**: tidak
ada proses yang kelaparan, semua kebagian giliran secara merata.

## Istilah metrik (muncul di output akhir)

- **Arrival** — tick saat proses masuk sistem (bisa diatur dengan `-a`).
- **Response time** — jeda dari *arrival* sampai pertama kali dapat CPU.
- **Turnaround time** — jeda dari *arrival* sampai proses selesai.
- **Waiting time** — total waktu nunggu di antrean (turnaround dikurangi waktu
  jalan di CPU).

Satu kalimat kunci untuk video: *"Timer memberi tahu kapan harus berpindah,
signal mengerjakan perpindahannya, round-robin menentukan giliran siapa."*
