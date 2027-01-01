#ifndef FAST_H
#define FAST_H
/* sines from a table and roots from the DS's own circuit: the library's take several times as long. Included before everything else, see Makefile */
#include <math.h>
float fast_sin(float a); float fast_cos(float a); float fast_root(float v);
#define sinf fast_sin
#define cosf fast_cos
#define tanf(a) ({ const float a_ = (a); fast_sin(a_) / fast_cos(a_); })
#define sqrtf fast_root
#endif
