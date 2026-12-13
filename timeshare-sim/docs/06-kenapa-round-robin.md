# 06 — Kenapa Round Robin? (Perbandingan Algoritma)

Baca ±4 menit. Ini bahan jawaban kalau dosen tanya "kenapa RR, bukan yang lain".
Inti jawabannya: **tidak ada algoritma scheduling yang terbaik mutlak** — semua
trade-off. RR dipilih karena paling cocok dengan yang diminta soal:
*"simulate a time-sharing system by using signals and timers"*.

## Alasan utama: soal minta TIME-SHARING

Kata "time-sharing" mengunci pilihan. Sistem time-sharing (interaktif, banyak
proses berbagi satu CPU supaya terasa jalan bersamaan) secara buku teks
dipasangkan dengan Round Robin, karena mekanismenya memang itu:

- Time-sharing butuh **preemption berbasis timer**: tiap proses dapat jatah
  waktu (*quantum*), lalu dipaksa bergiliran. Itu persis definisi RR.
- Dua mekanisme yang diminta soal — **timer** (`SIGALRM`) dan **signal**
  (`SIGSTOP`/`SIGCONT`) — justru komponen yang RR butuhkan: timer untuk mengukur
  quantum, signal untuk *context switch*. Jadi RR bukan cuma cocok, tapi
  **memaksa kita memakai kedua mekanisme yang dinilai di soal**.

Banyak algoritma lain tidak butuh timer sama sekali, jadi akan melenceng dari
yang diminta.

## Perbandingan dengan algoritma lain

| Algoritma | Preemptive? | Butuh timer? | Kelemahan utama | Cocok untuk |
|-----------|-------------|--------------|-----------------|-------------|
| **FCFS** (First-Come First-Served) | Tidak | Tidak | *Convoy effect*: job panjang menahan job pendek | Batch sederhana |
| **SJF** (Shortest Job First) | Tidak | Tidak | Perlu tahu burst ke depan (mustahil pasti); job panjang bisa *starvation* | Batch, kejar turnaround |
| **SRTF** (Shortest Remaining Time First) | Ya (dipicu kedatangan job pendek, bukan timer) | Tidak | Sama seperti SJF + sering switch | Batch |
| **Priority** | Ya (dipicu prioritas) | Tidak | *Starvation* proses prioritas rendah (perlu *aging*) | Sistem dengan tingkat kepentingan |
| **MLFQ** (Multi-Level Feedback Queue) | Ya | Ya | Kompleks; banyak parameter tuning | OS nyata (Linux dkira-kira ke arah sini) |
| **Round Robin** | **Ya (berbasis timer)** | **Ya** | *Average turnaround* tidak optimal; context switch terbanyak | **Time-sharing / interaktif** |

Catatan penting:
- **SJF/SRTF** butuh **memprediksi burst time** — di dunia nyata biasanya tidak
  diketahui. RR tidak perlu tahu apa pun soal masa depan proses.
- **MLFQ** sebenarnya yang dipakai OS modern, tapi fondasinya **tetap beberapa
  antrean RR** plus aturan naik/turun level. Terlalu kompleks untuk demo 7–8
  menit, dan nilai tambahnya tidak sepadan dengan risiko bikin kode ribet.
- **Priority** mudah bikin proses "kelaparan"; harus ditambal *aging*.

## RR TIDAK menang di semua metrik (ini justru poin pamer)

Jujur soal kelemahan RR menunjukkan pemahaman:

- **Average waiting / turnaround time** — SJF/SRTF biasanya **lebih kecil**. RR
  tidak optimal di sini.
- **Jumlah context switch** — RR **paling banyak** (tiap quantum habis = 1
  switch), dan tiap switch ada *overhead*.
- **Response time** — RR **menang telak**: setiap proses cepat dapat giliran,
  jadi sistem terasa responsif.

Trade-off intinya: **RR mengorbankan average turnaround demi response time dan
keadilan (fairness).** Untuk time-sharing interaktif, response time-lah yang
paling penting, bukan average turnaround. Untuk batch system (kejar throughput,
tidak interaktif), SJF lebih masuk akal. Itu sebabnya "terbaik" selalu
bergantung konteks.

## Pengaruh ukuran quantum (bisa didemokan)

Pilihan quantum sendiri sudah mengubah karakter RR:

- **Quantum terlalu kecil** → terlalu banyak context switch → overhead besar,
  CPU sibuk pindah-pindah bukan bekerja.
- **Quantum terlalu besar** → RR berubah jadi mirip **FCFS** (proses jalan
  sampai hampir selesai sebelum gantian) → response time memburuk.
- **Quantum pas** → seimbang antara responsif dan overhead rendah.

Buktikan langsung dengan program ini (workload sama, quantum beda), lalu
bandingkan Gantt chart dan metriknya:
```bash
./timeshare -q 300  -w 4,3,5,2     # quantum kecil: banyak switch
./timeshare -q 3000 -w 4,3,5,2     # quantum besar: mirip FCFS
```

## Ringkasan satu paragraf (buat diucapkan di video)

> Saya memilih Round Robin karena tugasnya adalah time-sharing system, dan RR
> adalah algoritma kanonik untuk itu: preemptive berbasis timer, adil, dan tidak
> perlu memprediksi burst time. RR memang bukan yang terbaik di average
> turnaround — SJF lebih unggul di situ — tapi RR unggul di response time dan
> fairness, yang justru paling penting untuk sistem interaktif. Tidak ada
> algoritma yang terbaik secara mutlak; pilihan selalu trade-off sesuai tujuan
> sistem dan karakteristik beban kerja.
