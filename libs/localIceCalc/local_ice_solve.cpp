// Beräkningen: läget Excel (porten av variationskurvor i Linber_Lokalislast_20151109.bas) och läget Ny
// (jämvikten löst exakt, planen 5.5). Båda utgår från lastfall 11 i Ep med linans egentyngd (I2).
#include "localIceCalc/local_ice_detail.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace kalkyl::localicecalc {

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

// Texterna per rad (planen 7.7).
constexpr std::string_view kTextExcelGap = "Felaktigt värde: arket når inte 0,0005 m.";
constexpr std::string_view kTextExcelStuck = "Arket fastnar här och räknar utan slut.";
constexpr std::string_view kTextExcelZero = "Kedjan står rakt ut, och arket delar med noll.";
constexpr std::string_view kTextNoSolution = "Ingen lösning: kedjorna når inte jämvikt.";

// Lägger en upplysning på rad row.
void addRowIssue(std::vector<Issue>& issues, IssueKind kind, int row, std::string_view message)
{
    Issue issue;
    issue.kind = kind;
    issue.row = row;
    issue.message = std::string(message);
    issues.push_back(std::move(issue));
}

// En rad i läget Excel: samma uttryck i samma ordning som variationskurvor. VBA:s ^ är std::pow och
// Int är golv. Slingan har ett tak på varven genom gwd (I4). Svarar false när raden får Error.
bool excelRow(const LineBasis& basis, const LocalIceInput& in, double yMaxN, double isspann, int rowIndex,
              Row& row, std::vector<Issue>& issues)
{
    const double qe = basis.weightNPerM;
    const double an = basis.normalSpanM;
    const double ep = basis.ePermanentMpa;
    const double linarea = basis.areaMm2;
    const double grav = basis.gravity;
    const double h0 = basis.case11ForceN;   // linkraft(2, 4), I2
    const double ql = in.iceNPerM;
    const double lkedja = in.chainLengthM;
    const double mkedja = in.chainMassKg;
    const double avbrott = kExcelTolerance;

    const double vertFree = an * qe + mkedja / 2 * grav;
    const double vertIce = an / 2 * qe + isspann / 2 * (qe + ql) + mkedja * grav / 2;
    const double a2 = an / ep / linarea;
    const double a1 = std::pow(qe, 2) * std::pow(an, 3) / 24 / std::pow(h0, 2) - a2 * h0;
    const double a3 = std::pow(qe, 2) * std::pow(an, 3) / 24;
    const double b2 = isspann / ep / linarea;
    const double b1 = std::pow(qe, 2) * std::pow(isspann, 3) / 24 / std::pow(h0, 2) - b2 * h0;
    const double b3 = std::pow(qe + ql, 2) * std::pow(isspann, 3) / 24;
    const double lastStep = std::floor((static_cast<double>(in.spanCount) - 1) / 2);

    double yMin = h0;
    double yMax = yMaxN;
    double ymedel = 0;
    double u0 = 0;
    double firstU = 0;
    double deltay0 = 0;
    int passes = 0;
    for (;;) {
        // Ett varv genom gwd. I4: arket räknar utan slut, här stoppar taket raden.
        if (++passes > kExcelPassLimit) {
            addRowIssue(issues, IssueKind::Error, rowIndex, kTextExcelStuck);
            return false;
        }
        ymedel = (yMin + yMax) / 2;
        double x0 = b1 + b2 * ymedel - b3 / std::pow(ymedel, 2);
        u0 = -x0 / 2;
        firstU = u0;
        if (std::fabs(u0) > lkedja && u0 > 0) {   // rad 158, GoTo gwd förbi Loop While
            yMin = ymedel;
            continue;
        }
        if (std::fabs(u0) > lkedja && u0 < 0) {   // rad 159
            yMax = ymedel;
            continue;
        }
        double root = std::pow(lkedja, 2) - std::pow(u0, 2);
        if (!(root > 0)) {   // abs(u0) = l_k: arket delar med noll
            addRowIssue(issues, IssueKind::Error, rowIndex, kTextExcelZero);
            return false;
        }
        deltay0 = vertIce * u0 / std::sqrt(root);
        double deltaTemp = deltay0;
        double ymedelTemp = ymedel;
        bool restart = false;
        // I8: Int((N - 1) / 2) isfria spann, så jämnt N tappar ett spann
        for (int i = 1; i <= static_cast<int>(lastStep); ++i) {
            ymedelTemp = ymedelTemp - deltaTemp;
            x0 = a1 + a2 * ymedelTemp - a3 / std::pow(ymedelTemp, 2);
            u0 = u0 - x0;
            if (i == static_cast<int>(lastStep))
                break;
            if (std::fabs(u0) > lkedja && u0 > 0) {   // rad 172
                yMin = ymedel;
                restart = true;
                break;
            }
            if (std::fabs(u0) > lkedja && u0 < 0) {   // rad 173
                yMax = ymedel;
                restart = true;
                break;
            }
            root = std::pow(lkedja, 2) - std::pow(u0, 2);
            if (!(root > 0)) {
                addRowIssue(issues, IssueKind::Error, rowIndex, kTextExcelZero);
                return false;
            }
            deltaTemp = vertFree * u0 / std::sqrt(root);
        }
        if (restart)
            continue;
        if (u0 > avbrott)
            yMin = ymedel;
        if (u0 < -avbrott)
            yMax = ymedel;
        // I5: arket stannar också när Int(YMin) = Int(YMax)
        if (!(std::fabs(u0) > avbrott && std::floor(yMin) != std::floor(yMax)))
            break;
    }

    row.spanM = isspann;
    row.computed = true;
    row.forceN = deltay0;
    row.forceLeftN = deltay0;
    row.forceRightN = deltay0;
    row.tensionN = ymedel;
    row.swingLeftM = firstU;
    row.swingRightM = firstU;
    row.sagM = (qe + ql) * std::pow(isspann, 2) / 8 / ymedel;
    row.mall = std::pow(2000 / isspann, 2) * (qe + ql) * std::pow(isspann, 2) / 8 / ymedel;
    row.excelEndGapM = u0;
    if (std::fabs(u0) > avbrott)   // I12: arkets ruta "felaktig värde" blir en anmärkning
        addRowIssue(issues, IssueKind::Warning, rowIndex, kTextExcelGap);
    return true;
}

