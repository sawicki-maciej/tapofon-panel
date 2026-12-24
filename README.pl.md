# Tapofon · firmware panelu

[English](README.md) · [Odtwarzacz Pi 5](https://github.com/sawicki-maciej/tapofon-pi5/blob/main/README.pl.md) · [Obudowa](https://github.com/sawicki-maciej/tapofon-case/blob/main/README.pl.md) · [Protokół](PROTOCOL.md)

Panel pokazuje stan, tytuł i głośność. Obrót zmienia poziom, klik pauzuje lub wznawia.
Przesunięcie palcem przez środek ekranu w lewo włącza następny utwór, w prawo poprzedni.
Powolne się nie liczy, bo palec może się przesunąć także przy kliknięciu.
Zacznij od odtworzenia utworu z karty na Pi. Jeden kabel USB do transmisji danych
zasila panel i przekazuje komunikaty.
Z odtwarzaczem v2 widać okładkę, tytuł, wykonawcę, album, czas, długość
i pozycję w kolejce. Pierścień pokazuje postęp utworu. Obrót pokazuje
głośność na 2,2 s. Przy braku okładki pojawia się nuta. Panel obsługuje
polskie litery i skraca długie napisy do szerokości ekranu.
[Przygotowanie biblioteki](https://github.com/sawicki-maciej/tapofon-pi5/blob/main/docs/library.pl.md).

Możesz najpierw zaktualizować dowolną stronę. Starszy Pi przekazuje tylko
stan, głośność i tytuł z uproszczonymi literami. Pi, który nie zna przesunięć,
pomija je.

**Program sprawdzono na jednej płytce.** Wyniki i to, co zostało do sprawdzenia, są
w [liście prób](docs/bench.md). Sprawdź [wersję Elecrow 1,46″](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display/tree/15e82932c6cdde86bcf4f4de24794c906158b353)
oraz piny [wyświetlacza i pokrętła](src/board/display.hpp) i [dotyku](src/board/glass.hpp).
Producent przypisuje oprogramowanie V1.0 do płytek
V1.0–V1.2. Wymagany jest ESP32-S3R8 z 16 MB flash, 8 MB OPI PSRAM, sprzętowym
USB CDC i wyświetlaczem ST77961 360×360. Przy rozbieżności nie zapisuj pamięci.
Karta katalogowa wyświetlacza podaje sterownik JD9855. To ta sama część, a ST77961 to jej
nazwa w bibliotece LovyanGFX.

## Pobieranie i kopia

W [Actions → Panel](https://github.com/sawicki-maciej/tapofon-panel/actions/workflows/test.yml)
wybierz najnowszy udany przebieg na `main`. Rozpakuj artefakt `tapofon-panel-<commit>`
i otwórz terminal w tym katalogu. Do pobrania trzeba zalogować się do GitHuba. Po 14 dniach
GitHub usuwa plik. Wtedy skompiluj program albo poproś opiekuna repozytorium o ponowne
uruchomienie przebiegu. Program z `e674146` i starszy gubi co drugi klik i może wystartować
z czarnym ekranem. Po kompilacji lokalnej użyj `dist/`.
Odłącz panel od Pi i podłącz przewodem do danych do komputera. Zamknij monitor portu.

```sh
shasum -a 256 -c SHA256SUMS
python3 -m venv "$HOME/.venvs/tapofon-flash"
source "$HOME/.venvs/tapofon-flash/bin/activate"
python -m pip install esptool==5.1.0
python -m serial.tools.list_ports -v
```

Porównaj porty przed podłączeniem i po nim. Podaj właściwy port, na macOS zwykle
`/dev/cu.usbmodem…`. Jeśli trzeba, przytrzymaj BOOT, naciśnij RESET, puść BOOT
i sprawdź port ponownie.

```sh
PORT=/dev/ttyACM0
python -m esptool --chip esp32s3 --port "$PORT" flash-id
```

Dopiero po potwierdzeniu **ESP32-S3 oraz 16 MB** utwórz prywatną kopię. Zachowaj
wyświetloną ścieżkę i sumę kontrolną. Na Linuksie możesz zamienić `shasum -a 256`
na `sha256sum`. Używaj tej samej sesji terminala.

```sh
umask 077
BACKUP=$(mktemp -d "$HOME/tapofon-backup.XXXXXXXX")/factory.bin
echo "$BACKUP"
python -m esptool --chip esp32s3 --port "$PORT" --baud 460800 read-flash 0 0x1000000 "$BACKUP" &&
  test "$(wc -c < "$BACKUP")" -eq 16777216 &&
  python -m esptool --chip esp32s3 --port "$PORT" verify-flash 0 "$BACKUP" &&
  shasum -a 256 "$BACKUP" > "$BACKUP.sha256"
```

## Wgrywanie

**Poniższy zapis zastępuje całą pamięć panelu wraz z ustawieniami.** Przerwij przy
błędzie, ostrzeżeniu o zabezpieczeniach lub niesprawdzonej kopii. Użyj wyłącznie
pełnego obrazu pod adresem zero. Przy niestabilnym połączeniu zmniejsz szybkość do 115200.
Te polecenia sprawdzono na jednym panelu, z esptool 5.2.0 na Pi.

```sh
shasum -a 256 -c "$BACKUP.sha256" && shasum -a 256 -c SHA256SUMS &&
  python -m esptool --chip esp32s3 --port "$PORT" --baud 460800 write-flash 0x0 tapofon-panel.merged.bin &&
  python -m esptool --chip esp32s3 --port "$PORT" verify-flash 0x0 tapofon-panel.merged.bin
```

Po RESET oczekuj „Czekam na Pi”. Aby przywrócić kopię na tej samej płytce,
sprawdź sumę i powtórz zapis oraz porównanie, wskazując plik `"$BACKUP"`.
Nie udostępniaj kopii.

## Połączenie z Pi

Podłącz panel do USB-A w Pi. Na Pi porównaj zawartość `/dev/serial/by-id/`
oraz `/dev/serial/by-path/` przed podłączeniem i po nim. Jako root wpisz
pełną ścieżkę stabilnego dowiązania. Zamknij inne programy zajmujące port.

```sh
read -r -p 'Ścieżka /dev/serial/...: ' PORT
tapofon-setup panel "$PORT"
systemctl status tapofon-paneld
```

Sprawdź tytuł, obrót w obie strony i klik. Po odłączeniu panelu muzyka ma grać dalej.
Po ponownym podłączeniu stan powinien wrócić sam. [Lista prób](docs/bench.md).

Gdy gra muzyka, ekran świeci pełną jasnością. Po 40 sekundach bez muzyki i bez
dotykania gałki lub ekranu przygasa, a po czterech minutach gaśnie razem z zieloną
diodą zasilania. Druga zielona dioda należy do ładowarki akumulatora i program nią
nie steruje. Muzyka, dotyk, obrót lub klik zapala ekran ponownie. Pierwszy dotyk,
obrót lub klik przy ciemnym ekranie tylko go budzi i niczego więcej nie zmienia.
Po restarcie panelu lub Pi ekran zapala się przygaszony.

### Aktualizacja panelu z Pi

Następne wersje można wgrać bez przepinania kabla. Zachowaj sprawdzoną kopię programu
fabrycznego z pierwszej instalacji. Skopiuj `tapofon-panel.merged.bin` i `SHA256SUMS`
do `/root` na Pi. Usługa zajmuje port, więc najpierw ją zatrzymaj. Polecenia wykonaj na Pi
jako root. Nix pobierze esptool w sprawdzonej tu wersji.

```sh
cd /root && sha256sum -c SHA256SUMS
PORT=$(cat /var/lib/tapofon-local/panel)
esptool() { nix run github:NixOS/nixpkgs/d80303f81960ce9fb2a936d5346dc2d84b847b6f#esptool -- --chip esp32s3 --port "$PORT" "$@"; }
systemctl stop tapofon-paneld
esptool flash-id
```

Przejdź dalej tylko wtedy, gdy suma się zgadza, a odpowiedź wymienia ESP32-S3 i 16 MB.

```sh
esptool --baud 460800 write-flash 0x0 tapofon-panel.merged.bin &&
  esptool verify-flash 0x0 tapofon-panel.merged.bin
```

Jeśli jedno z dwóch poleceń się nie uda, powtórz oba. Gdy oba się udadzą, uruchom usługę:
`systemctl start tapofon-paneld`.

Nie dodawaj `--after no-reset`. Panel zostaje wtedy w programie do wgrywania z ciemnym
ekranem, choć `tapofon-paneld` działa. Przy zatrzymanej usłudze program panelu uruchomi
ponownie `esptool --after hard-reset flash-id`.

## Kompilacja w Linuksie

Przygotuj Bash, curl, unzip, tar, GNU coreutils, g++, Python 3.12+ z venv,
ShellCheck, [Arduino CLI 1.3.1](https://github.com/arduino/arduino-cli/releases/tag/v1.3.1)
i około 8 GB wolnego miejsca. Skrypty nie zapisują urządzenia. Dwie kompilacje
tego samego commita na tym samym typie procesora dają identyczny plik
`tapofon-panel.merged.bin`, więc `SHA256SUMS` możesz porównać z kompilacją GitHub
Actions (x86-64). Kompilacja na ARM różni się od niej 65 bajtami: skrótem pliku
ELF i zależnymi od niego sumami kontrolnymi. Program jest ten sam. W kopii bez Gita
ustaw `SOURCE_DATE_EPOCH`, inaczej kompilacja zapisze bieżący czas.

Przypięte biblioteki dają 39 ostrzeżeń kompilatora, pliki tego projektu żadnego.
Po aktualizacji wersji porównaj: 38 brakujących inicjalizatorów w nagłówkach SDK
`gpspi_flash_ll.h` i `spimem_flash_ll.h` oraz jedno przestarzałe wywołanie
w `Bus_RGB.cpp` z LovyanGFX.

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r test/requirements.txt
bash scripts/test
bash scripts/build
```

[Licencja MIT](LICENSE) · [Biblioteki](NOTICE.md)
