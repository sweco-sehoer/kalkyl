// Källorna för indata (planen 6.3): kedjan ur Sammanslagningen, spannet, normalspannet, ByggPM och
// förvalen, valen i kolumnen Källa, egna värden och kopian av en beräkning.
#include "localIceCalc/local_ice_calc.h"

#include "tableText/table_text.h"

#include <algorithm>
#include <cmath>

namespace kalkyl::localicecalc {

namespace {

// Platsen för ett indatafält i Effective::fields (kInputFields-ordning).
std::size_t indexOf(Field field)
{
    return static_cast<std::size_t>(field) - static_cast<std::size_t>(Field::ChainLength);
}

// Talet som kanonisk decimaltext (punkt) respektive som visad text (decimalkomma).
std::string canonical(double value)
{
    return tabletext::formatDecimal(value, -1, '.');
}
std::string shown(double value)
{
    return tabletext::formatDecimal(value, -1, ',');
}

// Rubriken inom citattecken som i texterna i planen 7.7.
std::string quoted(Field field)
{
    return "”" + std::string(fieldLabel(field)) + "”";
}

// Sant när texten är en av förvalen 10, 20 eller 30 N/m.
bool isIcePreset(std::string_view text)
{
    return text == kDefaultIce || std::find(kPresetIce.begin(), kPresetIce.end(), text) != kPresetIce.end();
}

// En upplysning att lägga till.
Issue makeIssue(IssueKind kind, Field field, std::string message)
{
    Issue issue;
    issue.kind = kind;
    issue.field = field;
    issue.message = std::move(message);
    return issue;
}

}  // namespace

// Kedjan ur spannets stolpar (planen 6.4): bara hängstolpar och faser med både längd och vikt.
// Lika par ger paret, olika par ger det kortaste (störst kraft) och differ. Spänn-stolpar listas.
ChainChoice chainFromPoles(const std::vector<PoleChains>& poles)
{
    struct Pair {
        std::string pole;
        int phase = 0;
        double lengthM = 0;
        double massKg = 0;
    };
    ChainChoice out;
    std::vector<Pair> pairs;
    for (const PoleChains& pole : poles) {
        if (!pole.suspension) {
            out.tensionPoles.push_back(pole.pole);
            continue;
        }
        for (std::size_t i = 0; i < 3; ++i) {
            const auto l = tabletext::parseDecimal(pole.lengthM[i]);
            const auto m = tabletext::parseDecimal(pole.massKg[i]);
            if (l && m && *l > 0)
                pairs.push_back({pole.pole, static_cast<int>(i) + 1, *l, *m});
        }
    }
    if (pairs.empty())
        return out;
    const Pair* best = &pairs.front();
    out.minLengthM = out.maxLengthM = best->lengthM;
    for (const Pair& p : pairs) {
        if (p.lengthM != best->lengthM || p.massKg != best->massKg)
            out.differ = true;
        if (p.lengthM < best->lengthM)
            best = &p;
        out.minLengthM = std::min(out.minLengthM, p.lengthM);
        out.maxLengthM = std::max(out.maxLengthM, p.lengthM);
    }
    out.lengthM = best->lengthM;
    out.massKg = best->massKg;
    if (out.differ) {
        out.detail = "Hängkedjorna i Sammanslagningen skiljer sig:";
        for (const Pair& p : pairs)
            out.detail += " " + p.pole + " FAS" + std::to_string(p.phase) + " " + shown(p.lengthM) + " m, " +
                          shown(p.massKg) + " kg;";
        out.detail.back() = '.';
    } else {
        out.detail = "Alla hängkedjor i Sammanslagningen har längden " + shown(*out.lengthM) +
                     " m och vikten " + shown(*out.massKg) + " kg.";
    }
    return out;
}

// ByggPM är en källa för islasten bara i en automatisk beräkning med en ifylld rad i Dokumentation.
bool hasByggPmIce(Kind kind, const Linked& linked)
{
    return kind == Kind::Automatic && !tabletext::trimmed(linked.byggPmIceText).empty();
}

// Värdena som gäller för varje fält: egen text, annars källan, annars förvalet (planen 6.3), och
// upplysningarna om källorna. Missing för en källa som saknar värde, Warning för kedja och spann.
Effective effectiveInput(const StoredCalc& calc, const Linked& linked)
{
    Effective e;
    const bool automatic = calc.kind == Kind::Automatic;
    const auto set = [&](Field f, std::string text, Source source) {
        e.fields[indexOf(f)] = FieldValue{std::move(text), source};
    };
    const auto missing = [&](Field f, std::string message) {
        e.issues.push_back(makeIssue(IssueKind::Missing, f, std::move(message)));
    };
    const auto warn = [&](Field f, std::string message) {
        e.issues.push_back(makeIssue(IssueKind::Warning, f, std::move(message)));
    };
    bool chainUsed = false;

    // Kedjan: egen, annars Sammanslagningen (bara automatisk).
    for (Field f : {Field::ChainLength, Field::ChainMass}) {
        const std::string& own = textOf(calc.own, f);
        const std::optional<double>& value = f == Field::ChainLength ? linked.chain.lengthM : linked.chain.massKg;
        if (!own.empty()) {
            set(f, own, Source::Own);
        } else if (automatic && linked.chain.lengthM && linked.chain.massKg && value) {
            set(f, canonical(*value), Source::Clash);
            chainUsed = true;
        } else {
            set(f, "", Source::None);
            if (automatic)
                missing(f, "Fyll i " + quoted(f) + " här eller i Sammanslagningen.");
        }
    }

    // Isspannen: en automatisk beräkning räknar bara spannets längd och bortser från egna värden;
    // en manuell har egna.
    for (Field f : {Field::MinSpan, Field::MaxSpan}) {
        const std::string& own = textOf(calc.own, f);
        if (automatic && linked.spanM)
            set(f, canonical(*linked.spanM), Source::Span);
        else if (!automatic && !own.empty())
            set(f, own, Source::Own);
        else
            set(f, "", Source::None);
    }
    if (automatic && !linked.spanM)
        missing(Field::MinSpan, "Spannet saknar spannlängd i Stolptabell efter.");

    // Intervallet: eget i en manuell beräkning, annars förvalet (en automatisk har ett isspann).
    if (!automatic && !calc.own.stepM.empty())
        set(Field::Step, calc.own.stepM, Source::Own);
    else
        set(Field::Step, std::string(kDefaultStep), Source::Default);

    // Islasten: egen (10, 20 och 30 är förval), annars ByggPM när den är ifylld, annars 10 N/m.
    if (!calc.own.iceNPerM.empty()) {
        set(Field::Ice, calc.own.iceNPerM, isIcePreset(calc.own.iceNPerM) ? Source::Preset : Source::Own);
    } else if (hasByggPmIce(calc.kind, linked)) {
        const auto accepted = acceptField(Field::Ice, linked.byggPmIceText);
        if (accepted && !accepted->empty()) {
            set(Field::Ice, *accepted, Source::ByggPm);
        } else {
            set(Field::Ice, "", Source::ByggPm);
            missing(Field::Ice, "Lokal islast i Dokumentation är inget giltigt tal. Rätta värdet där eller välj en islast här.");
        }
    } else {
        set(Field::Ice, std::string(kDefaultIce), Source::Default);
    }

    // Antalet spann: normalspannets antal (flaggan), annars eget, annars 11.
    if (automatic && calc.spanCountFromNormalSpan) {
        if (linked.normalSpanCount) {
            set(Field::SpanCount, std::to_string(*linked.normalSpanCount), Source::NormalSpan);
        } else {
            set(Field::SpanCount, "", Source::NormalSpan);
            missing(Field::NormalSpan, linked.normalSpanIssue.empty()
                                           ? "Dokumentation visar inget normalspann för faslinan efter ombyggnad."
                                           : linked.normalSpanIssue);
        }
    } else if (!calc.own.spanCount.empty()) {
        set(Field::SpanCount, calc.own.spanCount, Source::Own);
    } else {
        set(Field::SpanCount, std::string(kDefaultSpanCount), Source::Default);
    }

    // Varningarna om källorna.
    if (chainUsed && linked.chain.differ)
        warn(Field::ChainLength, "Kedjorna i Sammanslagningen skiljer sig (" + shown(linked.chain.minLengthM) + "–" +
                                     shown(linked.chain.maxLengthM) + " m). Beräkningen använder den kortaste, " +
                                     shown(*linked.chain.lengthM) + " m och " + shown(*linked.chain.massKg) + " kg.");
    if (chainUsed)
        for (const std::string& pole : linked.chain.tensionPoles)
            warn(Field::ChainLength, pole + " är en spännstolpe i Sammanslagningen. Arket antar hängkedjor på båda sidor om isspannet.");
    if (automatic && !linked.spanInNormalSpan)
        warn(Field::NormalSpan, "Spannet ligger inte i faslinans normalspann" +
                                    (linked.normalSpanLabel.empty() ? std::string() : " (" + linked.normalSpanLabel + ")") + ".");
    return e;
}

// De sju värdena som gäller som indatatexter.
InputText textOf(const Effective& effective)
{
    InputText in;
    for (Field f : kInputFields)
        textOf(in, f) = effective.fields[indexOf(f)].text;
    return in;
}

// Valen i kolumnen Källa i ordningen i planen 6.3. Eget är alltid sist.
std::vector<std::string> sourceChoices(Field field, Kind kind, bool byggPmIce)
{
    const bool automatic = kind == Kind::Automatic;
    switch (field) {
    case Field::ChainLength:
    case Field::ChainMass:
        return automatic ? std::vector<std::string>{"Sammanslagningen", "Eget"} : std::vector<std::string>{"Eget"};
    case Field::MinSpan:
    case Field::MaxSpan:
        return automatic ? std::vector<std::string>{"Spannet"} : std::vector<std::string>{"Eget"};
    case Field::Step:
        return automatic ? std::vector<std::string>{"5 m (förval)"} : std::vector<std::string>{"5 m (förval)", "Eget"};
    case Field::Ice:
        if (byggPmIce)
            return {"ByggPM", "10 N/m (förval)", "20 N/m", "30 N/m", "Eget"};
        return {"10 N/m (förval)", "20 N/m", "30 N/m", "Eget"};
    case Field::SpanCount:
        return automatic ? std::vector<std::string>{"11 (förval)", "Normalspannet", "Eget"}
                         : std::vector<std::string>{"11 (förval)", "Eget"};
    default:
        break;
    }
    return {};
}

// Det val i sourceChoices som gäller för beräkningens egna text och flagga.
int sourceIndex(const StoredCalc& calc, Field field, bool byggPmIce)
{
    const int last = static_cast<int>(sourceChoices(field, calc.kind, byggPmIce).size()) - 1;
    if (last < 0)
        return 0;
    const std::string& own = textOf(calc.own, field);
    switch (field) {
    case Field::Ice: {
        if (own.empty())
            return 0;
        const int shift = byggPmIce ? 1 : 0;
        if (own == kDefaultIce)
            return shift;
        for (std::size_t i = 0; i < kPresetIce.size(); ++i)
            if (own == kPresetIce[i])
                return shift + 1 + static_cast<int>(i);
        return last;
    }
    case Field::SpanCount:
        if (calc.kind == Kind::Automatic && calc.spanCountFromNormalSpan)
            return 1;
        return own.empty() ? 0 : last;
    case Field::MinSpan:
    case Field::MaxSpan:
        return 0;
    case Field::ChainLength:
    case Field::ChainMass:
        if (calc.kind == Kind::Manual)
            return 0;
        return own.empty() ? 0 : last;
    case Field::Step:
        return calc.kind == Kind::Automatic || own.empty() ? 0 : last;
    default:
        return own.empty() ? 0 : last;
    }
}

// Ett val i kolumnen Källa. Eget skriver det värde som gäller som eget, 20 och 30 N/m skriver talet,
// 10 N/m skriver "10" när ByggPM finns, Normalspannet sätter flaggan och övriga val tömmer texten.
void chooseSource(StoredCalc& calc, Field field, int index, const FieldValue& current, bool byggPmIce)
{
    const std::vector<std::string> choices = sourceChoices(field, calc.kind, byggPmIce);
    if (index < 0 || index >= static_cast<int>(choices.size()))
        return;
    const std::string& choice = choices[static_cast<std::size_t>(index)];
    std::string& own = textOf(calc.own, field);
    if (field == Field::SpanCount)
        calc.spanCountFromNormalSpan = choice == "Normalspannet";
    if (choice == "Eget")
        own = current.text;
    else if (choice == "20 N/m")
        own = std::string(kPresetIce[0]);
    else if (choice == "30 N/m")
        own = std::string(kPresetIce[1]);
    else if (choice == "10 N/m (förval)")
        own = byggPmIce ? std::string(kDefaultIce) : std::string();
    else
        own.clear();
}

// Fälten i Indata för slaget: en automatisk beräkning räknar bara spannets längd och har därför
// inte isspannen och intervallet.
std::vector<Field> inputFields(Kind kind)
{
    if (kind == Kind::Manual)
        return {kInputFields.begin(), kInputFields.end()};
    return {Field::ChainLength, Field::ChainMass, Field::Ice, Field::SpanCount};
}

// Ett skrivet värde blir eget om acceptField godtar det, och Normalspannet släpps. Ett fält som
// slaget inte har (inputFields) tar inte emot något.
bool setOwn(StoredCalc& calc, Field field, std::string_view typed)
{
    const std::vector<Field> fields = inputFields(calc.kind);
    if (std::find(fields.begin(), fields.end(), field) == fields.end())
        return false;
    const auto accepted = acceptField(field, typed);
    if (!accepted)
        return false;
    textOf(calc.own, field) = *accepted;
    if (field == Field::SpanCount)
        calc.spanCountFromNormalSpan = false;
    return true;
}

// Källan som text i kolumnen Källa.
std::string sourceText(Field field, const FieldValue& value)
{
    switch (value.source) {
    case Source::Own: return "Eget";
    case Source::Span: return "Spannet";
    case Source::Clash: return "Sammanslagningen";
    case Source::NormalSpan: return "Normalspannet";
    case Source::ByggPm: return "ByggPM";
    case Source::Default:
        if (field == Field::Step)
            return "5 m (förval)";
        if (field == Field::Ice)
            return "10 N/m (förval)";
        if (field == Field::SpanCount)
            return "11 (förval)";
        return {};
    case Source::Preset:
        return value.text == kDefaultIce ? "10 N/m (förval)" : value.text + " N/m";
    case Source::None: break;
    }
    return {};
}

// Kopian enligt planen 6.7: alltid manuell, med läget, de värden som gäller som egna och den
// angivna linberäkningen. En automatisk beräkning får anteckningen "Kopia av {spannet}".
StoredCalc copyOf(const StoredCalc& calc, const Effective& effective, std::optional<std::int64_t> lineCalcId,
                  const Linked& linked)
{
    StoredCalc copy;
    copy.kind = Kind::Manual;
    copy.lineCalcId = lineCalcId;
    copy.mode = calc.mode;
    copy.own = textOf(effective);
    if (calc.kind == Kind::Automatic)
        copy.note = "Kopia av " + linked.spanLabel;
    else
        copy.note = calc.note.empty() ? std::string("(kopia)") : calc.note + " (kopia)";
    return copy;
}

}  // namespace kalkyl::localicecalc
