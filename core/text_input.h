#pragma once
// Wejście tekstowe od użytkownika (własny napis i nazwy odliczań, docs/20_c5_napis_odliczanie.md): normalizacja do zbioru
// znaków, które mają obie czcionki tablicy (F3 i F5). Źródłem prawdy jest rdzeń: telefon robi to samo tylko po to, żeby
// pokazać "Na tablicy: ...", a tablica normalizuje jeszcze raz i odrzuca wszystko, co po normalizacji się różni.
// Bez alokacji i wyjątków; ta sama tabela co w firmware/pilot/napis.js (wspólne wektory: tests/vectors/napis_translit.tsv).
#include <string_view>

namespace tablica {

constexpr int kCustomTextMax = 40;     // najdłuższy własny napis (po normalizacji)
constexpr int kCountdownNameMax = 16;  // najdłuższa nazwa odliczania (po normalizacji)

struct NormalizeResult {
  int length = 0;          // liczba znaków zapisanych do bufora (bez zera)
  bool dropped = false;    // jakiś znak spoza zbioru został pominięty
  bool truncated = false;  // wejście było dłuższe niż limit (limit liczy się po normalizacji, ogonki go nie zjadają)
};

// Zamienia UTF-8 na wielkie litery A-Z, cyfry, spację i znaki ! $ % & ' ( ) + , - . / : (ogonki i znaki łacińskie na litery
// bez ogonków, typograficzne cudzysłowy i myślniki na ' i -, wielokropek na ..., białe znaki na spację). Inne znaki pomija.
// Ciągi spacji zwija, brzegi obcina. Wynik kończy zerem. out musi mieć co najmniej limit + 1 bajtów; limit 0 daje pusty napis.
// Operacja jest idempotentna: wynik podany ponownie wchodzi bez zmian.
NormalizeResult normalizeText(std::string_view in, char* out, int limit);

// Czy napis jest już znormalizowany i nie przekracza limitu (to, co tablica przyjmuje od telefonu).
bool isNormalizedText(std::string_view text, int limit);

}  // namespace tablica
