#include "clashCalc/clash_input.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>

#include "autoMode/auto_mode.h"
#include "clashCalc/clash_parts.h"
#include "lineCalc/clash_cases.h"
#include "poleView/pole_view.h"
#include "tableText/table_text.h"

namespace kalkyl::clashcalc {

namespace {

// Tankstrecket (U+2013) mellan stolparna i ett spanns etikett.
constexpr const char* kDash = "–";

// Talet i en kanonisk decimaltext, tomt för tom eller ogiltig text.
std::optional<double> numberOf(const std::string& text) {
    if (text.empty()) return std::nullopt;
    return tabletext::parseDecimal(text);
}

// Sant när texten är ifylld.
bool filled(const std::string& text) { return !text.empty(); }

// Lägger till en rad i listan över det som saknas när villkoret gäller.
void addIf(bool missing, const char* name, std::vector<std::string>& out) {
    if (missing) out.emplace_back(name);
}

// Stolpens poster per radens id, för uppslag i listan och spannen.
std::map<std::int64_t, const StoredPole*> poleMap(const std::vector<StoredPole>& poles) {
    std::map<std::int64_t, const StoredPole*> map;
    for (const StoredPole& pole : poles) map[pole.rowId] = &pole;
    return map;
}

// Stolpens status ur posten på radens id. En rad utan post är tom.
PoleStatus statusOf(const std::map<std::int64_t, const StoredPole*>& map, std::int64_t rowId) {
    const auto it = rowId > 0 ? map.find(rowId) : map.end();
    if (it == map.end()) return {};
    return poleStatus(*it->second);
}

// Joinar namn som "a", "a och b" eller "a, b och c".
std::string joinNames(const std::vector<std::string>& names) {
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) out += (i + 1 == names.size()) ? " och " : ", ";
        out += names[i];
    }
    return out;
}

// Raden i Stolptabell efter som en stolpe i ett spann hör till, med det som beräkningen läser ur den.
struct PoleSource {
    const poletable::PoleRow* row = nullptr;
    const StoredPole* stored = nullptr;
    std::string label;
    std::int64_t rowId = 0;
    std::optional<double> north, east, zFas2, ah, breakAngle;
    std::array<std::optional<double>, 3> av;   // Av per fas ur poleValues
    PoleValues values;
};

// Läser stolpens värden ur raden, brytvinkeln ur breakAngles, det sparade ur posten och Av med
// poleValues.
PoleSource sourceOf(const std::vector<poletable::PoleRow>& after,
                    const std::vector<std::optional<double>>& angles, int row,
                    const std::map<std::int64_t, const StoredPole*>& map,
                    const lineheight::StoredHeights& heights) {
    PoleSource s;
    s.row = &after[static_cast<std::size_t>(row)];
    s.rowId = s.row->id;
    s.label = poleview::rowLabel(after, row);
    const auto it = map.find(s.rowId);
    s.stored = it == map.end() ? nullptr : it->second;
    s.north = poletable::numberValue(*s.row, poletable::kNorth);
    s.east = poletable::numberValue(*s.row, poletable::kEast);
    s.zFas2 = poletable::numberValue(*s.row, poletable::kZFas2);
    s.ah = poletable::numberValue(*s.row, poletable::kAh);
    s.values = poleValues(*s.row, s.stored, heights);
    for (std::size_t f = 0; f < 3; ++f) s.av[f] = numberOf(s.values.av[f].text);
    if (static_cast<std::size_t>(row) < angles.size()) s.breakAngle = angles[static_cast<std::size_t>(row)];
    return s;
}

// Arkets förval för faskonfigurationens avstånd (AG51, AG55). Duplex har "-" lodrätt och räknas som 0.
Offset bundleDefaults(Bundle bundle) {
    switch (bundle) {
        case Bundle::Simplex: return {0.0, 0.0};
        case Bundle::Duplex: return {0.225, 0.0};
        case Bundle::Triplex: return {0.3, 0.52};
    }
    return {};
}

