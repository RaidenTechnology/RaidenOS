# RaidenScript kopyası

`src/`, `examples/` ve `LICENSE`, `RaidenTechnology/raidenscript` deposunun `6267b23`
işlemesinden değiştirilmeden alındı (`main.cpp`, `repl.*`, `capi.*`, `astdump.*` hariç). Bu dizinde
yalnızca `rs.cpp`, `yerli_main.cpp`, `testler/`, `os_testler/` ve `beklenen/` bize ait
(`os_testler/` çekirdek modüllerini kullanır, yerli karşılığı yoktur). Yukarıdan güncellemek: dosyaları
yeniden kopyala, `tools/rs-beklenen.ps1` ile beklenen çıktıları o işlemenin yerli
derlemesinden üret, `tum-testler -Yalniz rs` geçmeli.