// Modellen i läget Ny (planen 5.5): talen som sidorna och isspannet delar.
struct NewModel {
    double qe = 0;       // linans egentyngd
    double q1 = 0;       // egentyngd plus lokal islast
    double lk = 0;       // kedjans längd
    double v1 = 0;       // lodlast vid kedjan intill isspannet
    double v2 = 0;       // lodlast vid de övriga kedjorna
    double h0 = 0;       // utgångsläget, lastfall 11
    double ea = 0;       // Ep gånger area
    double an = 0;       // de isfria spannens längd
    double isspann = 0;  // isspannets längd
};

// Längdändringen för ett spann s från utgångsläget till (H, q).
double slackOf(const NewModel& m, double s, double q, double h)
{
    return detail::slackChange(s, m.qe, q, m.h0, h, m.ea);
}

// Utslaget vid spännstolpen när kedjan intill isspannet har utslaget u1 och isspannets kraft är H.
// Går utåt över n isfria spann. Ett för litet H eller ett utslag på kedjans längd ger oändligt.
double endGap(const NewModel& m, double h, int n, double u1)
{
    double u = u1;
    double ht = h - m.v1 * u1 / std::sqrt(m.lk * m.lk - u1 * u1);
    for (int i = 1; i <= n; ++i) {
        if (!(ht > 0))
            return kInf;
        u -= slackOf(m, m.an, m.qe, ht);
        if (i == n)
            return u;
        if (std::fabs(u) >= m.lk)
            return std::copysign(kInf, u);
        ht -= m.v2 * u / std::sqrt(m.lk * m.lk - u * u);
    }
    return u;
}

// Utslaget u1 på kedjan intill isspannet så att sidan med n isfria spann hamnar i jämvikt.
// endGap växer med u1, så en bisection i (-l_k, l_k) räcker. n = 0 ger u1 = 0.
double sideSwing(const NewModel& m, double h, int n)
{
    if (n <= 0)
        return 0;
    double lo = -m.lk;
    double hi = m.lk;
    for (int k = 0; k < 200 && hi - lo >= 1e-13 * m.lk; ++k) {
        const double mid = (lo + hi) / 2;
        if (endGap(m, h, n, mid) < 0)
            lo = mid;
        else
            hi = mid;
    }
    return (lo + hi) / 2;
}