// Linans lastfall ur calculateClashLine som beräkningens LineLoads.
LineLoads loadsOf(const linecalc::ClashLineResult& result, const conductor::Conductor& conductor,
                  double normalSpanM) {
    LineLoads loads;
    loads.selfWeightNPerM = conductor.weightNPerM;
    loads.normalSpanM = normalSpanM;
    loads.stakingMall = result.stakingMall;
    loads.windPressureNPerM2 = result.windPressureNPerM2;
    const auto& cases = linecalc::clashCases();
    for (std::size_t i = 0; i < kCaseCount; ++i) {
        const double factor = cases[i].windFactor;
        auto make = [factor](const linecalc::LoadCaseResult& r) {
            CaseLoad c;
            c.iceNPerM = r.iceNPerM;
            c.windNPerM = r.windNPerM;
            c.windFactor = factor;
            c.sagM = r.sagM;
            c.forceN = r.forceN;
            c.mall = r.mall;
            return c;
        };
        loads.ei[i] = make(result.ei[i]);
        loads.ep[i] = make(result.ep[i]);
    }
    return loads;
}

// Sant när två linor i Dokumentation ger samma beräkning, så att en topplina som gäller båda
// sidor räknas en gång.
bool sameWire(const linecalc::LineInput& a, const linecalc::LineInput& b) {
    if (!a.conductor || !b.conductor) return false;
    return conductor::sameConductorData(*a.conductor, *b.conductor) && a.normalSpanM == b.normalSpanM &&
           a.tensionMpa == b.tensionMpa && a.maxTempC == b.maxTempC && a.refTempC == b.refTempC;
}

// Skriver tal och texter i kanonisk form till signaturen: talen med std::to_chars (kortaste exakta
// form) och varje värde avslutat med semikolon.
class SignatureWriter {
public:
    void text(const std::string& value) {
        out_ += std::to_string(value.size());
        out_ += ':';
        out_ += value;
        out_ += ';';
    }
    void number(double value) {
        char buffer[64];
        const auto r = std::to_chars(buffer, buffer + sizeof buffer, value);
        out_.append(buffer, r.ptr);
        out_ += ';';
    }
    void integer(long long value) {
        out_ += std::to_string(value);
        out_ += ';';
    }
    void offset(const Offset& o) {
        number(o.xM);
        number(o.zM);
    }
    void optionalOffset(const std::optional<Offset>& o) {
        integer(o ? 1 : 0);
        if (o) offset(*o);
    }
    void array3(const std::array<double, 3>& a) {
        for (double v : a) number(v);
    }
    void load(const CaseLoad& c) {
        number(c.iceNPerM);
        number(c.windNPerM);
        number(c.windFactor);
        number(c.sagM);
        number(c.forceN);
        number(c.mall);
    }
    void loads(const LineLoads& l) {
        number(l.selfWeightNPerM);
        number(l.normalSpanM);
        number(l.stakingMall);
        number(l.windPressureNPerM2);
        for (const CaseLoad& c : l.ei) load(c);
        for (const CaseLoad& c : l.ep) load(c);
    }
    void optionalLoads(const std::optional<LineLoads>& l) {
        integer(l ? 1 : 0);
        if (l) loads(*l);
    }
    void pole(const PoleInput& p) {
        text(p.label);
        number(p.northM);
        number(p.eastM);
        number(p.zFas2M);
        number(p.bisectorGon);
        number(p.breakAngleGon);
        number(p.ahM);
        array3(p.avM);
        number(p.topAvM);
        integer(p.chain == Chain::Suspension ? 0 : 1);
        array3(p.chainLengthM);
        array3(p.chainWeightKg);
        number(p.extraWeightKg);
        number(p.topHolderLengthM);
        number(p.topHolderWeightKg);
        integer(p.sameSwingAsConductor ? 1 : 0);
        offset(p.phase1);
        offset(p.phase3);
        optionalOffset(p.top1);
        optionalOffset(p.top2);
    }
    std::string take() { return std::move(out_); }

private:
    std::string out_;
};

} // namespace

