#pragma once

#include <stdint.h>

// Kaçak denetimi için: yaşayan blok sayısı ve bugüne dek açılan en yüksek adres.
uint64_t obek_canli();
uint64_t obek_tepe();
