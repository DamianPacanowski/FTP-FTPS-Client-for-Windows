FTP Client - instalator z aktualizacjami (dla klienta 1.0.1 i kolejnych wersji)

Rozpakuj katalog Installer obok main.cpp w projekcie klienta FTP.
Podmien komplet plikow instalatora. Nie zmieniaj kodu klienta ani ftp_version.h.
Otworz ponownie FTP_Setup.cbp (biblioteka version).
Najpierw zbuduj klienta w Release, potem Build > Rebuild instalatora.
Wynik: Installer\bin\Release\FTP_Setup.exe.

Instalator porownuje numery VERSIONINFO (cztery skladowe).
Brak aplikacji: instalacja. Starsza aplikacja: pytanie o aktualizacje.
Identyczna wersja: pytanie o ponowna instalacje.
Nowsza lub nieznana wersja: ostrzezenie, domyslna odpowiedz NIE.
W przypadku potwierdzenia podmieniany jest tylko FTP.exe.
Instalator nie modyfikuje profiles.ini, settings.ini ani languages.
Przed powrotem do starszej wersji zalecana jest kopia tych danych,
poniewaz sam klient moze zmieniac dane przy uruchomieniu.
Wersja osadzonego EXE musi odpowiadac wspolnemu naglowkowi ftp_version.h.
Instalator sprawdza proces FTP.exe i blokady pliku; przed instalacja zamknij FTP.
Nowy EXE jest zapisywany do pliku tymczasowego, weryfikowany i przenoszony
na docelowa sciezke. Nie jest nadpisywany przez bezposredni zapis.
Skrot na pulpicie jest odtwarzany, gdy go brakuje.

Testy: nowa instalacja, aktualizacja, reinstalacja, odmowa i akceptacja
powrotu do starszej wersji, uruchomiony klient, zachowanie danych.
Testuj downgrade na kopii danych. Nie przeprowadzono kompilacji Windows.

Jezyk instalatora jest wybierany automatycznie z pierwszego jezyka wyswietlania
Windows (GetUserPreferredUILanguages, MUI_LANGUAGE_NAME). Na przyklad de-DE
-> de-DE.lang -> de.lang -> en.lang. Pliki niepelne sa pomijane.
Dodawanie jezykow: skopiuj en.lang na np. de.lang i przetlumacz wszystkie
wartosci; zachowaj klucze i znaczniki {version}, {installed}, {path}, {code}.
Zapisz w UTF-8. Nazwa pliku musi odpowiadac znacznikowi jezyka Windows
(np. de, fr, pt-BR, zh-Hant). Nie zmieniaj setup.cpp ani setup.rc.
Wykonaj Build > Rebuild instalatora. Skrypt generate_languages.cmd jest
uruchamiany przez projekt przed kompilacja; odtwarza languages.generated.rc
z wszystkich plikow *.lang. Nie edytuj pliku wygenerowanego recznie.
Angielski en.lang jest wymaganym jezykiem awaryjnym. Nie ma okna wyboru.
Instalator nie potrzebuje plikow jezykowych na dysku podczas uruchomienia.
Przywrocono klasyczne okna MessageBoxW i ich oryginalne ikony.
Napisy przyciskow sa ustawiane z zasobow instalatora przez lokalny hook WH_CBT.
Jesli hook nie zadziala, przyciski pozostana w jezyku systemowym.
Bardzo dlugie przyszle tlumaczenia przyciskow moga wymagac korekty ukladu.
Przy zmianie wygladu nie zmieniono logiki instalacji ani wyboru jezyka.
Nie zmieniono jezyka ani ustawien klienta FTP.
Nie testowano kompilacji Windows ani wykonania skryptu cmd pod Windows.

Poprawka windres: identyfikatory FTP_LANG_* bez cudzyslowow; myslniki
w kodach jezykow sa zamieniane na podkreslenia tylko w nazwach zasobow.
Nazwy plikow pozostaja bez zmian (np. pt-BR.lang).
