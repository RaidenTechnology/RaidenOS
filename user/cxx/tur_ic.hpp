#pragma once

#include <typeinfo>

// tur_bilgisi.cpp'nin istisna.cpp'ye açtığı yüz.
namespace __raiden_tur {

bool isaretci_mi(const std::type_info* t);

// Atılan tür yakalayıcıya uyuyor mu? Uyarsa nesne yakalayıcının göreceği adrestir.
bool esle(const std::type_info* yakalayan, const std::type_info* atilan, void*& nesne);

[[noreturn]] void yakalanmadi(const std::type_info* t);

} // namespace __raiden_tur