// Kraften på kedjan vid utslaget u.
double chainForce(const NewModel& m, double u)
{
    return m.v1 * u / std::sqrt(m.lk * m.lk - u * u);
}

// Jämviktsvillkoret för isspannet: de två sidornas utslag plus isspannets längdändring.
double balance(const NewModel& m, double h, int nLeft, int nRight)
{
    return sideSwing(m, h, nLeft) + sideSwing(m, h, nRight) + slackOf(m, m.isspann, m.q1, h);
}

// En rad i läget Ny: H för isspannet löses med bisection mellan H0 och H med fasta ändar (I3, I5).
// I8: sidorna räknas var för sig. Svarar false när raden saknar lösning.
bool newRow(const LineBasis& basis, const LocalIceInput& in, double isspann, int rowIndex, Row& row,
            std::vector<Issue>& issues)
{
    NewModel m;
    m.qe = basis.weightNPerM;
    m.q1 = basis.weightNPerM + in.iceNPerM;
    m.lk = in.chainLengthM;
    m.v1 = basis.normalSpanM / 2 * m.qe + isspann / 2 * m.q1 + in.chainMassKg * basis.gravity / 2;
    m.v2 = basis.normalSpanM * m.qe + in.chainMassKg * basis.gravity / 2;
    m.h0 = basis.case11ForceN;
    m.ea = basis.ePermanentMpa * basis.areaMm2;
    m.an = basis.normalSpanM;
    m.isspann = isspann;

    const int nLeft = static_cast<int>(std::floor((static_cast<double>(in.spanCount) - 1) / 2));
    const int nRight = in.spanCount - 1 - nLeft;
    const double hFix = detail::fixedEndTensionN(isspann, m.qe, m.q1, m.h0, m.ea);

    double h = m.h0;
    if (in.iceNPerM == 0) {
        h = m.h0;   // ingen islast: ingen skillnadskraft
    } else if (nLeft == 0 && nRight == 0) {
        h = hFix;   // I9: bara isspannet, fasta ändar och F = 0
    } else {
        double lo = m.h0;
        double hi = hFix;
        if (!(balance(m, lo, nLeft, nRight) < 0) || !(balance(m, hi, nLeft, nRight) > 0)) {
            addRowIssue(issues, IssueKind::Error, rowIndex, kTextNoSolution);
            return false;
        }
        for (int k = 0; k < 200 && hi - lo >= 1e-12 * hi; ++k) {
            const double mid = (lo + hi) / 2;
            if (balance(m, mid, nLeft, nRight) < 0)
                lo = mid;
            else
                hi = mid;
        }
        h = (lo + hi) / 2;
    }

    double uLeft = 0;
    double uRight = 0;
    if (in.iceNPerM != 0) {
        uLeft = sideSwing(m, h, nLeft);
        uRight = sideSwing(m, h, nRight);
    }
    if (!std::isfinite(h) || !(h > 0) || !std::isfinite(uLeft) || !std::isfinite(uRight)) {
        addRowIssue(issues, IssueKind::Error, rowIndex, kTextNoSolution);
        return false;
    }
    row.spanM = isspann;
    row.computed = true;
    row.forceLeftN = nLeft > 0 ? chainForce(m, uLeft) : 0;
    row.forceRightN = nRight > 0 ? chainForce(m, uRight) : 0;
    row.forceN = std::max(row.forceLeftN, row.forceRightN);
    row.tensionN = h;
    row.swingLeftM = uLeft;
    row.swingRightM = uRight;
    row.sagM = m.q1 * isspann * isspann / 8 / h;   // I6: oavrundat
    row.mall = (2000 / isspann) * (2000 / isspann) * m.q1 * isspann * isspann / 8 / h;
    row.excelEndGapM = 0;
    return true;
}

}  // namespace

