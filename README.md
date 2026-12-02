# HPMS: Hospital Patient Management System

A desktop application written in **C with GTK 3** that helps a small hospital or clinic
manage its daily work: patients, doctors, appointments, medical visits, ward admissions,
billing with insurance and discounts, an activity history and a summary report.
All data is saved to files when the program closes and loaded again when it starts.

---

## 1. What is in this submission

```
HPMS/
├── HPMS-Windows/        ← READY TO RUN on Windows (no compiler needed)
│   ├── hpms.exe
│   ├── *.dll            (GTK and C runtime libraries)
│   ├── lib/             (image loaders)
│   └── share/           (icons and GTK settings)
├── src/                 ← complete source code (.c and .h files)
├── sample-data/         ← example data files (5 patients, 4 doctors, appointments, ...)
├── build.sh             ← build script for macOS
├── build-windows.sh     ← build script for Windows (MSYS2)
├── bundle-windows.sh    ← makes the HPMS-Windows folder
├── ci/windows.yml       ← optional: build the .exe on GitHub (see section 4)
├── docs/                ← project report (Word and PDF)
├── README.md            ← this file
└── REVIEW.md            ← study guide: concepts, functions, business rules
```

---

## 2. Run the ready-made Windows version (no installation, no compiler)

1. Copy the whole **`HPMS-Windows`** folder to the computer (e.g. to the Desktop).
2. Open the folder and double-click **`hpms.exe`**.
3. If Windows shows *"Windows protected your PC"*, click **More info → Run anyway**.
   (The program is not digitally signed; this is normal for student software.)

**Important:** keep every file in `HPMS-Windows` together. `hpms.exe` needs the `.dll`
files and the `lib` and `share` folders that sit next to it.

**To start with example data:** before the first run, create a folder named `data`
inside `HPMS-Windows` and copy all the files from `sample-data` into it.
Without it, HPMS starts empty and creates the `data` folder itself.

---

## 3. Build and run on a MacBook (macOS)

GTK draws its windows on macOS through **XQuartz**, and is installed with **MacPorts**.

### One-time setup
1. Install **Xcode Command Line Tools** (gives the `cc` compiler):
   ```bash
   xcode-select --install
   ```
2. Install **MacPorts** from <https://www.macports.org/install.php> (choose your macOS version).
3. Install **XQuartz** from <https://www.xquartz.org>, then log out and log in again.
4. Install GTK 3 and its tools (takes a while the first time):
   ```bash
   sudo port install gtk3 pkgconfig librsvg
   ```

### Build and run
```bash
cd path/to/HPMS
open -a XQuartz          # start the X server (only needed once per session)
export DISPLAY=:0
./build.sh && ./hpms
```
`build.sh` compiles every file in `src/` into the program `hpms`:
```bash
cc $(/opt/local/bin/pkg-config --cflags gtk+-3.0) src/*.c -o hpms $(/opt/local/bin/pkg-config --libs gtk+-3.0)
```
(If you installed GTK with Homebrew instead of MacPorts, replace `/opt/local/bin/pkg-config`
with `pkg-config` in `build.sh`.)

To use the example data: `mkdir -p data && cp sample-data/* data/` before running.

**Close HPMS with the window's close button.** That is when the data is saved;
stopping it with Ctrl+C in the terminal does not save.

---

## 4. Build on Windows from source (and make the ready-to-run folder)

### One-time setup
1. Install **MSYS2** from <https://www.msys2.org> (default folder `C:\msys64`).
2. Open the **MSYS2 UCRT64** terminal from the Start menu (not "MSYS2 MSYS").
3. Update and install the compiler and GTK:
   ```bash
   pacman -Syu
   ```
   If the terminal asks to close, close it, open **UCRT64** again and run `pacman -Syu` once more. Then:
   ```bash
   pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gtk3 \
             mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-librsvg \
             mingw-w64-ucrt-x86_64-adwaita-icon-theme
   ```

### Build and test
```bash
cd /c/Users/<your-name>/Desktop/HPMS      # C:\ is written /c/ in MSYS2
bash build-windows.sh                      # creates hpms.exe
./hpms.exe                                 # test it
```

### Make the folder that runs on any Windows PC
```bash
bash bundle-windows.sh
```
This creates **`HPMS-Windows/`** with `hpms.exe`, every DLL it needs, the image loaders
(PNG and SVG, used for the check-box ticks), the icons and the GTK settings.
Zip that folder to share it. Test it by double-clicking `hpms.exe` in File Explorer.

