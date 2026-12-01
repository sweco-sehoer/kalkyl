#include <algorithm>
#include <cmath>
#include <queue>
#include <vector>

#include "clashCalc/clash_parts.h"

namespace kalkyl::clashcalc {

namespace {

using V3 = std::array<double, 3>;

// Taket på antalet rutor per bågpar. Nås det ger arcDistance inget svar i stället för en hängning.
constexpr std::size_t kMaxBoxes = 100000;

V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
double norm(const V3& a) { return std::sqrt(dot(a, a)); }
double clamp01(double x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

// Punkten på bågen vid parametern u: start + u·chord + u·(1 − u)·bow.
V3 arcPoint(const Arc& a, double u) {
    const double w = u * (1 - u);
    return {a.start[0] + u * a.chord[0] + w * a.bow[0], a.start[1] + u * a.chord[1] + w * a.bow[1],
            a.start[2] + u * a.chord[2] + w * a.bow[2]};
}

// En ruta [u0, u1] x [v0, v1] med sin undre gräns (kordornas avstånd minus båglängdernas största
// avvikelse från kordorna) och ett verkligt avstånd (övre gräns) i de närmaste kordpunkternas parametrar.
struct Box {
    double u0 = 0, u1 = 1, v0 = 0, v1 = 1;
    double lower = 0;
    double upper = 0;
    double us = 0, vs = 0;
    double lenA = 0, lenB = 0;
};

// Beräknar gränserna för en ruta.
Box evaluate(const Arc& a, const Arc& b, double bowA, double bowB, double u0, double u1, double v0, double v1) {
    Box box;
    box.u0 = u0;
    box.u1 = u1;
    box.v0 = v0;
    box.v1 = v1;
    const V3 p0 = arcPoint(a, u0), p1 = arcPoint(a, u1);
    const V3 q0 = arcPoint(b, v0), q1 = arcPoint(b, v1);
    const ArcDistance sd = segmentDistance(p0, p1, q0, q1);
    const double eP = bowA * (u1 - u0) * (u1 - u0) / 4;
    const double eQ = bowB * (v1 - v0) * (v1 - v0) / 4;
    box.lower = sd.distanceM - eP - eQ;
    box.us = u0 + sd.u * (u1 - u0);
    box.vs = v0 + sd.v * (v1 - v0);
    box.upper = norm(sub(arcPoint(a, box.us), arcPoint(b, box.vs)));
    box.lenA = norm(sub(p1, p0));
    box.lenB = norm(sub(q1, q0));
    return box;
}

} // namespace

// Minsta avståndet mellan två sträckor i 3D (Ericson, Real-Time Collision Detection 5.1.9): parametrarna
// s och t i [0, 1] för de närmaste punkterna, också för parallella och degenererade sträckor.
ArcDistance segmentDistance(const V3& p0, const V3& p1, const V3& q0, const V3& q1) {
    const V3 d1 = sub(p1, p0), d2 = sub(q1, q0), r = sub(p0, q0);
    const double a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r);
    constexpr double kEps = 1e-30;
    double s = 0, t = 0;
    if (a <= kEps && e <= kEps) {
        s = t = 0;
    } else if (a <= kEps) {
        s = 0;
        t = clamp01(f / e);
    } else {
        const double c = dot(d1, r);
        if (e <= kEps) {
            t = 0;
            s = clamp01(-c / a);
        } else {
            const double b = dot(d1, d2);
            const double denom = a * e - b * b;
            s = denom > 1e-12 * a * e ? clamp01((b * f - c * e) / denom) : 0;
            t = (b * s + f) / e;
            if (t < 0) {
                t = 0;
                s = clamp01(-c / a);
            } else if (t > 1) {
                t = 1;
                s = clamp01((b - c) / a);
            }
        }
    }
    const V3 pp = {p0[0] + d1[0] * s, p0[1] + d1[1] * s, p0[2] + d1[2] * s};
    const V3 qq = {q0[0] + d2[0] * t, q0[1] + d2[1] * t, q0[2] + d2[2] * t};
    return {norm(sub(pp, qq)), s, t};
}

// Minsta avståndet mellan två bågar med gren och gräns (planen 7.7). Rutorna prövas i ordning efter
// undre gräns, och när den minsta undre gränsen är minst best − tolerans ligger det sanna minimum i
// [best − tolerans, best]. Ger inget svar när taket på rutor nås.
std::optional<ArcDistance> arcDistance(const Arc& a, const Arc& b, double toleranceM) {
    const double bowA = norm(a.bow);
    const double bowB = norm(b.bow);

    auto later = [](const Box& x, const Box& y) { return x.lower > y.lower; };
    std::priority_queue<Box, std::vector<Box>, decltype(later)> queue(later);

    Box root = evaluate(a, b, bowA, bowB, 0, 1, 0, 1);
    ArcDistance best{root.upper, root.us, root.vs};
    queue.push(root);
    std::size_t boxes = 1;

    while (!queue.empty()) {
        const Box box = queue.top();
        queue.pop();
        if (box.lower >= best.distanceM - toleranceM) break;
        if (boxes + 2 > kMaxBoxes) return std::nullopt;

        // Delar längs den båge vars korda är längst.
        Box first, second;
        if (box.lenA >= box.lenB) {
            const double mid = 0.5 * (box.u0 + box.u1);
            first = evaluate(a, b, bowA, bowB, box.u0, mid, box.v0, box.v1);
            second = evaluate(a, b, bowA, bowB, mid, box.u1, box.v0, box.v1);
        } else {
            const double mid = 0.5 * (box.v0 + box.v1);
            first = evaluate(a, b, bowA, bowB, box.u0, box.u1, box.v0, mid);
            second = evaluate(a, b, bowA, bowB, box.u0, box.u1, mid, box.v1);
        }
        boxes += 2;
        for (const Box* child : {&first, &second}) {
            if (child->upper < best.distanceM) best = {child->upper, child->us, child->vs};
            queue.push(*child);
        }
    }
    return best;
}

} // namespace kalkyl::clashcalc
