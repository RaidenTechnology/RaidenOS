#pragma once

#include <stdint.h>

// I/O APIC: aygıt kesmelerini (klavye, PIT, seri port…) yerel APIC'lere
// dağıtan denetleyici; 8259 PIC'in yerini alan yarısı.
//
// Her girişi (GSI) 64 bitlik bir yönlendirme girdisi: vektör, kutup
// (yüksekte/alçakta etkin), tetik (kenar/seviye), maske ve hedef APIC.
// Yazmaçlara iki adımda ulaşılır: IOREGSEL'e indeks, IOWIN'den veri.
// Kaynak: Intel 82093AA veri sayfası §3.2.
//
// ISA IRQ numarası her zaman GSI numarası değildir: MADT'deki yeniden
// eşlemeler (ör. QEMU'da PIT'in IRQ0'ı → GSI 2) burada uygulanır.
namespace ioapic {

// acpi::kur() ve apic::kur()'dan sonra. Bütün girdileri maskeler.
void kur();

// ISA IRQ'sunu bu çekirdekte kesme::VEKTOR_ISA_TABANI + irq olarak açar.
// İşleyiciyi kesme::isleyici_kaydet ile kaydetmek ve EOI çağıranın işi.
void isa_ac(uint8_t irq);
void isa_maskele(uint8_t irq);

// Kesmeler açıkken: ISO bayrak çözümünü ve PIT kanal 0'ın kesmesinin I/O
// APIC'ten gerçekten geldiğini (maskeliyken gelmediğini) sınar.
void oz_sinama();

} // namespace ioapic
