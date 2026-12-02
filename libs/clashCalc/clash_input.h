#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "clashCalc/clash_calc.h"
#include "lineCalc/line_calc.h"
#include "lineHeight/line_height.h"
#include "poleTable/pole_table.h"

namespace kalkyl::clashcalc {

// Per stolpe-indatat som det sparas (clash_pole): kanonisk decimaltext, tom = inte ifyllt.
struct StoredPole {
    std::int64_t rowId = 0;
    Chain chain = Chain::Suspension;
    std::string poleType;
    std::string phase1X, phase1Z, phase3X, phase3Z;
    std::string top1X, top1Z, top2X, top2Z;
    std::string extraWeightKg;
    std::array<std::string, 3> chainLengthM;
    std::array<std::string, 3> chainWeightKg;
    std::string topHolderLengthM;        // topplinehållaren, krävs för Häng med topplina
    std::string topHolderWeightKg;
    bool sameSwingAsConductor = false;   // hängkedjan har linans utslag (raklinjestolpe)
    std::array<std::string, 3> avM;      // eget Av per fas, tom = länkat till Stolptabell efter
    std::string topAvM;                  // eget topplinans Av, tom = länkat till Linhöjder
    bool topAvFromFas2 = false;          // topplinans Av är stolpens Av FAS2
    bool operator==(const StoredPole&) const = default;
};

// Ett spanns egna linhöjder i sammanslagningen (clash_span), på de två radernas id. Tom text =
// länkat till fliken Linhöjder (mittfasen för faslinan, topplinan för topplinorna).
struct StoredSpan {
    lineheight::SpanKey key;
    std::string phaseHeightM;
    std::string topHeightM;
    bool operator==(const StoredSpan&) const = default;
};

// Ett spann utan egna linhöjder. Det sparas inte.
bool isEmptySpan(const StoredSpan& span);

// De poster vars spann finns bland lineheight::afterSpans(after) (projectdb tar bort resten).
std::vector<StoredSpan> keptSpans(const std::vector<StoredSpan>& stored,
                                  const std::vector<poletable::PoleRow>& after);

// Varifrån ett värde i fliken Sammanslagning kommer: länkat (ur Linhöjder eller Stolptabell efter),
// eget, stolpens Av FAS2 (kryssrutan), förvalet (Av FAS2 eller 25,0 m när länken saknar värdet)
// eller saknas helt.
enum class ValueSource { Linked, Manual, Fas2, Default, Missing };
struct ShownValue {
    std::string text;                    // kanonisk decimaltext, tom när värdet saknas
    ValueSource source = ValueSource::Missing;
    bool operator==(const ShownValue&) const = default;
};

// Stolpens Av per fas (eget, annars Stolptabell efter) och topplinans Av (kryssrutan ger Av FAS2,
// annars eget, annars Linhöjder och sist förvalet Av FAS2). pole får vara nullptr.
struct PoleValues {
    std::array<ShownValue, 3> av;
    ShownValue topAv;
    bool operator==(const PoleValues&) const = default;
};
PoleValues poleValues(const poletable::PoleRow& row, const StoredPole* pole,
                      const lineheight::StoredHeights& heights);

// Spannets linhöjder: eget, annars Linhöjder (mittfasen för fasen, topplinan för toppen), annars
// förvalet 25,0 m.
struct SpanValues {
    ShownValue phaseHeight;
    ShownValue topHeight;
    bool operator==(const SpanValues&) const = default;
};
SpanValues spanValues(const lineheight::SpanKey& key, const std::vector<StoredSpan>& spans,
                      const lineheight::StoredHeights& heights);

// Det gemensamma som det sparas (clash_settings). voltageKv är "72.5", "145", "170", "245", "420" eller tom.
struct StoredSettings {
    CalcMode mode = CalcMode::New;
    std::string voltageKv;
    std::string bundleHorizontalM;
    std::string bundleVerticalM;
    bool operator==(const StoredSettings&) const = default;
};

// Ett fält med tal i StoredPole eller StoredSettings och dess regel.
enum class Field {
    PhaseX, PhaseZ, TopX, TopZ,                 // får vara negativa
    ExtraWeight, ChainLength, ChainWeight,      // >= 0
    HolderLength, HolderWeight, BundleDistance, // >= 0
    Av,                                         // får vara negativt (lineheight::acceptAv)
    LineHeight                                  // >= 0
};
// tabletext::normalizeDecimal med fältets regel. Tom text ger "". Tomt svar = ogiltigt.
std::optional<std::string> acceptValue(Field field, std::string_view text);

// En tom post: Häng, ingen stolptyp, inga tal och kryssrutorna av. Den sparas inte.
bool isEmptyPole(const StoredPole& pole);

// Stolpens status enligt planen 9.4.1: tom, saknar något (missing i formulärets ordning, med
// fältnamnen i 9.8.1) eller ifylld. Egna Av och kryssrutan för topplinans Av räknas inte: en post
// med bara dem är tom.
enum class PoleState { Empty, Incomplete, Filled };
struct PoleStatus {
    PoleState state = PoleState::Empty;
    std::vector<std::string> missing;
    bool operator==(const PoleStatus&) const = default;
};
PoleStatus poleStatus(const StoredPole& pole);

// Statustexten i listan enligt 9.8.1: "Ifylld", "Tom" eller "Saknar {fält}, {fält} och {fält}".
// (Tillägg till planens API, så att texterna bara finns på ett ställe.)
std::string statusText(const PoleStatus& status);

// De poster vars rad finns i after och inte är helt tom (projectdb tar bort resten).
std::vector<StoredPole> keptPoles(const std::vector<StoredPole>& stored,
                                  const std::vector<poletable::PoleRow>& after);

// Listan: raderna i changedArea med poleview::kMargin som inte är helt tomma, i tabellens ordning,
// med stolpens status ur poles (en rad utan post är tom).
struct ListPole {
    int row = -1;
    std::int64_t rowId = 0;
    std::string label;
    PoleStatus status;
    bool operator==(const ListPole&) const = default;
};
std::vector<ListPole> poleList(const std::vector<poletable::PoleRow>& before,
                               const std::vector<poletable::PoleRow>& after,
                               const std::vector<StoredPole>& poles);

// Linorna ur Dokumentation, upplösta av projectdb::clashLines. top1 är topplina vänster och top2
// topplina höger (top1 när höger är Samma); båda är tomma utan topplina. missing är upplösningens texter.
struct DocLines {
    std::optional<linecalc::LineInput> phase;
    std::optional<linecalc::LineInput> top1;
    std::optional<linecalc::LineInput> top2;
    std::optional<Bundle> bundle;        // tom när Konfiguration har ett okänt värde
    std::vector<std::string> missing;
};

// Det detaljfönstret visar men beräkningen inte läser. Ingår inte i signaturen.
struct LineInfo {
    std::string name;
    double tensionMpa = 0;
    ShownValue height;                     // spannets linhöjd och varifrån den kommer
};
struct PoleInfo {
    std::string poleType;
    std::optional<double> groundZM;        // Koordinat Z mark (poletable::kHeight)
    std::optional<double> breakAngleGon;   // stolpens brytvinkel, också vid Spänn där indatat har 0
};
struct SpanInfo {
    LineInfo phase;
    std::optional<LineInfo> top1;
    std::optional<LineInfo> top2;
    std::array<PoleInfo, 2> poles;
};

// Ett spann i listan: raderna, etiketten ("ST0378–ST0379"), läget (med, inte med eller kan inte
// räknas), orsakerna (9.8.2 eller 9.8.3, i ordning), anmärkningarna (9.8.4), indatat när spannet
// kan räknas och signaturen (tom utan indata).
enum class SpanState { Ready, NotIncluded, Blocked };
struct PlannedSpan {
    int row1 = -1;
    int row2 = -1;
    std::int64_t rowId1 = 0;
    std::int64_t rowId2 = 0;
    std::string label;
    SpanState state = SpanState::NotIncluded;
    std::vector<std::string> reasons;
    std::vector<std::string> notes;
    std::optional<SpanInput> input;
    std::string signature;
    std::vector<std::string> shortNotes;   // de korta formerna av notes, lika många och i samma ordning
    std::optional<SpanInfo> info;          // namn, σ₀, linhöjd, stolptyp och Z mark; tomt utan indata
};

// Spannen mellan grannraderna i listan, med indatat ur stolptabellerna, det sparade (poles, spans),
// linhöjderna och topplinans Av (heights) och linorna. Av och linhöjder tas med poleValues och
// spanValues, och varje fas räknas med sitt eget Av i båda lägena. Räknar linornas lastfall med
// linecalc::calculateClashLine för spannets linhöjd (25,0 m när den saknas, med anmärkning).
std::vector<PlannedSpan> planSpans(const std::vector<poletable::PoleRow>& before,
                                   const std::vector<poletable::PoleRow>& after,
                                   const std::vector<StoredPole>& poles,
                                   const std::vector<StoredSpan>& spans,
                                   const StoredSettings& settings,
                                   const lineheight::StoredHeights& heights,
                                   const DocLines& lines);

// Indatat i kanonisk text: varje tal med std::to_chars, läget, flaggorna och texterna.
std::string signatureOf(const SpanInput& input);

} // namespace kalkyl::clashcalc
