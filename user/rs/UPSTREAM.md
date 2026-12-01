# RaidenScript kopyası

`src/`, `examples/` ve `LICENSE`, `RaidenTechnology/raidenscript` deposunun `6267b23`
işlemesinden alındı (`main.cpp`, `repl.*`, `capi.*`, `astdump.*` hariç). Bu dizinde
yalnızca `rs.cpp`, `yerli_main.cpp`, `testler/`, `os_testler/` ve `beklenen/` bize ait
(`os_testler/` çekirdek modüllerini kullanır, yerli karşılığı yoktur). Yukarıdan güncellemek: dosyaları
yeniden kopyala, `tools/rs-beklenen.ps1` ile beklenen çıktıları o işlemenin yerli
derlemesinden üret, `tum-testler -Yalniz rs` geçmeli.

## Yukarıdan ayrılan yerler

Hata ayıklayıcı (`rs -h`) için `src/` içinde üç küçük ekleme var; yukarıdan kopyalarken
yeniden uygulanmalı, `tum-testler -Yalniz hd` geçmeli:

- `interp.hpp`: `AdimFn`, `setAdim()`, `globals()` ve `adim_` üyesi.
- `interp.cpp`: `exec` başında, `Block` dışındaki her deyimden önce
  `adim_(deyim, derinlik_, *env_)` çağrısı.
- `value.hpp`: `Environment::vars()` salt okunur erişimi.
