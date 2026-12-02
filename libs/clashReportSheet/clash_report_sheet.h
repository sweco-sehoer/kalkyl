#pragma once
#include <glaze/glaze.h>

#include "clashReportSheet/clash_report.h"

namespace kalkyl::clashreportsheet {

// Redovisningen i detaljfönstret: en Report (celler i ett rutnät med sammanslagningar, fyllning,
// ramar och delvis grå text) ritad som Excel-utskriften, på ett blad som ser ut som papper också i
// mörkt läge. Bladet tar inga inmatningar. Det rullar i båda led när det inte ryms.
class ClashReportSheet : public glaze::Panel {
public:
    ClashReportSheet();

    // Byter innehållet och ritar om. Bladet får sin naturliga storlek när fönstret är öppet.
    void setReport(Report report);
    const Report& report() const;

    // Tooltipen för cellen under punkten.
    glaze::TrText toolTipAt(const glaze::Ctx& c, float x, float y) const override;

protected:
    void draw(const glaze::Ctx& c) override;
    // Bladets naturliga storlek i logiska px: kolumnerna och raderna plus luften runt om. En satt
    // bredd eller höjd vinner (GlazeUI:s axelregel).
    gfx::Sizef contentSize(const glaze::Ctx& c) const override;
    // Samma storlek i fysiska px, så att rullningen täcker allt.
    gfx::Sizef contentExtent(const glaze::Ctx& c) const override;

private:
    Report report_;
};

} // namespace kalkyl::clashreportsheet
