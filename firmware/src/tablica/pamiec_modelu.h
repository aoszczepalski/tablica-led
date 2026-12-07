#pragma once
// Na czas wczytywania danych wszystkie alokacje (także małe, od 16 B) idą do PSRAM: model danych (kraje, notowania,
// pogoda, sesje) i listy wierszy Diagnostyki to wiele małych bloków, które inaczej zostają w pamięci wewnętrznej na stałe
// i ją rozdrabniają. Poza tym zakresem próg to 2048 B (setup: heap_caps_malloc_extmem_enable(2048)).
//
// Próg jest jeden na cały program, a zakresów może być kilka naraz (zadanie pobierania, setup, pilot), więc licznik
// zagnieżdżeń: próg wraca do 2048 B dopiero, gdy wyjdzie ostatni zakres. Dawniej każdy zakres na końcu przywracał 2048 B
// sam, więc wcześniej kończący się zakres odbierał PSRAM drugiemu, który jeszcze trwał (jego bloki lądowały w pamięci
// wewnętrznej). Tylko alokacje bez jawnych flag (malloc, new) podlegają progowi; bufory DMA i jawnie wewnętrzne nie.
#include <esp_heap_caps.h>

#include <atomic>

class ModelInPsram {
 public:
  ModelInPsram() {
    if (depth().fetch_add(1) == 0) heap_caps_malloc_extmem_enable(16);
  }
  ~ModelInPsram() {
    if (depth().fetch_sub(1) == 1) heap_caps_malloc_extmem_enable(2048);
  }
  ModelInPsram(const ModelInPsram&) = delete;
  ModelInPsram& operator=(const ModelInPsram&) = delete;

 private:
  static std::atomic<int>& depth() {
    static std::atomic<int> count{0};
    return count;
  }
};
