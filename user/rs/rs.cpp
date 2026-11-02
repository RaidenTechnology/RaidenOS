// RaidenScript yorumlayıcısının RaidenOS girişi. user/rs/src upstream'in değiştirilmemiş
// kopyası (bkz. user/rs/UPSTREAM.md); yalnızca bu dosya bize ait.
//   rs                  etkileşimli
//   rs <dosya.rai>      imaja gömülü betiği çalıştırır
//   rs --version        sürüm
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "src/diag.hpp"
#include "src/interp.hpp"
#include "src/lexer.hpp"
#include "src/parser.hpp"
#include "src/resolver.hpp"
#include "src/source.hpp"

namespace {

// Upstream'in main.cpp'sindeki komutRun: aynı sıra, aynı çıkış kodları.
int calistir(const std::string& yol)
{
    auto kaynak = rs::Source::fromFile(yol);
    if (!kaynak) {
        std::cerr << "hata: dosya okunamadı: " << yol << '\n';
        return 1;
    }

    rs::Diagnostics tani(*kaynak);
    rs::Lexer lexer(*kaynak, tani);
    rs::Parser parser(*kaynak, lexer.tokenize(), tani);
    const rs::Program prog = parser.parseProgram();

    if (tani.hasErrors()) {
        tani.print(std::cerr);
        tani.printSummary(std::cerr);
        return 1;
    }

    rs::Diagnostics cozTani(*kaynak);
    rs::Resolver resolver(*kaynak, cozTani);
    resolver.resolve(prog);
    if (cozTani.hasErrors()) {
        cozTani.print(std::cerr);
        cozTani.printSummary(std::cerr);
        return 1;
    }

    rs::Interpreter yorumlayici(*kaynak, tani);
    if (!yorumlayici.run(prog)) {
        tani.print(std::cerr);
        tani.printSummary(std::cerr);
        return 1;
    }
    return 0;
}

// Upstream'in Repl sınıfının karşılığı: o yorumlayıcısını dışarı vermiyor, köprü burada
// kurulacak. Her turun nesneleri yaşamaya devam etmeli: işlevler AST'ye işaretçi tutar.
class Etkilesim {
public:
    Etkilesim()
    {
        oturum_kaynak_ = std::make_unique<rs::Source>("<repl>", "");
        oturum_tani_ = std::make_unique<rs::Diagnostics>(*oturum_kaynak_);
        yorumlayici_ = std::make_unique<rs::Interpreter>(*oturum_kaynak_, *oturum_tani_);
    }

    int dongu()
    {
        std::cout << "RaidenScript 0.0.1-faz1\nCikis: .cik ya da Ctrl+D, kesmek: Ctrl+C\n\n";
        std::string tampon, satir;
        for (;;) {
            std::cout << (tampon.empty() ? ">>> " : "... ") << std::flush;
            if (!std::getline(std::cin, satir)) break;
            if (tampon.empty()) {
                if (satir == ".cik" || satir == ".çık") break;
                if (satir.empty()) continue;
            }
            tampon += satir;
            tampon += '\n';
            // Blok içindeysek boş satır görene dek oku.
            const bool blokta = blok_aciyor(satir) || tampon.find('\n') != tampon.rfind('\n');
            if (blokta && !satir.empty()) continue;
            degerlendir(tampon);
            tampon.clear();
        }
        std::cout << "\ngorusuruz\n";
        return 0;
    }

private:
    static bool blok_aciyor(const std::string& satir)
    {
        for (auto i = satir.rbegin(); i != satir.rend(); ++i) {
            if (*i == ' ' || *i == '\t' || *i == '\r') continue;
            if (*i == '#') break;
            return *i == ':';
        }
        return false;
    }

    void degerlendir(const std::string& metin)
    {
        kaynaklar_.push_back(std::make_unique<rs::Source>("<repl>", metin));
        rs::Source& kaynak = *kaynaklar_.back();
        tanilar_.push_back(std::make_unique<rs::Diagnostics>(kaynak));
        rs::Diagnostics& tani = *tanilar_.back();

        rs::Lexer lexer(kaynak, tani);
        rs::Parser parser(kaynak, lexer.tokenize(), tani);
        programlar_.push_back(std::make_unique<rs::Program>(parser.parseProgram()));
        rs::Program& prog = *programlar_.back();
        if (tani.hasErrors()) {
            tani.print(std::cout);
            return;
        }

        // Çözümleyici uyarısız: tek satırda "kullanılmadı" uyarısı gürültü olur.
        rs::Diagnostics coz_tani(kaynak);
        rs::Resolver resolver(kaynak, coz_tani);
        resolver.resolve(prog);
        if (coz_tani.hasErrors()) {
            coz_tani.print(std::cout);
            return;
        }

        yorumlayici_->setDiagnostics(tani);
        if (!yorumlayici_->run(prog)) {
            tani.print(std::cout);
            return;
        }
        // Girdi tek ifadeyse değerini yaz.
        if (prog.stmts.size() == 1 && dynamic_cast<const rs::ExprStmt*>(prog.stmts[0].get())) {
            const rs::Value v = yorumlayici_->lastValue();
            if (!std::holds_alternative<rs::Nil>(v)) std::cout << rs::toRepr(v) << '\n';
        }
    }

    std::vector<std::unique_ptr<rs::Source>> kaynaklar_;
    std::vector<std::unique_ptr<rs::Diagnostics>> tanilar_;
    std::vector<std::unique_ptr<rs::Program>> programlar_;
    std::unique_ptr<rs::Source> oturum_kaynak_;
    std::unique_ptr<rs::Diagnostics> oturum_tani_;
    std::unique_ptr<rs::Interpreter> yorumlayici_;
};

} // namespace

#ifdef YERLI_SINAMA
int main(int argc, char** argv)
#else
extern "C" long ana(long argc, char** argv)
#endif
{
    if (argc < 2) return Etkilesim().dongu();
    const std::string ilk = argv[1];
    if (ilk == "--version" || ilk == "-v") {
        std::cout << "RaidenScript 0.0.1-faz1\n";
        return 0;
    }
    if (ilk == "run" && argc >= 3) return calistir(argv[2]);
    return calistir(ilk);
}