// Talet i ett sparat fält enligt fältets regel: kanonisk decimaltext, tom text ger "", och
// negativa tal godkänns bara för geometrins X och Z.
std::optional<std::string> acceptValue(Field field, std::string_view text) {
    const std::optional<std::string> canonical = tabletext::normalizeDecimal(text);
    if (!canonical) return std::nullopt;
    if (canonical->empty()) return canonical;
    const bool mayBeNegative = field == Field::PhaseX || field == Field::PhaseZ || field == Field::TopX ||
                               field == Field::TopZ || field == Field::Av;
    if (!mayBeNegative) {
        const std::optional<double> value = tabletext::parseDecimal(*canonical);
        if (!value || *value < 0) return std::nullopt;
    }
    return canonical;
}

// En post är tom när den har Häng, ingen stolptyp, inga tal och kryssrutorna av.
bool isEmptyPole(const StoredPole& pole) {
    if (pole.chain != Chain::Suspension || !pole.poleType.empty() || pole.sameSwingAsConductor ||
        pole.topAvFromFas2)
        return false;
    const std::string* single[] = {&pole.phase1X, &pole.phase1Z,       &pole.phase3X,         &pole.phase3Z,
                                   &pole.top1X,   &pole.top1Z,         &pole.top2X,           &pole.top2Z,
                                   &pole.extraWeightKg, &pole.topHolderLengthM, &pole.topHolderWeightKg,
                                   &pole.topAvM};
    for (const std::string* s : single)
        if (filled(*s)) return false;
    for (const auto* list : {&pole.chainLengthM, &pole.chainWeightKg, &pole.avM})
        for (const std::string& s : *list)
            if (filled(s)) return false;
    return true;
}

// Ett spann utan egna linhöjder.
bool isEmptySpan(const StoredSpan& span) {
    return !filled(span.phaseHeightM) && !filled(span.topHeightM);
}

// Behåller posterna vars spann är ett par grannrader i after.
std::vector<StoredSpan> keptSpans(const std::vector<StoredSpan>& stored,
                                  const std::vector<poletable::PoleRow>& after) {
    const std::vector<lineheight::SpanKey> keys = lineheight::afterSpans(after);
    std::vector<StoredSpan> kept;
    for (const StoredSpan& span : stored)
        if (std::find(keys.begin(), keys.end(), span.key) != keys.end()) kept.push_back(span);
    return kept;
}

// Av per fas ur posten eller Stolptabell efter, och topplinans Av i ordningen kryssrutan, eget,
// Linhöjder och förvalet Av FAS2.
PoleValues poleValues(const poletable::PoleRow& row, const StoredPole* pole,
                      const lineheight::StoredHeights& heights) {
    PoleValues v;
    const std::array<int, 3> columns = {poletable::kAv, poletable::kAv2, poletable::kAv3};
    for (std::size_t f = 0; f < 3; ++f) {
        if (pole && filled(pole->avM[f])) {
            v.av[f] = {pole->avM[f], ValueSource::Manual};
        } else {
            const std::string& linked = poletable::field(row, columns[f]);
            v.av[f] = {linked, filled(linked) ? ValueSource::Linked : ValueSource::Missing};
        }
    }
    const ShownValue& fas2 = v.av[1];
    if (pole && pole->topAvFromFas2) {
        v.topAv = {fas2.text, filled(fas2.text) ? ValueSource::Fas2 : ValueSource::Missing};
    } else if (pole && filled(pole->topAvM)) {
        v.topAv = {pole->topAvM, ValueSource::Manual};
    } else if (const auto it = heights.topAv.find(row.id); row.id > 0 && it != heights.topAv.end() &&
                                                           filled(it->second)) {
        v.topAv = {it->second, ValueSource::Linked};
    } else {
        v.topAv = {fas2.text, filled(fas2.text) ? ValueSource::Default : ValueSource::Missing};
    }
    return v;
}

