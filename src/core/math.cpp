#include "core/math.h"

std::mt19937 dice(9917);

Mat Mat::operator*(const Mat& b) const {
    Mat m;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            for (int k = 0; k < 4; k++) m.a[i + 4 * j] += a[i + 4 * k] * b.a[k + 4 * j];
    return m;
}
