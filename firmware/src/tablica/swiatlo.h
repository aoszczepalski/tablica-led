#pragma once
// Czujnik światła BH1750 na magistrali I2C (GPIO13 SDA, GPIO14 SCL, docs/12_obudowa_czujnik_zasilanie.md).
// Włączany ustawieniem "Automatyczna jasność". Brak czujnika nie psuje niczego: odczyt zwraca -1.

namespace tablica {

// Wołać z pętli ekranu po każdej klatce. Sam ogranicza się do jednego odczytu na sekundę
// (w razie braku czujnika próba ponownego połączenia co 30 s). Zwraca ostatni dobry odczyt w luksach
// albo -1, gdy czujnika nie ma lub odczyt jest nieświeży.
double lightSensorPoll(bool enabled);

}  // namespace tablica
