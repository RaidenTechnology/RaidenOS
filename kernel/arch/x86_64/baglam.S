/*
 * Görev (iş parçacığı) bağlam değiştirme.
 *
 *   void baglam_degistir(uint64_t* eski_rsp, uint64_t yeni_rsp)
 *
 * System V'de rbx, rbp, r12–r15 çağrılanın sakladığı yazmaçlardır; geri
 * kalanını derleyici çağrıdan önce zaten kendisi saklar. O yüzden yalnızca
 * bu altısı eski görevin yığınına itilir, rsp eski göreve yazılır, yeni
 * görevin rsp'si yüklenip altısı ters sırayla çekilir. ret, yeni görevin
 * bir zamanlar baglam_degistir'i çağırdığı yere döner.
 *
 * Kesme işleyicisinin içinden de çağrılır (önleme): kesilen görevin kesme
 * çerçevesi kendi yığınında kalır; göreve geri dönülünce önce buradan,
 * sonra kesme_ortak'tan iretq ile kesildiği komuta döner.
 *
 * Kesmeler kapalı çağrılmalı (gorev.cpp'de KesmesizBolge ya da kesme içi).
 */
    .text
    .global baglam_degistir
    .type baglam_degistir, @function
baglam_degistir:
    pushq   %rbp
    pushq   %rbx
    pushq   %r12
    pushq   %r13
    pushq   %r14
    pushq   %r15
    movq    %rsp, (%rdi)
    movq    %rsi, %rsp
    popq    %r15
    popq    %r14
    popq    %r13
    popq    %r12
    popq    %rbx
    popq    %rbp
    ret
    .size baglam_degistir, . - baglam_degistir

/*
 * Yeni bir görevin ilk komutu. gorev::olustur yığını baglam_degistir'in
 * çekeceği düzende hazırlar: r12 = argüman, r13 = işlev, rbp = 0 (yığın
 * izi burada bitsin), dönüş adresi = burası.
 *
 * Buraya kesme işleyicisinin içinden de gelinebilir (IF=0) ve iretq'ten
 * geçilmez: kesmeleri açmak görevin ilk işi, yoksa hiç önlenemezdi.
 */
    .global gorev_baslangic
    .type gorev_baslangic, @function
gorev_baslangic:
    sti
    movq    %r12, %rdi
    call    *%r13
    call    gorev_bitti             /* gorev.cpp; dönmez */
    ud2
    .size gorev_baslangic, . - gorev_baslangic
