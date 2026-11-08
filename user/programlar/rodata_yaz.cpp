#include "../rt/raiden.hpp"

namespace {
const char metin[] = "degismemeli";
}

extern "C" long ana(long, char**)
{
    *const_cast<volatile char*>(metin) = 'x';
    return 99;
}
