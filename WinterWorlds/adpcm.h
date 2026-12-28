#pragma once
#include <stdint.h>
// IMA ADPCM, 4 bits per sample, low half of each byte first. No hardware code, so it also runs on the PC.
struct Adpcm {
  int pos = 0, value = 0, index = 0;
  int next(const uint8_t* data, int samples) {
    static const int16_t steps[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
    static const int8_t move[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    if (pos >= samples) pos = value = index = 0;  // the piece starts again
    const int c = data[pos >> 1] >> ((pos & 1) * 4) & 15, s = steps[index];
    ++pos;
    const int d = (s >> 3) + (c & 4 ? s : 0) + (c & 2 ? s >> 1 : 0) + (c & 1 ? s >> 2 : 0);
    value += c & 8 ? -d : d;
    value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
    index += move[c & 7];
    index = index < 0 ? 0 : index > 88 ? 88 : index;
    return value;
  }
};
