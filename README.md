# AOL Operating System — Simulasi Time-Sharing (C, Signals & Timers)

Repo tugas kelompok mata kuliah Sistem Operasi (`FM-BINUS-AE-FSM-144/R1`).
Program utama ada di folder [`timeshare-sim/`](timeshare-sim/).

## Isi repo

| Path | Isi |
|------|-----|
| `timeshare-sim/` | Program C + Makefile + dokumentasi lengkap |
| `PLAN.md` | Rencana teknis & roadmap pengerjaan |
| `Soal.pdf` | Lembar soal tugas |

Yang **tidak** ada di repo (sengaja, lihat `.gitignore`):
- ISO installer Linux (gigabytes, bukan bagian proyek).
- `SharedFolder/` (folder mount VM lokal tiap orang).
- Hasil build (`timeshare`, `*.o`) — tiap orang build sendiri.

## Cara mulai (tiap anggota kelompok)

Butuh Linux/UNIX + gcc. Di Windows bisa pakai WSL atau VM.

```bash
git clone <URL-REPO-INI>
cd AOL_OperatingSystem/timeshare-sim
sudo apt update && sudo apt install build-essential   # gcc + make
make
./timeshare -q 1000 -w 4,2,3
```

Dokumentasi lengkap (konsep, arsitektur, signal/timer, skrip video, daftar
command, alasan pilih Round Robin) ada di `timeshare-sim/README.md` dan
`timeshare-sim/docs/`.

## Catatan soal "SharedFolder"

`SharedFolder` adalah fitur VirtualBox/VMware untuk berbagi file antara Windows
(host) dan Linux (guest) — **bukan** bagian dari kode dan tidak di-push ke sini.
Tiap anggota mengatur shared folder VM-nya sendiri, lalu cukup `git clone` repo
ini ke dalam folder tersebut di mesin masing-masing.

## Alur kerja kelompok (saran)

- `main` berisi versi yang selalu bisa di-build.
- Kerjakan perubahan di branch (`git checkout -b fitur-x`), lalu buka Pull
  Request supaya bisa saling review.
- Pastikan `make` sukses tanpa warning sebelum merge.
