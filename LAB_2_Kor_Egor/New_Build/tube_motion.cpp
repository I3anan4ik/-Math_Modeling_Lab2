#include <motiongl/tube_animator.hpp>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <utility>
#include <cstdio>
#include <string>
#include <algorithm>

using namespace mgl;

constexpr double kPi = 3.14159265358979323846;
constexpr double kG  = 9.81;

struct Params {
    double m;       // масса, кг
    double Q;       // сила Q, Н
    double mu;      // коэфф. сопротивления, кг/с
    double f;       // коэфф. трения на BC (0.2)
    double alpha;   // угол наклона (30 град)
    double v0;      // нач. скорость, м/с
    double t1;      // время на участке AB, с
    double Fx_amp;  // амплитуда Fx (7)
};

double accelAB(double, double v, const Params& p) {
    return (p.Q - p.mu * v) / p.m;
}

double accelBC(double t, const Params& p) {
    double Fx = p.Fx_amp * std::tan(t);
    double gSin = kG * std::sin(p.alpha);
    double gCos = kG * std::cos(p.alpha);
    return (Fx / p.m) + gSin - p.f * gCos;
}

void solveAB(const Params& p, std::vector<double>& t_hist, std::vector<double>& v_hist, std::vector<double>& s_hist) {
    double t = 0.0, v = p.v0, s = 0.0;
    const double dt = 0.01;
    const int N = static_cast<int>(p.t1 / dt);
    t_hist = {0.0}; v_hist = {v}; s_hist = {0.0};
    for (int i = 0; i < N; ++i) {
        double k1 = accelAB(t, v, p);
        double k2 = accelAB(t + 0.5*dt, v + 0.5*dt*k1, p);
        double k3 = accelAB(t + 0.5*dt, v + 0.5*dt*k2, p);
        double k4 = accelAB(t + dt, v + dt*k3, p);
        double v_new = v + dt/6.0 * (k1 + 2*k2 + 2*k3 + k4);
        s += 0.5 * (v + v_new) * dt;
        v = v_new;
        t += dt;
        t_hist.push_back(t); v_hist.push_back(v); s_hist.push_back(s);
    }
}

void solveBC(const Params& p, double vB, double tMax, std::vector<std::pair<double,double>>& s_hist) {
    double t = 0.0, x = 0.0, v = vB;
    const double dt = 0.01;
    const int N = static_cast<int>(tMax / dt);
    s_hist.clear();
    s_hist.emplace_back(0.0, x);
    for (int i = 0; i < N; ++i) {
        double k1x = v,                       k1v = accelBC(t, p);
        double k2x = v + 0.5*dt*k1v,          k2v = accelBC(t + 0.5*dt, p);
        double k3x = v + 0.5*dt*k2v,          k3v = accelBC(t + 0.5*dt, p);
        double k4x = v + dt*k3v,              k4v = accelBC(t + dt, p);
        x += dt/6.0 * (k1x + 2*k2x + 2*k3x + k4x);
        v += dt/6.0 * (k1v + 2*k2v + 2*k3v + k4v);
        t += dt;
        s_hist.emplace_back(t, x);
    }
}

double interp(const std::vector<std::pair<double,double>>& hist, double t) {
    if (hist.empty()) return 0.0;
    if (t <= hist.front().first) return hist.front().second;
    if (t >= hist.back().first)  return hist.back().second;
    size_t lo = 0, hi = hist.size() - 1;
    while (hi - lo > 1) {
        size_t mid = (lo + hi) / 2;
        if (hist[mid].first <= t) lo = mid; else hi = mid;
    }
    double dt = hist[hi].first - hist[lo].first;
    double k = dt > 0 ? (t - hist[lo].first) / dt : 0.0;
    return hist[lo].second + k * (hist[hi].second - hist[lo].second);
}

void printTable(const std::string& title, const std::vector<std::pair<double,double>>& data, double max_t) {
    std::printf("\n=== %s ===\n", title.c_str());
    std::printf("%8s | %12s\n", "t, s", "x, m");
    for (double t = 0.0; t <= max_t; t += 0.5) {
        std::printf("%8.2f | %12.4f\n", t, interp(data, t));
    }
}

void runAnimation(const Params& p, double tMaxBC, const std::string& title) {
    std::vector<double> tAB, vAB, sAB;
    solveAB(p, tAB, vAB, sAB);
    double vB = vAB.back();
    double l_AB = sAB.back();

    std::vector<std::pair<double,double>> sBC;
    solveBC(p, vB, tMaxBC, sBC);

    std::vector<std::pair<double,double>> seg1;
    seg1.reserve(tAB.size());
    for (size_t i = 0; i < tAB.size(); ++i) {
        seg1.emplace_back(tAB[i], sAB[i]);
    }

    TubeAnimator anim = TubeAnimatorBuilder()
        .size(1100, 640)
        .title(title)
        .variant(6)
        .l(l_AB)
        .build();

    anim.run(
        [seg1](double t) { return interp(seg1, t); },
        sBC
    );
}

int main(int argc, char** argv) {
    Params base;
    base.m = 6.0;         // масса, кг
    base.Q = 20.0;        // сила Q, Н
    base.mu = 1.0;        // сопр. среды, кг/с
    base.f = 0.2;         // трение на BC
    base.alpha = 30.0 * kPi / 180.0;
    base.v0 = 0.0;        // нач. скорость, м/с
    base.t1 = 2.0;        // время на AB, с
    base.Fx_amp = 7.0;    // Fx = 7 * tan(t)

    const double tMaxBC = kPi / 2.0 - 0.05;

    Params pRes2   = base; pRes2.mu  *= 2.0;
    Params pMass05 = base; pMass05.m *= 0.5;
    Params pMass2  = base; pMass2.m  *= 2.0;

    std::vector<double> tAB, vAB, sAB;
    std::vector<std::pair<double,double>> sBC;

    solveAB(base, tAB, vAB, sAB);
    solveBC(base, vAB.back(), tMaxBC, sBC);
    printTable("1. Base (m=6, mu=1)", sBC, 1.5);

    solveAB(pRes2, tAB, vAB, sAB);
    solveBC(pRes2, vAB.back(), tMaxBC, sBC);
    printTable("2. Resistance x2 (mu=2)", sBC, 1.5);

    solveAB(pMass05, tAB, vAB, sAB);
    solveBC(pMass05, vAB.back(), tMaxBC, sBC);
    printTable("3. Mass /2 (m=3)", sBC, 1.5);

    solveAB(pMass2, tAB, vAB, sAB);
    solveBC(pMass2, vAB.back(), tMaxBC, sBC);
    printTable("4. Mass x2 (m=12)", sBC, 1.5);

    int mode = 1;
    if (argc > 1) mode = std::atoi(argv[1]);

    switch (mode) {
        case 2:
            runAnimation(pRes2, tMaxBC, "Вариант 16 (Д1.6) — Удвоенное сопротивление (mu = 2)");
            break;
        case 3:
            runAnimation(pMass05, tMaxBC, "Вариант 16 (Д1.6) — Масса вдвое меньше (m = 3 кг)");
            break;
        case 4:
            runAnimation(pMass2, tMaxBC, "Вариант 16 (Д1.6) — Масса вдвое больше (m = 12 кг)");
            break;
        default:
            runAnimation(base, tMaxBC, "Вариант 16 (Д1.6) — Исходный (m = 6 кг, mu = 1)");
            break;
    }

    return 0;
}
