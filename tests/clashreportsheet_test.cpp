// Redovisningsbladet (libs/clashReportSheet) i ett dolt fönster med provet ur ref/ (clashcalc_sample.h): bladets
// naturliga storlek, tooltipen för en cell och två bilder, redovisning_indata.png och redovisning_resultat.png i
// KALKYL_PROV_DIR, där färgerna i planen räknas. Utan skärm svarar testet 77.

#include <glaze/glaze.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "clashReportSheet/clash_report_sheet.h"
#include "clashcalc_sample.h"

#ifndef KALKYL_PROV_DIR
#define KALKYL_PROV_DIR "."
#endif

using namespace kalkyl::clashreportsheet;
namespace cc = kalkyl::clashcalc;

namespace {

int g_failures = 0;

// Räknar ett misslyckande och skriver var det hände.
void report(bool ok, const char* expr, const char* file, int line)
{
    if (ok)
        return;
    ++g_failures;
    std::cerr << file << ":" << line << ": CHECK misslyckades: " << expr << std::endl;
}
#define CHECK(...) report(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)

// Testfönstret: bladet fyller hela ytan.
class TestWindow : public glaze::AppWindow {
public:
    TestWindow() : glaze::AppWindow("Redovisning", 1500, 1130)
    {
        sheet = add<ClashReportSheet>();
        sheet->name = "sheet";
        sheet->dock = glaze::Dock::Fill;
    }
    ClashReportSheet* sheet = nullptr;
};

// Antalet bildpunkter med exakt färgen.
int countColor(const std::vector<std::uint8_t>& px, int r, int g, int b)
{
    int n = 0;
    for (std::size_t i = 0; i + 3 < px.size(); i += 4)
        if (px[i] == r && px[i + 1] == g && px[i + 2] == b)
            ++n;
    return n;
}

// Ritar rapporten i ett dolt fönster och skriver bilden till KALKYL_PROV_DIR/<name>. Räknar färgerna i colors
// (rgb, minsta antal bildpunkter). Svarar false utan skärm.
bool renderReport(const Report& rep, const std::string& name,
                  const std::vector<std::array<int, 4>>& colors)
{
    TestWindow w;
    w.sheet->setReport(rep);
    CHECK(w.sheet->report().cells.size() == rep.cells.size());
    w.setOffscreen(true);
    w.show();
    if (!w.isOpen())
        return false;
    w.window().renderFrame();
    std::vector<std::uint8_t> px;
    int pw = 0, ph = 0;
    CHECK(w.window().captureFrame(px, pw, ph) && pw > 0 && ph > 0);
    for (const auto& c : colors) {
        const int n = countColor(px, c[0], c[1], c[2]);
        if (n < c[3])
            std::cerr << name << ": färgen " << c[0] << "," << c[1] << "," << c[2] << " har " << n << " bildpunkter, minst " << c[3]
                      << std::endl;
        CHECK(n >= c[3]);
    }
    std::error_code ec;
    std::filesystem::create_directories(KALKYL_PROV_DIR, ec);
    CHECK(gfx::encodePng(std::string(KALKYL_PROV_DIR) + "/" + name, px, pw, ph));
    return true;
}

} // namespace

int main()
{
    cc::PlannedSpan span = cc::samplePlanned(cc::CalcMode::Excel);
    const cc::SpanCalculation calc = cc::calculateSpan(*span.input);
    CHECK(calc.result.has_value());
    if (!calc.result) {
        std::cerr << "provet gick inte att räkna" << std::endl;
        return 1;
    }
    const Report input = buildInputReport(span, *calc.result, "CL4 S1-3");
    const Report result = buildResultReport(span, *calc.result);

    // Färgerna i planen (2.2): ljusgrå, mörkgrå, ljusorange, mörkorange, rosa, ljusgrön, grön och vit.
    const std::vector<std::array<int, 4>> inputColors = {
        {217, 217, 217, 2000}, {166, 166, 166, 2000}, {255, 255, 255, 20000}};
    const std::vector<std::array<int, 4>> resultColors = {
        {217, 217, 217, 2000}, {166, 166, 166, 1000}, {252, 213, 180, 2000}, {226, 107, 10, 300},
        {230, 184, 183, 300},  {215, 228, 188, 300},  {146, 208, 80, 300},    {31, 73, 125, 100}};
    const bool drawn = renderReport(input, "redovisning_indata.png", inputColors) &&
                       renderReport(result, "redovisning_resultat.png", resultColors);

    if (drawn) {
        // Ett för litet avstånd: EJ OK i rött.
        cc::PlannedSpan big = cc::samplePlanned(cc::CalcMode::Excel);
        big.input->settings.voltageKv = 1500;
        const cc::SpanCalculation bigCalc = cc::calculateSpan(*big.input);
        CHECK(bigCalc.result.has_value());
        if (bigCalc.result)
            renderReport(buildResultReport(big, *bigCalc.result), "redovisning_ejok.png", {{255, 0, 0, 300}});
    } else {
        std::cout << "ingen display - bilderna hoppas över" << std::endl;
    }

    if (g_failures != 0) {
        std::cerr << g_failures << " misslyckade kontroller" << std::endl;
        return 1;
    }
    if (!drawn)
        return 77;
    std::cout << "clashreportsheet: alla kontroller gick igenom" << std::endl;
    return 0;
}
