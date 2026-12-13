# 05 — Daftar Command Siap Pakai

Semua command di bawah dijalankan dari dalam folder `timeshare-sim/`
(tempat ada `Makefile`). Tinggal copy-paste.

```bash
cd timeshare-sim      # masuk ke folder proyek dulu
```

---

## A. Setup & Build (sekali di awal)

```bash
sudo apt update && sudo apt install build-essential   # pasang gcc + make
make                 # compile -> menghasilkan ./timeshare
make clean           # hapus hasil build (object + executable)
make clean && make   # build ulang dari nol (bagus buat demo video)
./timeshare -h       # lihat bantuan / daftar opsi
```

Cek lingkungan (bukti OS terpasang, buat segmen awal video):
```bash
uname -a
lsb_release -a
gcc --version
```

---

## B. Arti Opsi

| Flag | Arti | Default |
|------|------|---------|
| `-q ms` | panjang quantum (ms) | `400` |
| `-w a,b,c` | beban kerja tiap proses (work unit) | `6,3,5,2` |
| `-a a,b,c` | arrival tick tiap proses | semua `0` |
| `-n` | matikan warna | warna nyala di terminal |
| `-h` | bantuan | |

Jumlah proses = banyaknya angka di `-w`. Kalau `-a` lebih pendek dari `-w`,
sisanya dianggap arrival `0`. Maksimum 8 proses.

---

## C. Jalan Cepat

```bash
./timeshare                       # demo bawaan: -q 400 -w 6,3,5,2, semua arrival 0
./timeshare -q 1000               # quantum 1 detik, enak dilihat/direkam
make run                          # shortcut: ./timeshare -q 1000
make demo                         # shortcut: skenario arrival bertahap
```

---

## D. Kombinasi per Konsep (buat demo & paham)

### D1. Round-robin murni — semua proses sama, arrival 0
Giliran berputar rapi P1→P2→P3→...
```bash
./timeshare -q 1000 -w 3,3,3
```

### D2. Quantum KECIL — banyak context switch
Perpindahan sering; round-robin paling kelihatan (Gantt panjang berulang).
```bash
./timeshare -q 300 -w 3,3,3
```
Gantt contoh: `P1|P2|P3|P1|P2|P3|P1|P2|P3`

### D3. Quantum BESAR — sedikit switch
Tiap proses sering selesai dalam satu giliran.
```bash
./timeshare -q 3000 -w 4,2,3
```
Gantt contoh: `P1|P2|P3`

### D4. Early yield — proses selesai sebelum quantum habis
Beban berbeda; yang ringan EXIT duluan lewat SIGCHLD, langsung yield.
```bash
./timeshare -q 1000 -w 4,2,3
```
Gantt contoh: `P1|P2|P1|P3` (P1 di-preempt dulu, P2 selesai cepat)

### D5. Arrival bertahap — "kasus kelas" (arrival beda-beda)
P3 & P4 baru masuk antrean saat tick kedatangannya. Bisa muncul `idle`.
```bash
./timeshare -q 1000 -w 5,3,4,2 -a 0,0,2,3
```
Gantt contoh: `P1|P2|P1|idle|P3|P4`

### D6. Satu proses berat + beberapa ringan, arrival berurutan
Proses berat (P1) kebagian CPU berkali-kali, yang ringan selesai sekali jalan.
```bash
./timeshare -q 1000 -w 8,2,2,2 -a 0,1,2,3
```
Gantt contoh: `P1|P2|P1|P3|P1|P4`

### D7. Dua proses saja — paling simpel buat penjelasan awal
```bash
./timeshare -q 1000 -w 3,3
```

### D8. Maksimum proses (8) — tunjukkan skala
```bash
./timeshare -q 500 -w 2,2,2,2,2,2,2,2
```

### D9. Output tanpa warna / untuk disimpan ke file
```bash
./timeshare -n -q 1000 -w 4,2,3                 # tanpa warna di layar
./timeshare -n -q 1000 -w 4,2,3 > hasil.txt     # simpan log ke file
```
(`-n` otomatis aktif kalau output di-redirect, tapi boleh dipaksa.)

---

## E. Demo "Killer": bukti kernel beneran stop/continue (split-screen)

Buktikan ini time-sharing nyata: kolom `STAT` proses anak berganti antara
`R`/`R+` (running) dan `T` (stopped).

Kalau `watch`/`tmux` belum ada di VM:
```bash
sudo apt install -y procps tmux      # procps berisi watch & ps
```

**Opsi 1 — dua jendela terminal berdampingan.**

Jendela kiri (jalankan simulasi, quantum besar biar sempat terlihat):
```bash
./timeshare -q 2000 -w 10,10,10,10
```
Jendela kanan (pantau status anak tiap 0.5 detik):
```bash
watch -n 0.5 'ps -o pid,ppid,stat,comm --ppid $(pgrep -o -f "./timeshare")'
```

**Opsi 2 — pakai tmux (satu jendela, dua panel).**
```bash
tmux new-session \; split-window -h \; \
  send-keys './timeshare -q 2000 -w 10,10,10,10' C-m \; \
  select-pane -t 1 \; \
  send-keys 'watch -n 0.5 "ps -o pid,ppid,stat,comm --ppid \$(pgrep -o -f ./timeshare)"' C-m
```
(Keluar tmux: `Ctrl+b` lalu `&`, atau tutup panel dengan `Ctrl+b` lalu `x`.)

---

## F. Edge case / pembuktian kebersihan

### F1. Ctrl+C (clean shutdown) — tidak ada orphan/zombie
Jalankan run panjang, lalu tekan `Ctrl+C` di tengah:
```bash
./timeshare -q 2000 -w 30,30,30,30
# tekan Ctrl+C...
pgrep -a timeshare        # harus KOSONG = tidak ada proses nyangkut
```

### F2. Cek tidak ada zombie setelah run normal
```bash
./timeshare -q 1000 -w 4,2,3
ps -el | awk '$2 ~ /Z/'   # tidak ada baris = bebas zombie
```

---

## G. Kalau proses terlalu cepat / lambat di mesinmu

Berat satu work unit dikalibrasi ~260ms/unit di mesin penguji. Kalau di VM-mu
terasa kecepetan (semua langsung early-yield) atau kelamaan, ubah konstanta
`WORK_UNIT_WINDOW` di `src/worker.c` (ada komentarnya), lalu:
```bash
make clean && make
```
- Angka lebih **besar** = tiap unit lebih **lama**.
- Angka lebih **kecil** = tiap unit lebih **cepat**.

Patokan: usahakan 1 unit kira-kira sepertiga quantum, supaya proses yang butuh
beberapa unit benar-benar kena preempt (bukan cuma early-yield).
```

