#pragma once
// Drugi rdzeń do liczenia Mandelbrota: połowa wierszy tu, połowa w pętli programu.
#include "screens/mandelbrot_screen.h"

bool beginSecondCore();
// Wywoływać tylko z pętli programu (rdzeń 1).
void runOnBothCores(tablica::MandelbrotJob job, void* context);
