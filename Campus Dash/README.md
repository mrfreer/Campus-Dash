# MDC Kendall Campus Dash

A top-down C++ arcade time-trial game set on a playable recreation of the **Miami Dade College — Kendall Campus** map!

## Features
- **Playable MDC Kendall Campus Map**: Faithful top-down layout featuring Buildings `1, 2, 3, 4, 5, 6, 8, 9, 100 (Starbucks/Student Life), E (Environmental Center), G (Gym/Aquatic Center), K (Fascell), L (Parking Garage), M (The Reporter/Art Gallery), N (Makerspace), R (Admissions)`, Fred Shaw Plaza, Baseball & Softball Diamonds, Soccer Fields & Stadium, Racquet Sports Complex (`RS`), Campus Lakes & Pool, Parking Lots `1–16`, and perimeter/interior roads (`SW 104 St`, `Bamboo Dr`, `Poinciana Dr`, `North/West/East Perimeter Rd`, `Main Entrance`).
- **4 Playable MDC Student Characters** with unique backstories, custom portraits, top-down sprites, and running perks:
  1. **Mateo "Cafecito" Morales** (CS & Engineering, Bldg 9)
  2. **Sofia "Shark Sprinter" Delgado** (Sports Medicine & Athletics, Bldg G)
  3. **Devon "Makerspace" Brooks** (Architecture & Robotics, Bldg N / 6)
  4. **Camila "The Reporter" Vega** (Journalism & Honors College, Bldg M / 8)
- **8 Timed Campus Trips with Stories**: Race across campus for hilarious MDC Kendall emergencies—from the *Cafecito Emergency* (Lot 2 → Bldg 100) to *Breaking Scoop: Duck on the Pitch!* (Bldg M → Soccer Stadium) and *The Grand Kendall Gauntlet* (Softball/Lot 7 → SW 104 St Main Entrance).
- **Persistent Top Scores & Medals**: Best time, Gold/Silver/Bronze medals, and record-holding student are saved automatically to `kendall_dash_scores.txt` next to the executable.
- **Lively Campus Details**: Swaying Royal Palms, Tropical Oaks, scarlet-orange Royal Poincianas, shimmering campus lakes, Cafecito & Shark Water speed boosts, ambient Muscovy ducks, live Minimap, edge-of-screen compass, and synthesized tropical Miami background music & SFX!

## Controls
- `W A S D` or `Arrow Keys` — Run
- `Shift` or `Space` — Sprint (uses regenerating stamina bar)
- `R` — Instant restart current trip
- `M` — Toggle music & sound effects
- `Esc` — Pause / Back

## Building
Run `campus_dash\build.bat` from the workspace root to compile standalone `MDCKendallDash.exe` (C++17, MinGW-W64, native Win32 + GDI+ + WinMM).
