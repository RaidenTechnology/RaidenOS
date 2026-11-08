#pragma once
#include <typeinfo>

namespace __raiden_tur {

bool isaretci_mi(const std::type_info* t);
bool esle(const std::type_info* yakalayan, const std::type_info* atilan, void*& nesne);
[[noreturn]] void yakalanmadi(const std::type_info* t);

}