### Alternative: let GitHub build it (no Windows PC needed)
Copy `ci/windows.yml` to `.github/workflows/windows.yml` and push the folder to a GitHub
repository. The workflow runs the same two scripts on a Windows machine. Open the **Actions** tab, wait for the run
to finish, and download the **HPMS-Windows** artifact.

---

## 5. Build on Linux (optional)

```bash
sudo apt install build-essential libgtk-3-dev      # Debian / Ubuntu
gcc $(pkg-config --cflags gtk+-3.0) src/*.c -o hpms $(pkg-config --libs gtk+-3.0)
./hpms
```

---

## 6. Using HPMS: a typical day

| Step | Tab | What to do |
|------|-----|------------|
| 1 | **Patients** | Register the patient (ID, name, date of birth dd-mm-yyyy, phone, address, blood group, allergies, insurance) |
| 2 | **Doctors** | Add doctors with specialisation, consultation fee and working days |
| 3 | **Appointments** | Choose patient, doctor, date and hour; **Book**. After the visit, select it and **Complete Selected** |
| 4 | **Medical Records** | Choose the completed appointment; enter symptoms, diagnosis, up to 3 medicines with prices, follow-up date |
| 5 | **Admissions** | If the patient must stay: choose ward and free bed, **Admit**. Later select the stay and **Discharge Selected** |
| 6 | **Billing** | Choose the patient, enter lab charges, **Generate Bill…**, check the preview and save as Paid or Unpaid. Discounts, payments and receipt export are on the same tab |
| 7 | **History** | See every operation, filtered by action, patient or dates |
| 8 | **Reports** | Hospital summary; **Export Report to File** |

### Colours in the Patients table
| Look | Meaning |
|------|---------|
| **Red** | patient is admitted |
| **Orange** | patient has allergies |
| **Bold** | patient has an unpaid bill |
| Normal | none of the above |

---

## 7. Data files

HPMS creates two folders next to the program:

| Folder | Files | Contents |
|--------|-------|----------|
| `data/` | `patients.dat`, `doctors.dat`, `appointments.dat`, `records.dat`, `admissions.dat`, `bills.dat`, `history.dat` | all saved data (binary). Written when the window closes, read at start |
| `exports/` | `bill_<id>.txt`, `report_dd-mm-yyyy.txt` | receipts and reports in plain text |

To start again with an empty hospital, close HPMS and delete the `data` folder.

---

## 8. Source code

| File | Purpose |
|------|---------|
| `main.c` | Loads data, creates the window and the 8 tabs, saves on close |
| `models.h / .c` | Data types (`Patient`, `Doctor`, `Appointment`, …), limits, codes, ward beds and prices, the global `hs` |
| `dates.h / .c` | dd-mm-yyyy dates: parse, validate, compare, days between, weekday, age |
| `storage.h / .c` | Binary save/load of every list in `data/` |
| `history.h / .c` | Activity log (`history_add`) |
| `rwanda.h / .c` | Kigali districts and sectors |
| `ui.h / .c` | Shared GUI helpers: messages, Yes/No questions, dropdowns, form fields |
| `patients.*` | Patients tab |
| `doctors.*` | Doctors tab |
| `appointments.*` | Appointments tab |
| `records.*` | Medical Records tab |
| `admissions.*` | Admissions tab |
| `billing.*` | Billing tab |
| `history_view.*` | History tab |
| `reports.*` | Reports tab |

---

## 9. Troubleshooting

| Problem | Fix |
|---------|-----|
| macOS: `cannot open display` | Run `open -a XQuartz` and `export DISPLAY=:0`, or log out and in after installing XQuartz |
| macOS: `Package gtk+-3.0 was not found` | GTK not installed, or wrong `pkg-config`: check `/opt/local/bin/pkg-config --modversion gtk+-3.0` |
| macOS: warning `Could not load a pixbuf … check-symbolic.svg` | `sudo port install librsvg` |
| Windows: *"…dll was not found"* | `hpms.exe` was moved away from its DLLs: run it from inside `HPMS-Windows` |
| Windows: check boxes show no tick | Re-run `bundle-windows.sh` after installing `mingw-w64-ucrt-x86_64-librsvg` |
| Data looks wrong after changing the code | A `struct` changed: delete the `data` folder |
