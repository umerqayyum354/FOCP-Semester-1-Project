// HAsh FUnction

#include "bankchain.h"

string generateSeal(string text, int seed) {
    unsigned long long seal = seed;
    seal *= seal;

    unsigned long long multiplier = (4597582101316761ULL ^ seal) | 1;

    for (int i = 0; i < (int)text.length(); i++) {
        seal = seal ^ static_cast<unsigned char>(text[i]);
        seal = seal * multiplier;
    }

    seal ^= seal >> 33;
    seal = seal % 10000000000000000ULL;

    string finalSeal = to_string(seal);

    // Padding the zeros to fix the range of 16 digits :
    while (finalSeal.length() < 16) {
        finalSeal = '0' + finalSeal;
    }

    return finalSeal;
}
