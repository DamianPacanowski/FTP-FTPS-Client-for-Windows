FTP Client 1.0.2 — dynamiczne zasoby językowe

AKTUALIZACJA PROJEKTU
1. Zamknij FTP.exe. Zachowaj kopię projektu 1.0.1 oraz danych użytkownika.
2. Rozpakuj zawartość ZIP do katalogu projektu zawierającego main.cpp i resouce.rc. Nie zastępuj FTP.ico, resouce.rc, projektu .cbp, katalogu Installer, profiles.ini ani settings.ini. Dotychczasowy resouce.rc nadal zawiera 101 ICON "FTP.ico" oraz #include "ftp_version.rc".
3. W Code::Blocks wybierz Reload All. W aktywnym projekcie FTP (nie FTP_Setup) wejdź do Project > Build options...; po lewej wybierz nazwę całego projektu FTP. Na karcie Pre/post build steps, w polu Pre-build steps dodaj nowy wiersz (nie usuwaj istniejących poleceń):

cmd /c call "$(PROJECT_DIR)generate_languages.cmd"

Zatwierdź OK i zapisz projekt. To konfiguracja jednorazowa; nie dodawaj ftp_version.rc ani languages.generated.rc jako osobno kompilowanych zasobów. Są już dołączone przez resouce.rc. Nie zmieniaj opcji linkera.
4. Wybierz Release oraz Build > Rebuild. Generator wytwarza languages.generated.rc z plików languages/*.lang przed kompilacją zasobów. Nie edytuj pliku generated ręcznie. Przy kolejnych zmianach plików .lang używaj Rebuild, aby wymusić odświeżenie zasobów.
5. Testuj bezpośrednio bin/Release/FTP.exe. Po testach wykonaj Rebuild projektu FTP_Setup; działający instalator sam pobierze FTP.exe oraz wersję 1.0.2 z ftp_version.h. Instalator z obsługą aktualizacji nie wymaga innych zmian.

DODAWANIE TŁUMACZEŃ
Skopiuj en.lang do np. languages/de.lang. Ustaw language.name=Deutsch, language.code=de, language.version=1.0.0 i pozostaw language.schema=1. Przetłumacz wartości, zachowując klucze i wymagane znaczniki {0}, {1} itd. Zapisz w UTF-8. Nazwa pliku musi być kodem języka, np. de.lang, pt-BR.lang, zh-Hant-TW.lang (ASCII: litery, cyfry, łączniki; bez spacji i znaków specjalnych), zgodnym z language.code bez względu na wielkość liter. Angielski en.lang jest wymagany przez generator. Użyj Build > Rebuild. Nie trzeba zmieniać C++ ani plików .rc. Wewnętrzne nazwy zasobów FTP_LANG_<kod> używają podkreślenia zamiast łącznika; program je normalizuje. Nazwy odtwarzanych plików są małymi literami (Windows zwykle traktuje wielkość liter w ścieżkach jako równoważną).

DZIAŁANIE
- Wszystkie prawidłowe osadzone tłumaczenia są wykrywane przez EnumResourceNamesW, odczytywane i synchronizowane z katalogiem languages obok EXE.
- Zachowano reguły aktualizacji według wersji, kopie zapasowe, odczyt zasobów bez zapisu oraz ochronę niezgodnych plików z wersji przyszłych. Dodatkowe zewnętrzne tłumaczenia nadal mogą być dodane bez kompilacji.
- Priorytet: wcześniej zapisany i dostępny wybór z settings.ini, następnie język interfejsu Windows (GetUserPreferredUILanguages, awaryjnie GetUserDefaultUILanguage i LCIDToLocaleName), następnie en. Pełny kod jest preferowany nad ogólnym; np. pt-BR > pt > en. Niekompletne tłumaczenia są odrzucane. Jeśli żaden pasujący język i angielski nie są dostępne, pojawia się angielski komunikat awaryjny.
- Wersja klienta: 1.0.2. Tłumaczenia pl/en pozostają w wersji 1.0.1, ponieważ teksty, klucze (146) i schemat się nie zmieniły. Nie wymusza to nadpisania istniejących tłumaczeń.
- Zachowano tryb ANSI/Unicode dotychczasowego projektu. W trybie ANSI wyświetlanie znaków spoza aktywnej strony kodowej Windows może być niepoprawne; pełna obsługa Unicode wymaga osobnego sprawdzenia i ewentualnej migracji formatu danych. Nie zmieniono formatu profili ani ustawień.

TESTY
A. Skopiuj wyłącznie nowy FTP.exe do pustego katalogu. Po uruchomieniu powinny powstać pl/en.lang, język powinien pasować do Windows.
B. Dodaj do źródłowego languages kompletne tłumaczenie de.lang, ustawiając language.code=de. Rebuild, następnie skopiuj wyłącznie EXE do kolejnego pustego katalogu. Sprawdź utworzenie de.lang i dostępność na liście języków. Na niemieckim Windows bez zapisanego wyboru powinno być domyślne.
C. Zmień język ręcznie i uruchom ponownie program. Wybór powinien pozostać. W katalogu testowym można usunąć settings.ini, aby sprawdzić ponownie automatyczny wybór.
D. Sprawdź połączenie z zapisanym profilem oraz przywracanie jego lokalnej ścieżki.

WERYFIKACJA
Wydzielone rzeczywiste funkcje normalizacji kodu języka, dopasowania regionalnego oraz wyboru języka z zapisanym ustawieniem przeszły testy C++11 w wariancie wąsko- i szerokoznakowym na Linuxie (odczyt pliku zastąpiony atrapą). Sprawdzono kompletność i niezmienioną zawartość 146 kluczy w obu plikach językowych, deklaracje zasobów oraz brak zmian w kodzie operacji GUI, FTP i profili. Nie przeprowadzono kompilacji Windows, uruchomienia skryptu CMD, kompilacji windres ani testu rzeczywistego odtwarzania zasobów na Windows; te kroki pozostają do weryfikacji.
