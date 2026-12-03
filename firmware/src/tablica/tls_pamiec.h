#pragma once
// Duże bufory mbedTLS (rekordy TLS do ok. 16,6 KB, parsowanie certyfikatów) w pamięci zewnętrznej PSRAM zamiast
// w skąpnej pamięci wewnętrznej (docs/11_odpornosc.md, punkt 5). Wołać raz, na początku setup(), przed
// jakimkolwiek połączeniem TLS. Zwraca false, gdy biblioteka nie pozwala podmienić alokatora (zostaje domyślny).
bool tlsUseExternalMemory();
