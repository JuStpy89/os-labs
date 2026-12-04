#include <math.h>
#include "library.h"

float sin_integral(float a, float b, float e) {
    if (e <= 0 || b <= a) {
        return 0;
    }

    double n = ceil((b - a) / e);
    if (n < 1) {
        n = 1;
    }
    if (n > 100000000) {
        n = 100000000;
    }

    double h = ((double)b - a) / n;
    double sum = (sin(a) + sin(b)) / 2;
    for (int i = 1; i < n; i++) {
        sum += sin(a + i * h);
    }
    return sum * h;
}

float area(float a, float b) {
    return a * b / 2;
}
