// Derleyicinin her C++ programında bekledikleri. Süreç çıkınca adres alanı toptan
// gider: statik yıkıcıları sıraya koymaya gerek yok.
extern "C" void* __dso_handle = nullptr;

extern "C" int __cxa_atexit(void (*)(void*), void*, void*) { return 0; }