// Båda lägena utgår från lastfall 11 med lasten qe. Lastfall 11 utan namn eller utan linkraft ger
// Error. Excel räknar YMax (rad 151-153) en gång, Ny räknar H med fasta ändar per rad.
Calculation calculateLocalIce(const LineBasis& basis, const LocalIceInput& in, CalcMode mode)
{
    Calculation calc;
    if (basis.case11Name.empty() || !(basis.case11ForceN > 0)) {
        Issue issue;
        issue.kind = IssueKind::Error;
        issue.field = Field::Line;
        issue.message = "Lastfall 11 används inte i linberäkningen. Arket räknar från linkraften där.";
        calc.issues.push_back(std::move(issue));
        return calc;
    }
    Result result;
    result.mode = mode;
    result.h0N = basis.case11ForceN;   // I2: utgångsläget i båda lägena
    if (mode == CalcMode::Excel) {
        result.upperN = detail::stateTensionN(basis, 0, basis.weightNPerM + in.iceNPerM, CalcMode::Excel);
        if (!std::isfinite(result.upperN)) {
            Issue issue;
            issue.kind = IssueKind::Error;
            issue.field = Field::Line;
            issue.message = "Tillståndsekvationen saknar lösning för linan med is.";
            calc.issues.push_back(std::move(issue));
            return calc;
        }
    }
    const std::vector<double> spans = spanLengths(in, mode);
    for (std::size_t i = 0; i < spans.size(); ++i) {
        Row row;
        row.spanM = spans[i];
        const int index = static_cast<int>(i);
        const bool ok = mode == CalcMode::Excel
                            ? excelRow(basis, in, result.upperN, spans[i], index, row, calc.issues)
                            : newRow(basis, in, spans[i], index, row, calc.issues);
        if (!ok) {
            row = Row{};
            row.spanM = spans[i];
        }
        result.rows.push_back(row);
    }
    calc.result = std::move(result);
    return calc;
}

namespace detail {

// VBA:s tilldelning till Integer: halvvägs till jämnt, och tomt svar utanför -32768..32767.
std::optional<int> vbaInteger(double value)
{
    if (!std::isfinite(value))
        return std::nullopt;
    const double rounded = std::nearbyint(value);
    if (rounded < -32768 || rounded > 32767)
        return std::nullopt;
    return static_cast<int>(rounded);
}

// x0 = qe^2 s^3 / (24 H0^2) - q^2 s^3 / (24 H^2) + s (H - H0) / EA, parabeln med elastisk töjning.
double slackChange(double spanM, double q0NPerM, double qNPerM, double h0N, double hN, double eaN)
{
    const double s3 = spanM * spanM * spanM;
    return q0NPerM * q0NPerM * s3 / (24 * h0N * h0N) - qNPerM * qNPerM * s3 / (24 * hN * hN) +
           spanM * (hN - h0N) / eaN;
}

// Linkraften i Ep vid tempC med lasten q: K1, c och D som rad 151-153, roten som TREDJEGRAD med
// referensen (sigma_p0, T_tr). Excel räknar med arkets pi (I13), Ny med exakt pi.
double stateTensionN(const LineBasis& basis, double tempC, double qNPerM, CalcMode mode)
{
    const double qe = basis.weightNPerM;
    const double sigma = basis.epRefStressMpa;
    const double k1 = std::pow(qe, 2) * std::pow(basis.normalSpanM, 2) / std::pow(basis.areaMm2, 2) / 24;
    const double c = k1 / std::pow(sigma, 2) * basis.ePermanentMpa - sigma +
                     basis.alphaPerC * (tempC - basis.epRefTempC) * basis.ePermanentMpa;
    const double d = k1 * basis.ePermanentMpa * std::pow(qNPerM / qe, 2);
    const double pi = mode == CalcMode::Excel ? basis.pi : std::numbers::pi;
    return linecalc::solveStateCubic(c, d, pi, sigma, mode) * basis.areaMm2;
}

// H där isspannets längdändring är 0. Bisection från [H0, 2 H0], där den övre gränsen dubblas tills
// längdändringen är positiv. Utan tillägg i lasten är svaret H0.
double fixedEndTensionN(double spanM, double q0NPerM, double q1NPerM, double h0N, double eaN)
{
    if (!(slackChange(spanM, q0NPerM, q1NPerM, h0N, h0N, eaN) < 0))
        return h0N;
    double lo = h0N;
    double hi = 2 * h0N;
    for (int k = 0; k < 100 && slackChange(spanM, q0NPerM, q1NPerM, h0N, hi, eaN) <= 0; ++k) {
        lo = hi;
        hi *= 2;
    }
    for (int k = 0; k < 200 && hi - lo > 1e-14 * hi; ++k) {
        const double mid = (lo + hi) / 2;
        if (slackChange(spanM, q0NPerM, q1NPerM, h0N, mid, eaN) < 0)
            lo = mid;
        else
            hi = mid;
    }
    return (lo + hi) / 2;
}

}  // namespace detail
}  // namespace kalkyl::localicecalc
