#pragma once
// Provet för sammanslagningens tester: spannet ur ref/Sammanslagning.xlsm (stolpe 379 och 380, med
// flyttade koordinater och stolparna ST9001 och ST9002), linornas lastfall ur facit och
// samplePlanned, provet som ett PlannedSpan med det detaljfönstret visar. Alla funktioner ligger i
// kalkyl::clashcalc, så att testerna kan anropa dem utan prefix.
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "clash_cases_facit.h"
#include "clashCalc/clash_calc.h"
#include "clashCalc/clash_input.h"

namespace kalkyl::clashcalc {

namespace detail {

// Lastfallens vindlastfaktor M (planen 3.4), lastfall 1-23.
inline constexpr double kWindFactor[kCaseCount] = {0,   0,   0.2, 0.4, 0.6, 0.8,  1,   1,   1,   1,   1,   1,
                                                   0,   0.14, 0.28, 0.42, 0.56, 0.7, 0.7, 0.7, 0.7, 0.7, 0.7};

// En rad ur facit som lastfall nr caseNo.
inline CaseLoad toCaseLoad(const clash_facit::FacitRow& r, int caseNo) {
    CaseLoad c;
    c.iceNPerM = r.ice;
    c.windNPerM = r.wind;
    c.windFactor = kWindFactor[caseNo - 1];
    c.sagM = r.sag;
    c.forceN = r.force;
    c.mall = r.mall;
    return c;
}

} // namespace detail

// Linans lastfallstabell ur ark 1-facit: Dotterel (topplinan) eller CURLEW (faslinan).
inline LineLoads dotterelLoads() {
    LineLoads l;
    l.selfWeightNPerM = clash_facit::kDotterel.weightNPerM;
    l.normalSpanM = clash_facit::kDotterelSpanM;
    l.stakingMall = clash_facit::kDotterelStakingMall;
    l.windPressureNPerM2 = 250;
    for (int i = 0; i < kCaseCount; ++i) {
        l.ei[static_cast<std::size_t>(i)] = detail::toCaseLoad(clash_facit::kDotterelEi[i], i + 1);
        l.ep[static_cast<std::size_t>(i)] = detail::toCaseLoad(clash_facit::kDotterelEp[i], i + 1);
    }
    return l;
}
inline LineLoads curlewLoads() {
    LineLoads l;
    l.selfWeightNPerM = clash_facit::kCurlew.weightNPerM;
    l.normalSpanM = clash_facit::kCurlewSpanM;
    l.stakingMall = clash_facit::kCurlewStakingMall;
    l.windPressureNPerM2 = 250;
    for (int i = 0; i < kCaseCount; ++i) {
        l.ei[static_cast<std::size_t>(i)] = detail::toCaseLoad(clash_facit::kCurlewEi[i], i + 1);
        l.ep[static_cast<std::size_t>(i)] = detail::toCaseLoad(clash_facit::kCurlewEp[i], i + 1);
    }
    return l;
}

// Provets spann (stolpe 379 och 380) med koordinaterna förskjutna (planen 12.1) och bäringarna AE27 och AE38
// som indata. Hängkedja, triplex, 420 kV, topplina Dotterel som TOPP1 och TOPP2.
inline SpanInput sampleInput(CalcMode mode) {
    SpanInput in;
    in.settings.mode = mode;
    in.settings.voltageKv = 420;
    for (PoleInput* p : {&in.pole1, &in.pole2}) {
        p->topHolderLengthM = 0.1;
        p->topHolderWeightKg = 1;
    }
    in.settings.bundle = Bundle::Triplex;
    in.settings.bundleHorizontalM = 0.39;
    in.settings.bundleVerticalM = 0.45;

    PoleInput& a = in.pole1;
    a.label = "ST9001";
    a.northM = 904.92;
    a.eastM = 1013.87;
    a.zFas2M = 152.18;
    a.bisectorGon = 101.78131454121885;
    a.breakAngleGon = -9.8;
    a.ahM = 354.24;
    a.avM = {273.29, 273.29, 273.29};
    a.topAvM = 273.29;
    a.chainLengthM = {4.195, 4.195, 4.195};
    a.chainWeightKg = {400, 400, 400};
    a.phase1 = {-13.7, -1};
    a.phase3 = {11, -1};
    a.top1 = Offset{-6.85, 5};
    a.top2 = Offset{6.85, 5};

    PoleInput& b = in.pole2;
    b.label = "ST9002";
    b.northM = 588.489;
    b.eastM = 912.581;
    b.zFas2M = 158.218;
    b.bisectorGon = 96.78131454121899;
    b.breakAngleGon = -0.2;
    b.ahM = 345.39;
    b.avM = {369.16, 369.16, 369.16};
    b.topAvM = 369.16;
    b.chainLengthM = {4.085, 4.085, 4.085};
    b.chainWeightKg = {220, 220, 220};
    b.phase1 = {-6.5, 0};
    b.phase3 = {6.5, 0};
    b.top1 = Offset{-4.4, 3.81};
    b.top2 = Offset{4.4, 3.81};

    in.phase = curlewLoads();
    in.top1 = dotterelLoads();
    in.top2 = dotterelLoads();
    return in;
}

// Provet som ett färdigt spann i listan: indatat ur sampleInput och det fönstret visar (linorna
// CURLEW och Dotterel med σ₀ 50 och 90 MPa och linhöjd 25, stolptyperna SV2J och B1, ingen Z mark).
// Signaturen är indatats.
inline PlannedSpan samplePlanned(CalcMode mode) {
    PlannedSpan span;
    span.row1 = 0;
    span.row2 = 1;
    span.rowId1 = 1;
    span.rowId2 = 2;
    span.label = "ST9001\xE2\x80\x93ST9002";
    span.state = SpanState::Ready;
    span.input = sampleInput(mode);
    span.signature = signatureOf(*span.input);

    SpanInfo info;
    info.phase = LineInfo{"CURLEW", clash_facit::kCurlewTensionMpa, ShownValue{"25.0", ValueSource::Linked}};
    info.top1 = LineInfo{"Dotterel", clash_facit::kDotterelTensionMpa, ShownValue{"25.0", ValueSource::Linked}};
    info.top2 = info.top1;
    info.poles[0] = PoleInfo{"SV2J", std::nullopt};
    info.poles[1] = PoleInfo{"B1", std::nullopt};
    span.info = std::move(info);
    return span;
}

} // namespace kalkyl::clashcalc
