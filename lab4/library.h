#ifndef LIBRARY_H
#define LIBRARY_H

float sin_integral(float a, float b, float e);
float area(float a, float b);

typedef float sin_integral_func(float a, float b, float e);
typedef float area_func(float a, float b);

#endif
