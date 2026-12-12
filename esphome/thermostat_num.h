#pragma once
// Shared number parsing for the room list and the weather payload.
#include <cmath>
#include <cstdlib>
#include <string>

inline float thermostat_to_float(const std::string &s) {
  if (s.empty())
    return NAN;
  char *end = nullptr;
  float v = strtof(s.c_str(), &end);
  return end == s.c_str() ? NAN : v;
}
