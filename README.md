# Místopis — Interaktivní procvičování slepé mapy (C++)

Desktopová aplikace napsaná v **C++23** pro procvičování českého, evropského a světového místopisu na slepých mapách. Aplikace zobrazí název geografického pojmu a uživatel klikne na místo, kde se pojem na slepé mapě nachází.

## Funkce

- **3 části (mapy)** — celkem **1 189 geografických pojmů**:
  - **Česká republika** (274 pojmů): města, orografie, řeky, ostatní hydrosféra, ostatní pojmy
  - **Evropa** (346 pojmů): státy a regiony, města, orografie, řeky, ostatní hydrosféra, ostatní pojmy
  - **Svět** (569 pojmů): státy a regiony, města, orografie, řeky, ostatní hydrosféra, ostatní pojmy
- **Filtry kategorií**: možnost libovolně kombinovat kategorie (*Města*, *Řeky*, *Orografie*, *Státy a regiony*, *Ostatní hydrosféra*, *Ostatní pojmy*) včetně rychlých tlačítek *Vybrat vše / Zrušit vše*.
- **Liniové objekty (řeky a pohoří)**: u řek a protáhlých pohoří stačí kliknout kamkoliv podél jejich průběhu — vzdálenost se počítá k nejbližšímu bodu linie.
- **Tři režimy**:
  - **Kvíz**: klikání na slepou mapu, vyhodnocení přesnosti (*Správně / Těsně vedle / Vedle* s orientační odchylkou v km), tlačítko **Nápověda (`H`)**, série a možnost **Procvičit chyby**.
  - **Poznej (1–4)**: reverzní kvíz — zvýrazní pojem na slepé mapě a nabídne 4 možnosti (výběr myší nebo klávesami `1–4`).
  - **Učení (mapa)**: zobrazení vyfiltrovaných pojmů na mapě, vyhledávání bez ohledu na diakritiku s automatickým vycentrováním a volitelná **Heatmapa zvládnutí** (zelená / oranžová / červená / šedá).
- **Chytré učení a ukládání pokroku**: trvalé ukládání výsledků (`~/.local/share/mistopis/progress.tsv`), mikro-sady (**10 / 20 / 50 / Vše**), **Leitnerovo opakování chyb přímo v kole** a chytré řazení slabých/nových pojmů přednostně.
- **Nastavitelná tolerance kliknutí**: *Přísná*, *Normální*, *Volná*.
- **Plynulé přiblížení a posun mapy**: kolečko myši pro zoom (100 %–800 %), tažení myší pro posun.

## Ovládání a klávesové zkratky

| Ovládání | Akce |
| --- | --- |
| Levý klik | Označení polohy na mapě / přechod na další pojem |
| Kolečko myši / `+` / `-` | Přiblížení a oddálení mapy |
| Tažení myší | Posun přiblížené mapy |
| `Mezerník` / `Enter` | Další pojem |
| `N` | Přeskočit a ukázat správnou polohu |
| `R` | Reset přiblížení mapy (100 %) |

## Požadavky a sestavení (Linux)

Aplikace využívá systémové sdílené knihovny GTK3 / GDK3 / Cairo / Pango načítané dynamicky přes `dlopen`, takže pro kompilaci **nepotřebuje žádné `-dev` balíčky** — stačí pouze kompilátor s podporou C++23 a CMake.

- **Kompilátor**: GCC 13+ nebo Clang 16+ (C++23)
- **CMake**: 3.20+
- **Běhové knihovny (standardně na Linux desktopu)**: `libgtk-3`, `libgdk_pixbuf-2.0`, `libcairo`, `libpango`, `libpangocairo`

Na windows pokud napíše něco s GTK3/Cairo: libgtk-3-0.dll nainstalujte GTK3/Cairo: libgtk-3-0.dllhttps://github.com/tschoonj/GTK-for-Windows-Runtime-Environment-Installer/releases

### Kompilace a spuštění

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/Mistopis
```

Projekt lze také přímo otevřít a spustit v **CLion**.

## Android verze (bez nutnosti instalovat Android Studio)

Složka `android/` obsahuje nativní Android aplikaci, která přes **NDK + JNI** využívá naprosto stejné C++ jádro (`src/model.hpp`, `src/progress.hpp` a databázi všech 1 189 pojmů) i stejné 3 mapy.

### Jak získat `.apk` pro mobil přes GitHub Actions

1. Nahraj (pushni) repozitář na GitHub (přímo z CLionu).
2. Na GitHubu otevři záložku **Actions → Build Android APK & Linux Tests**.
3. Po dokončení workflow (cca 2–3 minuty) si dole v sekci **Artifacts** stáhni **`Mistopis-Android-APK`**.
4. Rozbal zip, soubor `app-debug.apk` otevři v mobilu a nainstaluj (povol instalaci z neznámých zdrojů).

## Struktura projektu

```text
.
├── CMakeLists.txt          # Konfigurace sestavení (CMake)
├── main.cpp                # Vstupní bod aplikace a vyhledání map
├── assets/
│   └── maps/
│       ├── cr.jpg          # Slepá mapa České republiky
│       ├── evropa.jpg      # Slepá mapa Evropy
│       └── svet.jpg        # Slepá mapa světa
└── src/
    ├── model.hpp           # Datový model, geometrie a kvízový engine
    ├── app.hpp / app.cpp   # Grafické rozhraní (GTK3) a vykreslování mapy (Cairo)
    ├── gtk3_dyn.hpp / .cpp # Dynamické načítání GTK3 / Cairo / Pango
    ├── data.hpp            # Rozhraní databáze pojmů
    ├── data_cr.cpp         # Souřadnice pojmů pro ČR
    ├── data_evropa.cpp     # Souřadnice pojmů pro Evropu
    └── data_svet.cpp       # Souřadnice pojmů pro Svět
```
