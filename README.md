# Desktop SIP

Pierwszy etap: wymiana wiadomości tekstowych między dwoma klientami za pomocą `SIP MESSAGE` przez UDP, bez Asteriska. Aplikacja używa C++17, Qt 6 Widgets i PJSUA2. Nie obsługuje jeszcze rejestracji, rozmów głosowych, monitoringu ani zapisu historii.

## Budowanie — Debian 13 x86-64

```sh
sudo apt install build-essential cmake pkgconf qt6-base-dev ca-certificates curl
curl -fL https://codeload.github.com/pjsip/pjproject/tar.gz/refs/tags/2.15.1 -o pjproject-2.15.1.tar.gz
tar -xzf pjproject-2.15.1.tar.gz -C /tmp
rm pjproject-2.15.1.tar.gz
prefix="$PWD/.pjsip"
(
    cd /tmp/pjproject-2.15.1
    ./configure --prefix="$prefix" --disable-sound --disable-video --disable-ssl
    make dep
    make -j2
    make install
)
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/desktop-sip
```

Ta konfiguracja PJSIP nie obsługuje urządzeń dźwiękowych ani TLS; zmienimy ją w kolejnych etapach. Stary przykładowy `main.cpp` w katalogu głównym nie należy do celu `desktop-sip`.

## Próba w dwóch oknach

1. Otwórz dwa egzemplarze aplikacji. W pierwszym ustaw nazwę `alice`, adres lokalny `127.0.0.1` i port `5070`. W drugim ustaw `bob`, `127.0.0.1` i port `5071`.
2. W obu kliknij **Uruchom nasłuch**. W pierwszym oknie ustaw odbiorcę `sip:bob@127.0.0.1:5071` i wyślij tekst.
3. W drugim oknie sprawdź wiadomość i odpowiedz na `sip:alice@127.0.0.1:5070`. Adres nasłuchu jest widoczny nad konwersacją; identyfikator nadawcy w wiadomości nie musi zawierać jego portu.
4. Na dwóch komputerach ustaw zamiast `127.0.0.1` ich własne adresy IPv4 z sieci lokalnej. Jako adres odbiorcy wpisz adres i port drugiego komputera. Jeśli zapora blokuje ruch, dopuść odpowiedni port UDP tylko z zaufanej sieci.

Wiadomości `text/plain` mają limit 512 bajtów UTF-8. Odpowiedź SIP `2xx` potwierdza akceptację żądania, nie przeczytanie wiadomości. W tym trybie nadawcy nie są uwierzytelniani, a ruch nie jest szyfrowany. Używaj aplikacji w zaufanej sieci; nie wystawiaj portu do Internetu. Wiadomości pozostają w pamięci na czas otwarcia okna.

Test `sip-message-loopback` uruchamia dwa osobne procesy PJSUA2, przesyła tekst z polskimi znakami w obu kierunkach, oczekuje odpowiedzi `2xx` i sprawdza odrzucanie niepoprawnego adresu oraz zbyt długiej wiadomości.

## Windows (konfiguracja niezweryfikowana)

Wspólny projekt CMake ma ścieżkę dla Visual Studio 2022/MSVC x64. Potrzebne są Qt 6 dla MSVC i PJSIP zbudowany z tego samego wydania dla x64. Podaj `CMAKE_PREFIX_PATH` z instalacją Qt, `PJSIP_INCLUDE_DIRS` z katalogami `include` komponentów PJSIP oraz `PJSIP_LIBRARIES` z pełną listą bibliotek `.lib` PJSIP i jego zależności. W konfiguracji wielowariantowej można przed ścieżkami w tej liście użyć kwalifikatorów `debug` i `optimized`. Przykładowe polecenia po skonfigurowaniu ścieżek w CMake:

```powershell
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
windeployqt --release build\Release\desktop-sip.exe
```

Jeżeli budujesz PJSIP jako biblioteki współdzielone, obok pliku `.exe` muszą znaleźć się również wymagane DLL PJSIP i jego zależności. Budowanie i komunikacja Debian–Windows wymagają osobnego sprawdzenia.
