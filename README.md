# LYNK: Rehabilitation Portal (Data Structures Project)

**Aleeha Naweed | 250201002 | Section CS-06 B | Data Structures, Fall 2026**

*Idea and dashboard design based on my sister's LYNK rehabilitation exoskeleton project, used with her permission.
All C++ code and data structures were written for this project.*

## What it does
One graphics program with three portals (everything is clickable):
- **Admin** (1 account): manages and visualises all data: doctors and patients, free vs booked slots,
  whether each session happened (and the reason if it was cancelled, by doctor or patient), doctor's notes,
  patient reviews, and the benchmark with charts.
- **Doctor** (max 5 accounts): sets their own schedule (click to create slots), sees new bookings (queue),
  runs sessions (gait-cycle animation + note for the patient), cancels only with a reason, and a patient
  table that updates after every session.
- **Patient** (max 10 accounts): books a free slot with the doctor they choose, cancels only with a reason,
  reads the doctor's notes, follows only their own progress, and reviews their doctor (1-5 stars + comment).

Sign-up limits are enforced (1 admin, 5 doctors, 10 patients) with an error message when full.
Everything is saved automatically in `data/` and loaded again on the next start.

## Data structures
| Structure | Used for | Main operations |
|---|---|---|
| **AVL tree** | all appointment slots, key = (doctor, day, slot) | create / book / cancel O(log n), conflict check O(log n), doctor's day O(log n + k) |
| **Hash table** (separate chaining, Knuth multiplicative hash for numbers) | login (email -> account), lookup by ID | insert / find / remove O(1) average |
| **Queue** (per doctor) | new bookings, first come first served | enqueue / dequeue O(1) |
| **Singly linked list** (per patient) | session history with doctor's notes | add session O(1) |
| **Circular linked list** | gait cycle: Heel Rise -> Toe Off -> Heel Strike -> Foot Flat -> ... | next phase O(1) |
| **Benchmark comparison** | registered: Singly Linked List vs BST vs Hash Table; AVL added as the optimized tree | load, search, book, schedule, cancel |

**Key idea:** `key = doctor x 100000 + day x 100 + slot`. A doctor's slots sit next to each other in sorted
order, so "a doctor's day" is one range query and "is this slot taken?" is one search.

## Benchmark
Admin -> Benchmark tab -> **Run**. The same workload (load N, 5,000 searches, 2,000 bookings,
2,000 doctor-day schedules, 1,000 cancellations) runs on the registered structures **Singly Linked List, BST and
Hash Table**, plus an **AVL tree** added as the optimized tree, at **N = 10k, 25k, 50k, 100k**, in **random** and
**sorted** order.

- **Time:** milliseconds, measured with the Windows microsecond timer (`QueryPerformanceCounter`).
- **Peak RAM:** MB used by each structure at its largest point (nodes x node size, + buckets for the hash table).
- **Correctness:** all 4 structures must give the same answers in every run.
- **Output:** table for each N (< > to switch), 5 line charts of growth from 10k to 100k, and
  `benchmarks/results.csv` (read back automatically next time the program starts).
- **Sample input:** **Export data** saves 10,000 generated appointments to `data_scripts/sample_appointments_10k.csv`.

## Files
```
src/Records.h          appointment, doctor, patient, session, review records
src/LinkedList.h       benchmark structure 1 (baseline)
src/BST.h              benchmark structure 2
src/AVL.h              structure 3 (used by the portal)
src/HashTable.h        logins and ID lookups
src/Queue.h            doctors' new-booking queues
src/GaitCycle.h        circular linked list of gait phases
src/UI.h               dashboard look, buttons, mouse clicks, dialogs
src/Chart.h            line charts of the results (time / memory vs N)
src/main.cpp           the LYNK portal
data_scripts/Generator.h   synthetic data for the benchmark (seed 42, 200 doctors, 5,000 patients)
data_scripts/sample_appointments_10k.csv   sample input (Admin -> Benchmark -> Export data)
benchmarks/Benchmark.h     benchmark -> benchmarks/results.csv
```

## How to run
Dev-C++ 5.11 with graphics.h (WinBGIm), **32-bit** compiler: open `src/main.cpp` and press **F11**.
Linker: `-lbgi -lgdi32 -lcomdlg32 -luuid -loleaut32 -lole32` (add `-m32` to the compiler if needed).

Demo accounts: Doctor `sara@lynk.pk` / `1234`, Patient `ayesha@lynk.pk` / `1234`.
There is no admin at first: the first person to use **Admin -> Sign Up** becomes the admin.
To start completely fresh, delete the `portal_*.txt` files in `data/`.

## Results (N = 100,000)
**Hardware:** Intel Core i7-11850H @ 2.50 GHz, 32 GB RAM, Windows 11 Pro 26H2 (64-bit).
**Compiler:** Dev-C++ 5.11 (TDM-GCC 4.9.2), 32-bit build. Times in milliseconds.

| Structure | Order | Load | Search | Book | Schedule | Cancel | Height | Peak RAM (MB) |
|---|---|---|---|---|---|---|---|---|
| Linked List | random | 90.0 | 2671.5 | 1353.6 | 2110.2 | 352.0 | - | 4.67 |
| BST | random | 154.1 | 2.08 | 2.80 | 3.35 | 1.06 | 45 | 5.06 |
| Hash Table | random | 104.0 | 1.07 | 2.70 | 12.7 | 1.06 | - | 5.44 |
| AVL | random | 416.9 | 2.66 | 8.26 | 2.89 | 1.93 | 20 | 5.45 |
| Linked List | sorted | 73.8 | 2535.3 | 1283.0 | 1275.8 | 313.8 | - | 4.67 |
| BST | sorted | 44960.2 | 1660.6 | 1334.5 | 733.2 | 349.5 | 100000 | 5.06 |
| Hash Table | sorted | 99.2 | 0.61 | 2.83 | 15.5 | 0.78 | - | 5.44 |
| AVL | sorted | 294.9 | 2.61 | 7.59 | 1.41 | 1.63 | 17 | 5.45 |

All 4 structures gave the same answers in all 8 runs. Full results for every N: `benchmarks/results.csv`.

## Verdict
- **Best for exact lookups: Hash Table** (fastest search and cancel at every N, sorted or not).
- **Best overall: AVL tree** - fast for every operation including a doctor's schedule, height 17-20 for both orders.
- **Worst: Linked List** (O(n) search) and the **BST on sorted input** (height = N, 44,960 ms to load 100k, about 150x slower than AVL).
- **Crossover:** the list loads fastest (O(1) insert) but loses on search already at 10k; on random input the BST loads faster than AVL, but once the input is sorted AVL wins by 8x at 10k and 150x at 100k.

Full write-up: `report/250201002_LYNK_Report.pdf`.

