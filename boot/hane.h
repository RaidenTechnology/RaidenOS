/*
 * '0' ve '1' hanelerinin 6x10'luk bit eşlemleri: RaidenOS'un ekrandaki tek
 * "yazı tipi". Yükleyicinin açılış ekranı (C) ile çekirdeğin gösterisi (C++)
 * aynı haneleri çizer. Satır başına 6 bit, bit 5 en soldaki sütun.
 *
 * Hücre tasarımda 8x12: hanenin çevresinde 1 piksel boşluk. Başka ölçekte
 * hücrenin her pikseli, merkezinin tasarım hücresinde düştüğü yerden
 * örneklenir (en yakın komşu).
 */
#ifndef RAIDEN_HANE_H
#define RAIDEN_HANE_H

#include <stdint.h>

#define HANE_G 6
#define HANE_Y 10

static const uint8_t HANE[2][HANE_Y] = {
    {0x1E, 0x33, 0x33, 0x37, 0x3B, 0x33, 0x33, 0x33, 0x33, 0x1E},   /* 0: eğik çizgili */
    {0x0C, 0x1C, 0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3F},   /* 1: ayaklı */
};

#endif
