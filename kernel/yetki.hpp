#pragma once

#include <stdint.h>

// Root oturumu: süreçlere izin (+ag, +tara, +yaz, +yakala) verme hakkı. Root kabuğu süreçlere
// kendiliğinden izin vermez, izin yine + ile açıkça istenir.
//
// Parolanın kendisi imajda yok: build.ps1 tuzlu özetini (PBKDF2-HMAC-SHA256) derleme anında üretir.
// Bu yalnızca sistemin içinden gelene karşı korur: diski eline geçiren çekirdeği değiştirebilir.
namespace yetki {

bool root_mu();

// Doğruysa root oturumu açılır. gecerli false ise (satır sınırı aşıldı) sonuç hep yanlıştır ama
// aynı iş yapılır: süre, denemenin ne kadar yaklaştığını söylemesin.
bool parola_sina(const void* parola, uint32_t boy, bool gecerli);

void root_birak();

// Üst üste yanlış denemenin cezası; doğru parola sıfırlar.
uint32_t ceza_ms();

// Parola derlenirken verilmedi: herkesin bildiği varsayılan kullanılıyor.
bool varsayilan_parola();

// Derleyicinin atamayacağı silme: parola bellekte kalmasın.
void sil(void* hedef, uint32_t boy);

void oz_sinama();

} // namespace yetki