// Linhöjderna för spannet: eget, annars Linhöjder, annars 25,0 m.
SpanValues spanValues(const lineheight::SpanKey& key, const std::vector<StoredSpan>& spans,
                      const lineheight::StoredHeights& heights) {
    const auto own = std::find_if(spans.begin(), spans.end(), [&](const StoredSpan& s) { return s.key == key; });
    const auto linked = lineheight::isValidKey(key) ? heights.spans.find(key) : heights.spans.end();
    const auto pick = [&](const std::string StoredSpan::*mine, const std::string lineheight::SpanHeights::*theirs) {
        if (own != spans.end() && filled((*own).*mine)) return ShownValue{(*own).*mine, ValueSource::Manual};
        if (linked != heights.spans.end() && filled(linked->second.*theirs))
            return ShownValue{linked->second.*theirs, ValueSource::Linked};
        return ShownValue{"25.0", ValueSource::Default};
    };
    SpanValues v;
    v.phaseHeight = pick(&StoredSpan::phaseHeightM, &lineheight::SpanHeights::middle);
    v.topHeight = pick(&StoredSpan::topHeightM, &lineheight::SpanHeights::top);
    return v;
}

// Stolpens status enligt 9.4.1: ifylld när geometrin, topparna (båda eller ingen av X och Z) och,
// vid Häng, de sex kedjevärdena och, med en topp, topplinehållarens längd och vikt finns. Fälten
// listas i formulärets ordning. Egna Av och kryssrutan för topplinans Av gör inte posten ifylld.
PoleStatus poleStatus(const StoredPole& pole) {
    PoleStatus status;
    StoredPole form = pole;
    form.avM = {};
    form.topAvM.clear();
    form.topAvFromFas2 = false;
    if (isEmptyPole(form)) return status;
    std::vector<std::string>& m = status.missing;
    addIf(!filled(pole.phase1X), "FAS1 X", m);
    addIf(!filled(pole.phase1Z), "FAS1 Z", m);
    addIf(!filled(pole.phase3X), "FAS3 X", m);
    addIf(!filled(pole.phase3Z), "FAS3 Z", m);
    if (filled(pole.top1X) || filled(pole.top1Z)) {
        addIf(!filled(pole.top1X), "TOPP1 X", m);
        addIf(!filled(pole.top1Z), "TOPP1 Z", m);
    }
    if (filled(pole.top2X) || filled(pole.top2Z)) {
        addIf(!filled(pole.top2X), "TOPP2 X", m);
        addIf(!filled(pole.top2Z), "TOPP2 Z", m);
    }
    if (pole.chain == Chain::Suspension) {
        const bool anyTop = filled(pole.top1X) || filled(pole.top1Z) || filled(pole.top2X) || filled(pole.top2Z);
        if (anyTop) {
            addIf(!filled(pole.topHolderLengthM), "topplinehållarens längd", m);
            addIf(!filled(pole.topHolderWeightKg), "topplinehållarens vikt", m);
        }
        for (int i = 0; i < 3; ++i)
            addIf(!filled(pole.chainLengthM[static_cast<std::size_t>(i)]),
                  ("kedjans längd FAS" + std::to_string(i + 1)).c_str(), m);
        for (int i = 0; i < 3; ++i)
            addIf(!filled(pole.chainWeightKg[static_cast<std::size_t>(i)]),
                  ("kedjans vikt FAS" + std::to_string(i + 1)).c_str(), m);
    }
    status.state = m.empty() ? PoleState::Filled : PoleState::Incomplete;
    return status;
}

