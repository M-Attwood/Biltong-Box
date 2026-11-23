// sensirion_crc.h - the checksum used by Sensirion sensors (SHT3x and SHT4x).
//
// Every 2 data bytes the sensor sends are followed by 1 checksum byte (a CRC).
// We compute the CRC of the 2 bytes ourselves; if it doesn't match the one the
// sensor sent, a bit got corrupted on the wire and we throw the reading away.
//
// "inline" lets this function live in a header that several .cpp files include,
// without the linker complaining that it was defined twice.

#pragma once
#include <Arduino.h>

// CRC-8 from the datasheets: polynomial 0x31 (x^8 + x^5 + x^4 + 1), start value 0xFF.
inline uint8_t sensirionCrc8(const uint8_t* data, size_t len) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}
