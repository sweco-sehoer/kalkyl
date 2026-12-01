#include "lineCalc/staged_calc.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include "lineCalc/calc_detail.h"

namespace kalkyl::linecalc {

namespace {

using detail::joinIds;
using detail::makeIssue;
using detail::ModeRules;
using detail::num;

// Rotstatus från Eiv.
enum class EivStatus { Ok, NoConvergence, BadModulus, NoRoot };

// Resultatet av Eiv: spänningen och E-modulen E4, eller varför det misslyckades.
struct EivOutcome {
    EivStatus status = EivStatus::Ok;
    double stressMpa = 0;
    double modulusMpa = 0;
    double failStressMpa = 0;   // spänningen när E4 blev 0 eller negativ
};

// Stadiets referens: spänning och temperatur vid referenstillståndet och stadiets E-modul.
struct StageRef {
    double sigma = 0;
    double tempC = 0;
    double modulus = 0;
};

// Motorn: Ei-stadiet, transponeringen och Ep-stadiet för en lina (planen 3.3-3.6 i Linberäkningen).
// Lasterna i ei och ep räknas som en enda följd, där plats i ep börjar efter sista platsen i ei,
// så att ett lastfalls nummer (plats + 1 i den följden) är detsamma som arkets lastfall-ID.
class Engine {
public:
    Engine(const StagedInput& in, std::vector<LineIssue>& issues)
        : in_(in), issues_(issues), rules_(detail::rulesFor(in.mode))
    {
        const conductor::Conductor& c = in.conductor;
        area_ = c.areaMm2;
        ei_ = c.eInitialMpa;
        ep_ = c.ePermanentMpa;
        sigmap_ = c.eInitialLimitMpa;
        eivK_ = c.eivConstant;
        alpha_ = c.alphaE6PerC * std::pow(10.0, -6);
        tp_ = c.creepTempC;
        qe_ = c.weightNPerM;
        fu_ = c.breakingLoadKn ? *c.breakingLoadKn * 1000 : 0.0;
        an_ = in.normalSpanM;
        sigma0_ = in.tensionMpa;
        t0_ = in.refTempC;
        pi_ = rules_.sheetPi ? in.pi : std::numbers::pi;   // D10
        nEi_ = in.ei.size();
        n_ = nEi_ + in.ep.size();
    }

    // Hela räkningen. Svarar false när ett fel hindrar resultatet (felet ligger i issues).
    bool run(StagedResult& out);

private:
    const StagedInput& in_;
    std::vector<LineIssue>& issues_;
    ModeRules rules_;
    std::vector<LoadCaseResult> res_;

    double area_ = 0, ei_ = 0, ep_ = 0, sigmap_ = 0, eivK_ = 0, alpha_ = 0, tp_ = 0;
    double qe_ = 0, fu_ = 0, an_ = 0, sigma0_ = 0, t0_ = 0, pi_ = 0;
    double k1_ = 0;
    std::size_t nEi_ = 0, n_ = 0;

    std::vector<double> temp_;                   // G
    std::vector<double> ice_;                    // U
    std::vector<double> wind_;                   // V
    std::vector<double> resultant_;              // Q
    std::vector<std::optional<double>> eivModulus_;  // E4 när Eiv räknades
    int lastEivCase_ = 0;           // sista Ei-lastfallet med Eiv (D1)
    double lastEivModulus_ = 0;     // E4 från det lastfallet
    std::vector<int> epEivCases_;   // Ep-lastfall där Eiv räknades (D5)
    double unloadedStress_ = 0;
    int transpositionEivCase_ = 0;
    double transpositionModulus_ = 0;
    double transpositionStress_ = 0;
    double epReferenceStress_ = 0;
    double epReferenceTemp_ = 0;