// Statustexten i listan: "Ifylld", "Tom" eller "Saknar {fält}, {fält} och {fält}".
std::string statusText(const PoleStatus& status) {
    switch (status.state) {
        case PoleState::Empty: return "Tom";
        case PoleState::Filled: return "Ifylld";
        case PoleState::Incomplete: return "Saknar " + joinNames(status.missing);
    }
    return {};
}

// De poster vars rad finns i after och inte är helt tom, i den ordning de står.
std::vector<StoredPole> keptPoles(const std::vector<StoredPole>& stored,
                                  const std::vector<poletable::PoleRow>& after) {
    std::vector<StoredPole> kept;
    for (const StoredPole& pole : stored) {
        if (pole.rowId <= 0) continue;
        const bool alive = std::any_of(after.begin(), after.end(), [&](const poletable::PoleRow& row) {
            return row.id == pole.rowId && !poletable::isEmptyRow(row);
        });
        if (alive) kept.push_back(pole);
    }
    return kept;
}

// Raderna i det ändrade området ±kMargin som inte är helt tomma, med stolpens status.
std::vector<ListPole> poleList(const std::vector<poletable::PoleRow>& before,
                               const std::vector<poletable::PoleRow>& after,
                               const std::vector<StoredPole>& poles) {
    std::vector<ListPole> list;
    const std::vector<bool> marks = poleview::filterMarks(before, after);
    const poleview::MarkedRange area =
        poleview::changedArea(static_cast<int>(after.size()), marks, poleview::kMargin);
    if (area.first < 0) return list;
    const auto map = poleMap(poles);
    for (int row = area.first; row <= area.last; ++row) {
        const poletable::PoleRow& r = after[static_cast<std::size_t>(row)];
        if (poletable::isEmptyRow(r)) continue;
        ListPole item;
        item.row = row;
        item.rowId = r.id;
        item.label = poleview::rowLabel(after, row);
        item.status = statusOf(map, r.id);
        list.push_back(std::move(item));
    }
    return list;
}

