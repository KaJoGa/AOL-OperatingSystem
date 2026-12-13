# AOL Operating System — Simulasi Time-Sharing (C, Signals & Timers)

Repo tugas kelompok mata kuliah Sistem Operasi (`FM-BINUS-AE-FSM-144/R1`).
Program utama ada di folder [`timeshare-sim/`](timeshare-sim/).

## Isi repo (fungsi tiap folder/file)

| Path | Fungsi |
|------|--------|
| `timeshare-sim/` | **Program utamanya.** Folder proyek C lengkap. |
| `timeshare-sim/src/` | Kode sumber C: `main.c` (parse argumen), `scheduler.c` (penjadwal + signal + timer), `worker.c` (proses anak yang dikerjakan). |
| `timeshare-sim/include/` | File header (`.h`): definisi struct PCB, kontrak antar modul. |
| `timeshare-sim/docs/` | Dokumentasi: konsep, arsitektur, signal/timer, skrip video, daftar command, alasan pilih Round Robin. |
| `timeshare-sim/Makefile` | Resep build. Cukup ketik `make` untuk compile. |
| `PLAN.md` | Rencana teknis & roadmap pengerjaan tugas. |
| `Soal.pdf` | Lembar soal tugas dari dosen. |

## Yang SENGAJA tidak di-push ke GitHub (lihat `.gitignore`)

| Yang di-ignore | Kenapa |
|----------------|--------|
| `ubuntu-*.iso` (dan semua `*.iso`) | **Ukurannya ~6 GB.** GitHub batasnya 100 MB per file, dan ISO bukan bagian kode. Download sendiri dari situs resmi Ubuntu. |
| `SharedFolder/` | Folder *mount* Virtual Machine milik lokal tiap orang (lihat penjelasan di bawah), isinya file pribadi, bukan bagian proyek. |
| `timeshare`, `*.o` | Hasil kompilasi. Tiap orang build sendiri dengan `make`, jadi tidak perlu ikut. |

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

`SharedFolder` adalah fitur **VirtualBox/VMware** untuk berbagi file antara
Windows (komputer asli / *host*) dan Linux (mesin virtual / *guest*). Gunanya:
kamu edit kode di Windows, tapi langsung bisa di-`make` dan dijalankan di dalam
Linux VM tanpa copy-paste bolak-balik.

Folder ini **bukan** bagian dari kode, isinya file lokal tiap orang, jadi
**tidak di-push** ke GitHub. Tiap anggota mengatur shared folder VM-nya sendiri
di aplikasi VM masing-masing, lalu cukup `git clone` repo ini ke dalam folder
tersebut. Jadi tidak ada yang perlu "disetel lewat GitHub".

## Alur kerja kelompok (saran)

- `main` berisi versi yang selalu bisa di-build.
- Kerjakan perubahan di branch (`git checkout -b fitur-x`), lalu buka Pull
  Request supaya bisa saling review.
- Pastikan `make` sukses tanpa warning sebelum merge.
