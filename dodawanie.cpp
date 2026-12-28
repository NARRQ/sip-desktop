#include <iostream>

int main() {
    double pierwsza;
    double druga;

    std::cout << "Podaj dwie liczby oddzielone spacją: ";
    if (!(std::cin >> pierwsza >> druga)) {
        std::cerr << "Błąd: podaj dwie poprawne liczby.\n";
        return 1;
    }

    std::cout << "Suma: " << pierwsza + druga << '\n';
    return 0;
}