// Spannen mellan grannraderna i listan. Ett spann med två ifyllda stolpar får sina orsaker i
// 9.8.3:s ordning eller, när allt finns, indatat med lastfallen och signaturen.
std::vector<PlannedSpan> planSpans(const std::vector<poletable::PoleRow>& before,
                                   const std::vector<poletable::PoleRow>& after,
                                   const std::vector<StoredPole>& poles,
                                   const std::vector<StoredSpan>& ownSpans,
                                   const StoredSettings& settings,
                                   const lineheight::StoredHeights& heights,
                                   const DocLines& lines) {
    std::vector<PlannedSpan> spans;
    const std::vector<ListPole> list = poleList(before, after, poles);
    if (list.size() < 2) return spans;
    const auto map = poleMap(poles);
    const std::vector<std::optional<double>> angles = automode::breakAngles(after);
    const CalcMode mode = settings.mode;

    for (std::size_t i = 0; i + 1 < list.size(); ++i) {
        const ListPole& lp1 = list[i];
        const ListPole& lp2 = list[i + 1];
        PlannedSpan span;
        span.row1 = lp1.row;
        span.row2 = lp2.row;
        span.rowId1 = lp1.rowId;
        span.rowId2 = lp2.rowId;
        span.label = lp1.label + kDash + lp2.label;

        // Inte med: en stolpe är tom eller saknar något.
        const bool ok1 = lp1.status.state == PoleState::Filled;
        const bool ok2 = lp2.status.state == PoleState::Filled;
        if (!ok1 || !ok2) {
            span.state = SpanState::NotIncluded;
            if (!ok1 && !ok2)
                span.reasons.push_back("Inte med: " + lp1.label + " och " + lp2.label + " är inte ifyllda.");
            else
                span.reasons.push_back("Inte med: " + (ok1 ? lp2.label : lp1.label) + " är inte ifylld.");
            for (const ListPole* lp : {&lp1, &lp2})
                if (lp->status.state == PoleState::Incomplete)
                    span.reasons.push_back(lp->label + ": " + statusText(lp->status) + ".");
            spans.push_back(std::move(span));
            continue;
        }

        // Kan inte räknas: något utanför formuläret saknas. Orsakerna står i ordningen i 9.8.3.
        const PoleSource s1 = sourceOf(after, angles, lp1.row, map, heights);
        const PoleSource s2 = sourceOf(after, angles, lp2.row, map, heights);
        const StoredPole& p1 = *s1.stored;
        const StoredPole& p2 = *s2.stored;
        std::vector<std::string>& why = span.reasons;
        const bool top1On = filled(p1.top1X) && filled(p2.top1X);
        const bool top2On = filled(p1.top2X) && filled(p2.top2X);

        const std::optional<double> voltage = numberOf(settings.voltageKv);
        if (!voltage) why.push_back("Välj spänningsnivå.");
        for (const std::string& text : lines.missing) why.push_back(text);
        if (lines.missing.empty() && !lines.phase) why.push_back("Faslinan saknas i Dokumentation.");
        if (!lines.bundle) why.push_back("Konfiguration i Dokumentation ska vara Singel, Duplex eller Triplex.");
        bool coordinates = true;
        for (const PoleSource* s : {&s1, &s2})
            if (!s->north || !s->east) {
                why.push_back(s->label + ": Koordinat N eller E saknas i Stolptabell efter.");
                coordinates = false;
            }
        for (const PoleSource* s : {&s1, &s2})
            if (!s->zFas2) why.push_back(s->label + ": Koordinat Z FAS2 saknas i Stolptabell efter.");
        if (coordinates && *s1.north == *s2.north && *s1.east == *s2.east)
            why.push_back(s1.label + " och " + s2.label + " har samma koordinater.");
        const auto oneSided = [&](const char* name, const std::string& a, const std::string& b) {
            if (filled(a) && !filled(b))
                why.push_back(std::string(name) + " är ifylld på " + s1.label + " men inte på " + s2.label + ".");
            else if (!filled(a) && filled(b))
                why.push_back(std::string(name) + " är ifylld på " + s2.label + " men inte på " + s1.label + ".");
        };
        oneSided("TOPP1", p1.top1X, p2.top1X);
        oneSided("TOPP2", p1.top2X, p2.top2X);
        if (top1On && !lines.top1) why.push_back("TOPP1 är ifylld, men Topplina vänster saknas i Dokumentation.");
        if (top2On && !lines.top2) why.push_back("TOPP2 är ifylld, men topplinan saknas i Dokumentation.");
        for (const PoleSource* s : {&s1, &s2}) {
            if (s->stored->chain != Chain::Suspension) continue;
            if (!s->breakAngle)
                why.push_back(s->label +
                              ": Brytvinkel saknas (första eller sista stolpen, eller en granne utan koordinater).");
        }
        for (const PoleSource* s : {&s1, &s2}) {
            if (s->stored->chain != Chain::Suspension) continue;
            if (!s->ah) why.push_back(s->label + ": Ah saknas i Stolptabell efter.");
            for (int f = 0; f < 3; ++f)
                if (!s->av[static_cast<std::size_t>(f)])
                    why.push_back(s->label + ": Av Fas" + std::to_string(f + 1) + " saknas i Stolptabell efter.");
        }
        const bool anyTop = top1On || top2On;

        // Linhöjderna: eget, annars mittfasen och topplinan i Linhöjder, annars förvalet.
        const SpanValues hv = spanValues(lineheight::spanKey(span.rowId1, span.rowId2), ownSpans, heights);
        const double phaseHeight = numberOf(hv.phaseHeight.text).value_or(kDefaultLineHeightM);
        const double topHeight = numberOf(hv.topHeight.text).value_or(kDefaultLineHeightM);
        if (hv.phaseHeight.source == ValueSource::Default) {
            span.notes.push_back("Linhöjd för mittfasen saknas i fliken Linhöjder. Förvalet 25,0 m används.");
            span.shortNotes.push_back("Linhöjd fas 25,0 m (förval)");
        }
        if (anyTop && hv.topHeight.source == ValueSource::Default) {
            span.notes.push_back("Linhöjd för topplinan saknas i fliken Linhöjder. Förvalet 25,0 m används.");
            span.shortNotes.push_back("Linhöjd topp 25,0 m (förval)");
        }

        // Lastfallen för varje lina, räknade när inget annat saknas.
        std::optional<LineLoads> phaseLoads, top1Loads, top2Loads;
        if (why.empty()) {
            const auto compute = [&](const linecalc::LineInput& line, double height) -> std::optional<LineLoads> {
                linecalc::ClashLineInput in;
                in.mode = mode;
                in.conductor = line.conductor;
                in.normalSpanM = line.normalSpanM;
                in.tensionMpa = line.tensionMpa;
                in.refTempC = line.refTempC;
                in.stakingTempC = line.maxTempC;
                in.lineHeightM = height;
                const linecalc::ClashLineCalculation calc = linecalc::calculateClashLine(in);
                if (!calc.result) {
                    for (const linecalc::LineIssue& issue : calc.issues)
                        if (issue.kind != linecalc::LineIssueKind::Warning) why.push_back(issue.message);
                    if (why.empty()) why.push_back("Linberäkningen gick inte att göra.");
                    return std::nullopt;
                }
                return loadsOf(*calc.result, *line.conductor, line.normalSpanM.value_or(0));
            };
            phaseLoads = compute(*lines.phase, phaseHeight);
            if (top1On) top1Loads = compute(*lines.top1, topHeight);
            if (top2On) {
                if (top1Loads && lines.top1 && sameWire(*lines.top1, *lines.top2))
                    top2Loads = top1Loads;
                else
                    top2Loads = compute(*lines.top2, topHeight);
            }
        }
        if (!why.empty()) {
            span.state = SpanState::Blocked;
            span.notes.clear();
            span.shortNotes.clear();
            spans.push_back(std::move(span));
            continue;
        }

        // Indatat: bäringen ur koordinaterna och brytvinklarna, och varje stolpe för sig.
        SpanInput input;
        Settings& st = input.settings;
        st.mode = mode;
        st.voltageKv = *voltage;
        st.bundle = *lines.bundle;
        const Offset defaults = bundleDefaults(st.bundle);
        st.bundleHorizontalM = numberOf(settings.bundleHorizontalM).value_or(defaults.xM);
        st.bundleVerticalM = numberOf(settings.bundleVerticalM).value_or(defaults.zM);

        const std::array<double, 2> bearing =
            bisectorBearings(mode, *s1.north, *s1.east, s1.breakAngle.value_or(0), *s2.north, *s2.east,
                             s2.breakAngle.value_or(0));
        const auto makePole = [&](const PoleSource& s, double bisector, bool top) {
            PoleInput p;
            const StoredPole& sp = *s.stored;
            p.label = s.label;
            p.northM = *s.north;
            p.eastM = *s.east;
            p.zFas2M = *s.zFas2;
            p.bisectorGon = bisector;
            p.chain = sp.chain;
            p.phase1 = {numberOf(sp.phase1X).value_or(0), numberOf(sp.phase1Z).value_or(0)};
            p.phase3 = {numberOf(sp.phase3X).value_or(0), numberOf(sp.phase3Z).value_or(0)};
            if (filled(sp.top1X) && filled(sp.top1Z))
                p.top1 = Offset{numberOf(sp.top1X).value_or(0), numberOf(sp.top1Z).value_or(0)};
            if (filled(sp.top2X) && filled(sp.top2Z))
                p.top2 = Offset{numberOf(sp.top2X).value_or(0), numberOf(sp.top2Z).value_or(0)};
            if (sp.chain == Chain::Suspension) {
                p.breakAngleGon = s.breakAngle.value_or(0);
                p.ahM = s.ah.value_or(0);
                for (std::size_t f = 0; f < 3; ++f) {
                    p.avM[f] = s.av[f].value_or(0);
                    p.chainLengthM[f] = numberOf(sp.chainLengthM[f]).value_or(0);
                    p.chainWeightKg[f] = numberOf(sp.chainWeightKg[f]).value_or(0);
                }
                p.extraWeightKg = numberOf(sp.extraWeightKg).value_or(0);
                p.topHolderLengthM = numberOf(sp.topHolderLengthM).value_or(0);
                p.topHolderWeightKg = numberOf(sp.topHolderWeightKg).value_or(0);
                p.sameSwingAsConductor = sp.sameSwingAsConductor;
                p.topAvM = p.avM[1];
                if (top && mode == CalcMode::New) {
                    p.topAvM = numberOf(s.values.topAv.text).value_or(p.avM[1]);
                    if (s.values.topAv.source == ValueSource::Default) {
                        span.notes.push_back("Topplinans Av saknas för " + s.label + ". Av Fas2 används.");
                        span.shortNotes.push_back("Av topp = Av Fas2 (" + s.label + ")");
                    }
                }
            }
            return p;
        };
        input.pole1 = makePole(s1, bearing[0], anyTop);
        input.pole2 = makePole(s2, bearing[1], anyTop);
        input.phase = *phaseLoads;
        input.top1 = top1Loads;
        input.top2 = top2Loads;
        if (!top1On) {
            input.pole1.top1.reset();
            input.pole2.top1.reset();
        }
        if (!top2On) {
            input.pole1.top2.reset();
            input.pole2.top2.reset();
        }

        // Det fönstret visar men beräkningen inte läser: linornas namn och σ₀, linhöjderna, stolptyp och Z mark.
        const auto lineInfo = [&](const linecalc::LineInput& line, const ShownValue& height) {
            LineInfo li;
            if (line.conductor) li.name = line.conductor->name;
            li.tensionMpa = line.tensionMpa.value_or(0);
            li.height = height;
            return li;
        };
        SpanInfo info;
        info.phase = lineInfo(*lines.phase, hv.phaseHeight);
        if (top1On) info.top1 = lineInfo(*lines.top1, hv.topHeight);
        if (top2On) info.top2 = lineInfo(*lines.top2, hv.topHeight);
        for (std::size_t k = 0; k < 2; ++k) {
            const PoleSource& s = k == 0 ? s1 : s2;
            info.poles[k].poleType = s.stored->poleType;
            info.poles[k].groundZM = poletable::numberValue(*s.row, poletable::kHeight);
            info.poles[k].breakAngleGon = s.breakAngle;
        }
        span.info = std::move(info);

        span.state = SpanState::Ready;
        span.signature = signatureOf(input);
        span.input = std::move(input);
        spans.push_back(std::move(span));
    }
    return spans;
}

// Indatat i kanonisk text: läget, flaggorna, texterna och varje tal i SpanInput med
// std::to_chars. Två lika texter betyder exakt samma beräkning.
std::string signatureOf(const SpanInput& input) {
    SignatureWriter w;
    const Settings& s = input.settings;
    w.integer(s.mode == CalcMode::Excel ? 0 : 1);
    w.number(s.voltageKv);
    w.integer(static_cast<int>(s.bundle));
    w.number(s.bundleHorizontalM);
    w.number(s.bundleVerticalM);
    w.number(s.gravity);
    w.number(s.pi);
    w.pole(input.pole1);
    w.pole(input.pole2);
    w.loads(input.phase);
    w.optionalLoads(input.top1);
    w.optionalLoads(input.top2);
    return w.take();
}

} // namespace kalkyl::clashcalc