    double solveRoot(double c, double d, double sigmaRef) const;
    double stateC(const StageRef& ref, double tempC, double modulus) const;
    EivOutcome runEiv(double stress, const StageRef& ref, double tempC, double resultant) const;
    bool fail(int caseId, const std::string& message);
    bool failEiv(int caseId, const EivOutcome& outcome);
    bool solveStage(std::size_t first, std::size_t last, const StageRef& ref, bool eivEnabled);
    bool transpose(StageRef& epRef);
    void fillResult(std::size_t index, double stress, double modulus);
    void finish(StagedResult& out);
    bool isEi(std::size_t index) const { return index < nEi_; }
};

// Lägger till ett fel i ett lastfall (eller hela beräkningen) och svarar false.
bool Engine::fail(int caseId, const std::string& message)
{
    issues_.push_back(makeIssue(LineIssueKind::Error, caseId, LineField::Result, message));
    return false;
}

// Översätter ett misslyckat Eiv till felet i Linberäkningens plan 5.5.
bool Engine::failEiv(int caseId, const EivOutcome& outcome)
{
    switch (outcome.status) {
    case EivStatus::NoConvergence:
        return fail(caseId, "Eiv konvergerar inte.");
    case EivStatus::BadModulus:
        return fail(caseId, "Eiv blir 0 eller negativ vid σ = " + num(outcome.failStressMpa) + " MPa.");
    default:
        return fail(caseId, "Tillståndsekvationen saknar lösning.");
    }
}

// Roten till tillståndsekvationen i stadiet med referensen ref.
double Engine::solveRoot(double c, double d, double sigmaRef) const
{
    return solveStateCubic(c, d, pi_, sigmaRef, in_.mode);
}

// Koefficienten c i tillståndsekvationen för temperaturen tempC och E-modulen modulus.
double Engine::stateC(const StageRef& ref, double tempC, double modulus) const
{
    return k1_ / (ref.sigma * ref.sigma) * modulus - ref.sigma + alpha_ * (tempC - ref.tempC) * modulus;
}

// Eiv med starten stress. Högst 100 varv. tempC och resultant är temperaturen och lasten
// som varje varv räknas med (D4 för andra värden).
EivOutcome Engine::runEiv(double stress, const StageRef& ref, double tempC, double resultant) const
{
    EivOutcome out;
    double x = stress;
    double e3 = ei_;
    double e4 = ei_;
    const double ratio = resultant / qe_;
    for (int n = 0;; ++n) {
        e4 = ei_ - eivK_ * (x - sigmap_);
        if (!(e4 > 0)) {
            out.status = EivStatus::BadModulus;
            out.failStressMpa = x;
            return out;
        }
        if (std::fabs(e4 - e3) < 10)
            break;
        if (n >= 100) {
            out.status = EivStatus::NoConvergence;
            return out;
        }
        e3 = e4;
        x = solveRoot(stateC(ref, tempC, e4), k1_ * e4 * (ratio * ratio), ref.sigma);
        if (!std::isfinite(x)) {
            out.status = EivStatus::NoRoot;
            return out;
        }
    }
    x = solveRoot(stateC(ref, tempC, e4), k1_ * e4 * (ratio * ratio), ref.sigma);
    if (!std::isfinite(x)) {
        out.status = EivStatus::NoRoot;
        return out;
    }
    out.stressMpa = x;
    out.modulusMpa = e4;
    return out;
}

// Räknar lasterna first till last (platser i den gemensamma följden) i ett stadium: resulterande
// last, rot och Eiv när spänningen går över σp och eivEnabled är sant. Stannar vid första felet.
bool Engine::solveStage(std::size_t first, std::size_t last, const StageRef& ref, bool eivEnabled)
{
    for (std::size_t i = first; i < last; ++i) {
        const int id = static_cast<int>(i) + 1;
        const double v = wind_[i];
        const double q = std::sqrt(v * v + (qe_ + ice_[i]) * (qe_ + ice_[i]));
        resultant_[i] = q;
        const double ratio = q / qe_;
        double e = ref.modulus;
        double x = solveRoot(stateC(ref, temp_[i], e), k1_ * e * (ratio * ratio), ref.sigma);
        if (!std::isfinite(x) || !(x > 0))
            return fail(id, "Tillståndsekvationen saknar lösning.");
        if (eivEnabled && x > sigmap_) {
            const EivOutcome eiv = runEiv(x, ref, temp_[i], q);
            if (eiv.status != EivStatus::Ok)
                return failEiv(id, eiv);
            x = eiv.stressMpa;
            e = eiv.modulusMpa;
            eivModulus_[i] = e;
            if (isEi(i)) {
                lastEivCase_ = id;
                lastEivModulus_ = e;
            } else {
                epEivCases_.push_back(id);
            }
            if (!std::isfinite(x) || !(x > 0))
                return fail(id, "Tillståndsekvationen saknar lösning.");
        }
        fillResult(i, x, e);
    }
    return true;
}

// Transponeringen till Ep-stadiet. E4 väljs enligt D1 och x0 > σp enligt D4.
// Sparar mellanvärdena och svarar med Ep-stadiets referens i epRef.
bool Engine::transpose(StageRef& epRef)
{
    const std::size_t ti = in_.transpositionIndex;
    const int tr = static_cast<int>(ti) + 1;
    const double tTr = temp_[ti];
    const double qTr = resultant_[ti];
    const StageRef ref0{sigma0_, t0_, ei_};

    double x0 = solveRoot(stateC(ref0, tTr, ei_), k1_ * ei_, sigma0_);
    if (!std::isfinite(x0) || !(x0 > 0))
        return fail(tr, "Tillståndsekvationen saknar lösning.");

    double e4 = ei_;
    int eivCase = 0;
    if (rules_.lastEivModulus) {
        // D1: Excel tar E4 från det sista Ei-lastfallet med Eiv
        if (lastEivCase_ != 0) {
            e4 = lastEivModulus_;
            eivCase = lastEivCase_;
        }
    } else if (eivModulus_[ti]) {
        e4 = *eivModulus_[ti];
        eivCase = tr;
    }

    if (x0 > sigmap_) {
        EivOutcome eiv;
        if (rules_.emptyTranspositionEiv) {
            // D4: Excel räknar Eiv med temperatur 0 och last 0
            eiv = runEiv(x0, ref0, 0.0, 0.0);
            issues_.push_back(makeIssue(
                LineIssueKind::Warning, tr, LineField::Result,
                "Spänningen utan tilläggslast vid transponeringstemperaturen blir " + num(x0) +
                    " MPa, över σp. Excel räknar då Eiv med tomma värden (temperatur 0 och last 0), "
                    "och resultatet beror på avrundningen."));
        } else {
            eiv = runEiv(x0, ref0, tTr, qe_);
            issues_.push_back(makeIssue(
                LineIssueKind::Warning, tr, LineField::Result,
                "Spänningen utan tilläggslast vid transponeringstemperaturen blir " + num(x0) +
                    " MPa, över σp. Eiv räknas för det tillståndet."));
        }
        if (eiv.status != EivStatus::Ok)
            return failEiv(tr, eiv);
        x0 = eiv.stressMpa;
        e4 = eiv.modulusMpa;
        eivCase = 0;
        if (!std::isfinite(x0) || !(x0 > 0))
            return fail(tr, "Tillståndsekvationen saknar lösning.");
    } else if (rules_.lastEivModulus && eivCase != 0 && eivCase != tr) {
        issues_.push_back(makeIssue(
            LineIssueKind::Warning, tr, LineField::Result,
            "Transponeringen använder Eiv från lastfall " + std::to_string(eivCase) +
                ", som Excel, inte från lastfall " + std::to_string(tr) + "."));
    }

    const double relLength = k1_ / x0 / x0 - x0 / e4;
    const double y = solveRoot(relLength * e4 * area_ / qTr / an_, e4 * area_ / 24 / qTr / an_, sigma0_);
    if (!std::isfinite(y) || !(y > 0))
        return fail(tr, "Tillståndsekvationen saknar lösning.");
    const double k2 = (ep_ - e4) * qTr * an_ / ep_ / e4 / area_;
    const double sigmaP0 =
        solveRoot(ep_ * (relLength + alpha_ * tp_ + k2 * y), k1_ * ep_, sigma0_);
    if (!std::isfinite(sigmaP0) || !(sigmaP0 > 0))
        return fail(tr, "Tillståndsekvationen saknar lösning.");

    unloadedStress_ = x0;
    transpositionEivCase_ = eivCase;
    transpositionModulus_ = e4;
    transpositionStress_ = y * qTr * an_ / area_;
    epReferenceStress_ = sigmaP0;
    epReferenceTemp_ = tTr;
    epRef = StageRef{sigmaP0, tTr, ep_};
    return true;
}

// Resultatkolumnerna för en last ur spänningen och E-modulen.
void Engine::fillResult(std::size_t index, double stress, double modulus)
{
    LoadCaseResult& r = res_[index];
    r.resultantNPerM = resultant_[index];
    r.modulusMpa = modulus;
    r.sagM = (qe_ + ice_[index]) * an_ * an_ / (8 * stress * area_);
    r.stressMpa = stress;
    r.forceN = stress * area_;
    r.mall = (2000 / an_) * (2000 / an_) * r.sagM;
    if (fu_ != 0) {
        const double percent = r.forceN / fu_ * 100;
        r.utilizationPercent = percent;
        r.overUtilization = percent > in_.maxUtilizationPercent;
    }
    r.inclinedSagM = resultant_[index] * an_ * an_ / (8 * stress * area_);
    r.swingAngleDeg = std::atan(wind_[index] / (ice_[index] + qe_)) * (180 / pi_);
    r.inclinedMall = (2000 / an_) * (2000 / an_) * r.inclinedSagM;
}

// Sista delen: svaret delat i Ei och Ep, och varningarna om Eiv i Ep och utnyttjandegraden.
void Engine::finish(StagedResult& out)
{
    out = StagedResult{};
    for (std::size_t i = 0; i < n_; ++i) {
        LoadCaseResult r = res_[i];
        r.id = static_cast<int>(isEi(i) ? i : i - nEi_) + 1;
        r.stage = isEi(i) ? LineStage::Ei : LineStage::Ep;
        (isEi(i) ? out.ei : out.ep).push_back(r);
    }
    out.k1 = k1_;
    out.unloadedTranspositionStressMpa = unloadedStress_;
    out.transpositionEivIndex = transpositionEivCase_ - 1;
    out.transpositionModulusMpa = transpositionModulus_;
    out.transpositionStressMpa = transpositionStress_;
    out.epReferenceStressMpa = epReferenceStress_;
    out.epReferenceTempC = epReferenceTemp_;

    if (!epEivCases_.empty())
        issues_.push_back(makeIssue(LineIssueKind::Warning, 0, LineField::Result,
                                    "Ep = Ei, och Excel räknar då Eiv också i Ep-stadiet (lastfall " +
                                        joinIds(epEivCases_) + ")."));
    std::vector<int> over;
    for (std::size_t i = 0; i < n_; ++i)
        if (res_[i].overUtilization)
            over.push_back(static_cast<int>(i) + 1);
    if (!over.empty())
        issues_.push_back(makeIssue(LineIssueKind::Warning, 0, LineField::Result,
                                    "Utnyttjandegraden är över " + num(in_.maxUtilizationPercent) +
                                        " % i lastfall " + joinIds(over) + "."));
}

// Hela räkningen: Ei-stadiet med Eiv, transponeringen och Ep-stadiet.
bool Engine::run(StagedResult& out)
{
    res_.assign(n_, LoadCaseResult{});
    temp_.assign(n_, 0.0);
    ice_.assign(n_, 0.0);
    wind_.assign(n_, 0.0);
    resultant_.assign(n_, 0.0);
    eivModulus_.assign(n_, std::nullopt);
    for (std::size_t i = 0; i < n_; ++i) {
        const StageLoad& l = i < nEi_ ? in_.ei[i] : in_.ep[i - nEi_];
        temp_[i] = l.tempC;
        ice_[i] = l.iceNPerM;
        wind_[i] = l.windNPerM;
        res_[i].tempC = l.tempC;
        res_[i].iceNPerM = l.iceNPerM;
        res_[i].windNPerM = l.windNPerM;
    }
    k1_ = qe_ * qe_ * (an_ * an_) / (area_ * area_) / 24;

    if (!solveStage(0, nEi_, StageRef{sigma0_, t0_, ei_}, true))
        return false;
    StageRef epRef;
    if (!transpose(epRef))
        return false;
    // D5: Excel räknar Eiv också i Ep-stadiet när Ep = Ei
    const bool epEiv = rules_.eivWhenEpEqualsEi && ep_ == ei_;
    if (!solveStage(nEi_, n_, epRef, epEiv))
        return false;
    finish(out);
    return true;
}

// Kontrollerar det motorn delar med och multiplicerar med, så att den aldrig räknar på
// värden som ger NaN eller delning med noll. Svarar true när indata duger.
bool checkStagedInput(const StagedInput& in, std::vector<LineIssue>& issues)
{
    const conductor::Conductor& c = in.conductor;
    const auto bad = [&](const std::string& text) {
        issues.push_back(makeIssue(LineIssueKind::Error, 0, LineField::Result, text));
    };
    const auto positive = [](double v) { return std::isfinite(v) && v > 0; };
    if (in.ei.empty() || in.ep.empty())
        bad("Lastlistorna är tomma.");
    else if (in.transpositionIndex >= in.ei.size())
        bad("Lastfallet för transponering finns inte.");
    if (!positive(in.normalSpanM) || !positive(in.tensionMpa) || !std::isfinite(in.refTempC))
        bad("Normalspann, uppspänning eller referenstemperatur är ogiltig.");
    if (!positive(c.areaMm2) || !positive(c.weightNPerM) || !positive(c.eInitialMpa) ||
        !positive(c.ePermanentMpa) || !positive(c.eInitialLimitMpa) || !std::isfinite(c.eivConstant) ||
        !std::isfinite(c.alphaE6PerC) || !std::isfinite(c.creepTempC))
        bad("Lindata är ogiltigt.");
    if (in.mode == CalcMode::Excel && !positive(in.pi))
        bad("π måste vara större än 0.");
    const auto finiteLoads = [](const std::vector<StageLoad>& v) {
        return std::all_of(v.begin(), v.end(), [](const StageLoad& l) {
            return std::isfinite(l.tempC) && std::isfinite(l.iceNPerM) && std::isfinite(l.windNPerM);
        });
    };
    if (!finiteLoads(in.ei) || !finiteLoads(in.ep))
        bad("En last är ogiltig.");
    return std::none_of(issues.begin(), issues.end(), detail::blocks);
}

} // namespace

// Motorn för en lina: kontrollerar indata, räknar och samlar upplysningarna.
StagedCalculation calculateStaged(const StagedInput& input)
{
    StagedCalculation calc;
    if (!checkStagedInput(input, calc.issues))
        return calc;
    StagedResult result;
    Engine engine(input, calc.issues);
    if (engine.run(result))
        calc.result = std::move(result);
    return calc;
}

} // namespace kalkyl::linecalc
