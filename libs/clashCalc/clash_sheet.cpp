#include "clashCalc/clash_sheet.h"

#include <algorithm>
#include <cctype>

#include "tableText/table_text.h"

namespace kalkyl::clashcalc {

namespace {

// Tooltipen för fälten som Spänn inte använder.
constexpr const char* kTensionTip = "Spännkedja: linan fäster i kedjeinfästningen, och fältet används inte.";

// Kanonisk decimaltext som den visas, med decimalkomma och decimalerna som de skrevs.
std::string shown(const std::string& canonical)
{
    return canonical.empty() ? std::string() : tabletext::formatDecimalText(canonical);
}

// Texten med ASCII-gemener, för jämförelser utan hänsyn till versaler.
std::string lowered(std::string_view text)
{
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

// Talfältet i posten för en rad, eller nullptr för en rad utan eget talfält.
std::string* numberField(StoredPole& pole, SheetItem item)
{
    switch (item) {
    case SheetItem::Phase1X: return &pole.phase1X;
    case SheetItem::Phase1Z: return &pole.phase1Z;
    case SheetItem::Phase3X: return &pole.phase3X;
    case SheetItem::Phase3Z: return &pole.phase3Z;
    case SheetItem::Top1X: return &pole.top1X;
    case SheetItem::Top1Z: return &pole.top1Z;
    case SheetItem::Top2X: return &pole.top2X;
    case SheetItem::Top2Z: return &pole.top2Z;
    case SheetItem::ChainLength1: return &pole.chainLengthM[0];
    case SheetItem::ChainLength2: return &pole.chainLengthM[1];
    case SheetItem::ChainLength3: return &pole.chainLengthM[2];
    case SheetItem::ChainWeight1: return &pole.chainWeightKg[0];
    case SheetItem::ChainWeight2: return &pole.chainWeightKg[1];
    case SheetItem::ChainWeight3: return &pole.chainWeightKg[2];
    case SheetItem::ExtraWeight: return &pole.extraWeightKg;
    case SheetItem::HolderLength: return &pole.topHolderLengthM;
    case SheetItem::HolderWeight: return &pole.topHolderWeightKg;
    default: return nullptr;
    }
}

// Av-radens fas (0-2), eller -1 för andra rader.
int avPhase(SheetItem item)
{
    switch (item) {
    case SheetItem::Av1: return 0;
    case SheetItem::Av2: return 1;
    case SheetItem::Av3: return 2;
    default: return -1;
    }
}

// Raden finns bara för hängstolpar: Spänn släcker den.
bool hangingItem(SheetItem item)
{
    switch (item) {
    case SheetItem::ChainLength1: case SheetItem::ChainLength2: case SheetItem::ChainLength3:
    case SheetItem::ChainWeight1: case SheetItem::ChainWeight2: case SheetItem::ChainWeight3:
    case SheetItem::ExtraWeight: case SheetItem::HolderLength: case SheetItem::HolderWeight:
    case SheetItem::SameSwing: case SheetItem::Av1: case SheetItem::Av2: case SheetItem::Av3:
    case SheetItem::TopAv: case SheetItem::TopAvFas2:
        return true;
    default:
        return false;
    }
}

// Tooltipen för ett länkat värde efter källan.
std::string linkTip(const ShownValue& v, const std::string& linkedFrom, const std::string& defaultTip)
{
    switch (v.source) {
    case ValueSource::Linked: return "Länkat ur " + linkedFrom + ". Skriv ett eget värde för sammanslagningen.";
    case ValueSource::Manual: return "Eget värde för sammanslagningen. Töm cellen för att länka igen.";
    case ValueSource::Fas2: return "Stolpens Av FAS2 (raden Topplinans Av = Av FAS2).";
    case ValueSource::Default: return defaultTip;
    case ValueSource::Missing: return "Saknas i " + linkedFrom + ". Skriv ett värde.";
    }
    return {};
}

} // namespace

// Raderna i tabellens ordning med texten i första spalten, slaget, talets regel och tooltipen.
const std::vector<SheetRowDef>& poleSheetRows()
{
    static const std::vector<SheetRowDef> rows = {
        {SheetItem::Status, "Status", SheetKind::Info, Field::PhaseX, "Vad som saknas för att stolpen ska räknas."},
        {SheetItem::PoleType, "Stolptyp (valfritt)", SheetKind::Text, Field::PhaseX, "Fri text, används inte i beräkningen."},
        {SheetItem::Chain, "Kedja", SheetKind::Choice, Field::PhaseX, "Häng (hängkedja) eller Spänn (spännkedja)."},
        {SheetItem::GeometryHeading, "Geometri (m, relativt FAS2)", SheetKind::Heading, Field::PhaseX, ""},
        {SheetItem::Phase1X, "FAS1 kedjeinfästning X", SheetKind::Number, Field::PhaseX, "X åt höger i tabellens riktning, relativt FAS2."},
        {SheetItem::Phase1Z, "FAS1 kedjeinfästning Z", SheetKind::Number, Field::PhaseZ, "Z uppåt, relativt FAS2."},
        {SheetItem::Phase3X, "FAS3 kedjeinfästning X", SheetKind::Number, Field::PhaseX, "X åt höger i tabellens riktning, relativt FAS2."},
        {SheetItem::Phase3Z, "FAS3 kedjeinfästning Z", SheetKind::Number, Field::PhaseZ, "Z uppåt, relativt FAS2."},
        {SheetItem::Top1X, "TOPP1 infästning X", SheetKind::Number, Field::TopX, "Topplina vänster. Tom när stolpen saknar topplina."},
        {SheetItem::Top1Z, "TOPP1 infästning Z", SheetKind::Number, Field::TopZ, "Topplina vänster. Tom när stolpen saknar topplina."},
        {SheetItem::Top2X, "TOPP2 infästning X", SheetKind::Number, Field::TopX, "Topplina höger. Tom när stolpen saknar topplina."},
        {SheetItem::Top2Z, "TOPP2 infästning Z", SheetKind::Number, Field::TopZ, "Topplina höger. Tom när stolpen saknar topplina."},
        {SheetItem::ChainHeading, "Isolatorkedja", SheetKind::Heading, Field::PhaseX, ""},
        {SheetItem::ChainLength1, "Längd FAS1 (m)", SheetKind::Number, Field::ChainLength, "Isolatorkedjans längd i meter."},
        {SheetItem::ChainLength2, "Längd FAS2 (m)", SheetKind::Number, Field::ChainLength, "Isolatorkedjans längd i meter."},
        {SheetItem::ChainLength3, "Längd FAS3 (m)", SheetKind::Number, Field::ChainLength, "Isolatorkedjans längd i meter."},
        {SheetItem::ChainWeight1, "Vikt FAS1 (kg)", SheetKind::Number, Field::ChainWeight, "Isolatorkedjans vikt i kg."},
        {SheetItem::ChainWeight2, "Vikt FAS2 (kg)", SheetKind::Number, Field::ChainWeight, "Isolatorkedjans vikt i kg."},
        {SheetItem::ChainWeight3, "Vikt FAS3 (kg)", SheetKind::Number, Field::ChainWeight, "Isolatorkedjans vikt i kg."},
        {SheetItem::ExtraWeight, "Tillsatsvikt (kg)", SheetKind::Number, Field::ExtraWeight, "Tillsatsvikten i kg, bara faserna. Tom betyder 0."},
        {SheetItem::HolderHeading, "Topplinehållare", SheetKind::Heading, Field::PhaseX, ""},
        {SheetItem::HolderLength, "Längd (m)", SheetKind::Number, Field::HolderLength, "Topplinehållarens längd i meter. Krävs för en hängstolpe med topplina."},
        {SheetItem::HolderWeight, "Vikt (kg)", SheetKind::Number, Field::HolderWeight, "Topplinehållarens vikt i kg. Krävs för en hängstolpe med topplina."},
        {SheetItem::SameSwing, "Samma utslag som linan", SheetKind::Check, Field::PhaseX, "Hängkedjan har samma utslag som linan (raklinjestolpe)."},
        {SheetItem::AvHeading, "Av (m)", SheetKind::Heading, Field::PhaseX, ""},
        {SheetItem::Av1, "Av FAS1", SheetKind::Number, Field::Av, "Viktspannet för FAS1."},
        {SheetItem::Av2, "Av FAS2", SheetKind::Number, Field::Av, "Viktspannet för FAS2."},
        {SheetItem::Av3, "Av FAS3", SheetKind::Number, Field::Av, "Viktspannet för FAS3."},
        {SheetItem::TopAv, "Topplinans Av", SheetKind::Number, Field::Av, "Viktspannet för topplinan."},
        {SheetItem::TopAvFas2, "Topplinans Av = Av FAS2", SheetKind::Check, Field::PhaseX, "Topplinans Av är stolpens Av FAS2."},
        {SheetItem::TableHeading, "Ur Stolptabell efter", SheetKind::Heading, Field::PhaseX, ""},
        {SheetItem::Ah, "Ah (m)", SheetKind::Info, Field::PhaseX, "Ah ur Stolptabell efter."},
        {SheetItem::BreakAngle, "Brytvinkel (gon)", SheetKind::Info, Field::PhaseX, "Brytvinkeln ur koordinaterna i Stolptabell efter."},
    };
    return rows;
}

// Radens plats i tabellen, -1 för ett fält som saknas.
int sheetRowOf(SheetItem item)
{
    const auto& rows = poleSheetRows();
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (rows[i].item == item)
            return static_cast<int>(i);
    return -1;
}

// Raden släcks av Spänn. Topplinans Av är också låst när kryssrutan Av FAS2 är ikryssad, och då
// öppnar Häng den inte.
bool opensWithSuspension(SheetItem item, const StoredPole& pole)
{
    return hangingItem(item) && !(item == SheetItem::TopAv && pole.topAvFromFas2);
}

// Cellens text, läge och tooltip för stolpen.
SheetCellView sheetCell(SheetItem item, const StoredPole& pole, const SheetPoleInfo& info)
{
    SheetCellView v;
    const bool tension = pole.chain == Chain::Tension;
    const int row = sheetRowOf(item);
    if (row >= 0)
        v.toolTip = poleSheetRows()[static_cast<std::size_t>(row)].toolTip;

    switch (item) {
    case SheetItem::Status:
        v.enabled = false;
        if (info.status.state == PoleState::Incomplete) {
            const std::size_t n = info.status.missing.size();
            v.text = "Saknar " + std::to_string(n) + " fält";
        } else {
            v.text = statusText(info.status);
        }
        v.toolTip = statusText(info.status) + ".";
        return v;
    case SheetItem::PoleType:
        v.text = pole.poleType;
        return v;
    case SheetItem::Chain:
        v.text = tension ? kSheetTension : kSheetSuspension;
        return v;
    case SheetItem::GeometryHeading:
    case SheetItem::ChainHeading:
    case SheetItem::HolderHeading:
    case SheetItem::AvHeading:
    case SheetItem::TableHeading:
        v.enabled = false;
        v.toolTip.clear();
        return v;
    case SheetItem::SameSwing:
        v.text = pole.sameSwingAsConductor ? "true" : "false";
        break;
    case SheetItem::TopAvFas2:
        v.text = pole.topAvFromFas2 ? "true" : "false";
        break;
    case SheetItem::Av1:
    case SheetItem::Av2:
    case SheetItem::Av3: {
        const int f = avPhase(item);
        const ShownValue& value = info.values.av[static_cast<std::size_t>(f)];
        v.text = shown(value.text);
        v.linked = value.source == ValueSource::Linked;
        v.dim = value.source == ValueSource::Missing;
        v.toolTip = linkTip(value, "Stolptabell efter (Av Fas" + std::to_string(f + 1) + ")", "");
        break;
    }
    case SheetItem::TopAv: {
        const ShownValue& value = info.values.topAv;
        v.text = shown(value.text);
        v.linked = value.source == ValueSource::Linked || value.source == ValueSource::Fas2;
        v.dim = value.source == ValueSource::Default || value.source == ValueSource::Missing;
        v.toolTip = linkTip(value, "fliken Linhöjder (topplinans Av)", "Saknas i fliken Linhöjder. Av FAS2 används.") +
                    " Används bara i läget Ny; läget Excel använder Av FAS2 som arket.";
        if (pole.topAvFromFas2)
            v.enabled = false;
        break;
    }
    case SheetItem::Ah:
        v.enabled = false;
        v.text = info.ahM ? tabletext::formatDecimal(*info.ahM) : std::string();
        return v;
    case SheetItem::BreakAngle:
        v.enabled = false;
        v.text = info.breakAngleGon ? tabletext::formatDecimal(*info.breakAngleGon, 2) : std::string();
        return v;
    default: {
        StoredPole copy = pole;
        if (const std::string* field = numberField(copy, item))
            v.text = shown(*field);
        break;
    }
    }

    if (tension && hangingItem(item)) {
        v.enabled = false;
        v.linked = false;
        v.toolTip = kTensionTip;
    }
    return v;
}

// Texten som radens värde enligt radens slag.
std::optional<std::string> acceptSheetText(SheetItem item, std::string_view text)
{
    const int row = sheetRowOf(item);
    if (row < 0)
        return std::nullopt;
    const SheetRowDef& def = poleSheetRows()[static_cast<std::size_t>(row)];
    const std::string t = tabletext::trimmed(text);
    switch (def.kind) {
    case SheetKind::Heading:
    case SheetKind::Info:
        return std::nullopt;
    case SheetKind::Text:
        return t;
    case SheetKind::Number:
        return acceptValue(def.field, t);
    case SheetKind::Choice: {
        const std::string l = lowered(t);
        if (t.empty() || l == "häng" || l == "hang" || t == "Häng" || t == "HÄNG")
            return std::string(kSheetSuspension);
        if (l == "spänn" || l == "spann" || t == "Spänn" || t == "SPÄNN")
            return std::string(kSheetTension);
        return std::nullopt;
    }
    case SheetKind::Check: {
        const std::string l = lowered(t);
        if (l == "true" || l == "ja" || l == "x" || l == "1")
            return std::string("true");
        if (l.empty() || l == "false" || l == "nej" || l == "0")
            return std::string("false");
        return std::nullopt;
    }
    }
    return std::nullopt;
}

// Det egna värdet: tomt när texten är tom eller samma tal som ett länkat eller förvalt värde.
std::string ownValue(const std::string& accepted, const ShownValue& shownValue)
{
    if (accepted.empty())
        return {};
    if (shownValue.source != ValueSource::Manual && !shownValue.text.empty()) {
        const auto a = tabletext::parseDecimal(accepted);
        const auto b = tabletext::parseDecimal(shownValue.text);
        if (a && b && *a == *b)
            return {};
    }
    return accepted;
}

// Skriver värdet i postens fält för raden.
bool applySheetValue(StoredPole& pole, SheetItem item, const std::string& accepted, const PoleValues& shownValues)
{
    const StoredPole before = pole;
    switch (item) {
    case SheetItem::PoleType: pole.poleType = accepted; break;
    case SheetItem::Chain: pole.chain = accepted == kSheetTension ? Chain::Tension : Chain::Suspension; break;
    case SheetItem::SameSwing: pole.sameSwingAsConductor = accepted == "true"; break;
    case SheetItem::TopAvFas2: pole.topAvFromFas2 = accepted == "true"; break;
    case SheetItem::Av1:
    case SheetItem::Av2:
    case SheetItem::Av3: {
        const auto f = static_cast<std::size_t>(avPhase(item));
        pole.avM[f] = ownValue(accepted, shownValues.av[f]);
        break;
    }
    case SheetItem::TopAv: pole.topAvM = ownValue(accepted, shownValues.topAv); break;
    default:
        if (std::string* field = numberField(pole, item))
            *field = accepted;
        break;
    }
    return !(pole == before);
}

// Kopians text: som cellen visas, kryssrutan som "Ja" eller tom.
std::string sheetCopyText(const SheetRowDef& row, const SheetCellView& cell)
{
    if (row.kind == SheetKind::Check)
        return cell.text == "true" ? "Ja" : "";
    return cell.text;
}

} // namespace kalkyl::clashcalc
