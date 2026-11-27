// cmake --build MotionGL\build --parallel

#include <motiongl/linear_animator.hpp>
#include <cmath>
#include <cstdio>
#include <functional>
#include <utility>
#include <vector>
#include <string>

using namespace mgl;

constexpr double kG = 9.81;
constexpr double kPi = 3.14159265358979323846;

struct Params {
    double m;       // масса, кг
    double f;       // коэффициент трения
    double x0;      // начальная координата, м
    double v0;      // начальная скорость, м/с
    double alpha;   // угол наклона, рад
};

static double accel(double t, double, double v, const Params &p) {
    const double gSin = kG * std::sin(p.alpha);
    const double gCos = kG * std::cos(p.alpha);
    const double F = t * t + 2.0 * t;
    double a = -gSin - F / p.m;
    if (std::fabs(v) > 1e-9)
        a -= p.f * gCos * (v > 0 ? 1.0 : -1.0);
    else {
        const double push = gSin + F / p.m;
        const double hold = p.f * gCos;
        if (push > hold) a = -(push - hold);
        else a = 0.0;
    }
    return a;
}

static std::vector<std::pair<double,double>>
solveRK4(const Params &p, double T, double dt) {
    std::vector<std::pair<double,double>> out;
    const int N = static_cast<int>(std::lround(T / dt));
    out.reserve(N + 1);
    double t = 0.0, x = p.x0, v = p.v0;
    out.emplace_back(t, x);
    for (int i = 0; i < N; ++i) {
        const double k1x = v, k1v = accel(t, x, v, p);
        const double k2x = v + 0.5*dt*k1v, k2v = accel(t + 0.5*dt, x + 0.5*dt*k1x, v + 0.5*dt*k1v, p);
        const double k3x = v + 0.5*dt*k2v, k3v = accel(t + 0.5*dt, x + 0.5*dt*k2x, v + 0.5*dt*k2v, p);
        const double k4x = v + dt*k3v, k4v = accel(t + dt, x + dt*k3x, v + dt*k3v, p);
        x += dt/6.0 * (k1x + 2*k2x + 2*k3x + k4x);
        v += dt/6.0 * (k1v + 2*k2v + 2*k3v + k4v);
        t += dt;
        out.emplace_back(t, x);
    }
    return out;
}

static double analyticX(double t, const Params &p) {
    const double A = kG * (std::sin(p.alpha) - p.f * std::cos(p.alpha));
    return -0.5 * A * t * t - (t*t*t*t/12.0 + t*t*t/3.0) / p.m;
}

static void printTable(const std::string &title,
                       const std::vector<std::pair<double,double>> &base,
                       const std::vector<std::pair<double,double>> &mod,
                       double tMax, double step)
{
    std::printf("\n=== %s ===\n", title.c_str());
    std::printf("%8s %16s %16s %14s\n", "t, s", "x_base, m", "x_mod, m", "dx, m");
    for (double tt = 0.0; tt <= tMax + 1e-9; tt += step) {
        auto interp = [](const std::vector<std::pair<double,double>> &v, double t) {
            if (v.empty()) return 0.0;
            if (t <= v.front().first) return v.front().second;
            if (t >= v.back().first) return v.back().second;
            size_t lo = 0, hi = v.size() - 1;
            while (hi - lo > 1) {
                size_t mid = (lo + hi) / 2;
                if (v[mid].first <= t) lo = mid; else hi = mid;
            }
            const double t0 = v[lo].first, t1 = v[hi].first;
            const double k = (t1 > t0) ? (t - t0) / (t1 - t0) : 0.0;
            return v[lo].second + k * (v[hi].second - v[lo].second);
        };
        const double xb = interp(base, tt);
        const double xm = interp(mod,  tt);
        std::printf("%8.2f %16.4f %16.4f %14.4f\n", tt, xb, xm, xm - xb);
    }
}

static void animate(const Params &p, const std::vector<std::pair<double,double>> &samples,
                    const std::string &title)
{
    LinearAnimator anim = LinearAnimatorBuilder()
        .size(1100, 640)
        .title(title)
        .variant(6)
        .timeScale(1.0)
        .loop(true)
        .build();
    anim.run(samples);
}

int main(int argc, char **argv) {
    Params base;
    base.m = 6.0;
    base.f = 0.4;
    base.x0 = 0.0;
    base.v0 = 0.0;
    base.alpha = 45.0 * kPi / 180.0;

    const double T = 20.0;
    const double dt = 0.001;

    Params pMass = base; pMass.m *= 2.0;
    Params pSpeed = base; pSpeed.v0 = (base.v0 == 0.0) ? 1.0 : base.v0 * 2.0;
    Params pFric = base; pFric.f *= 1.5;

    const auto sBase = solveRK4(base, T, dt);
    const auto sMass = solveRK4(pMass, T, dt);
    const auto sSpeed = solveRK4(pSpeed, T, dt);
    const auto sFric = solveRK4(pFric, T, dt);

    std::printf("RK4 vs. analytical solution verification (baseline case):\n");
    std::printf("%8s %16s %16s %14s\n", "t, s", "x_RK4, m", "x_an, m", "|diff|, m");
    for (double tt = 0.0; tt <= T + 1e-9; tt += 1.0) {
        const size_t idx = static_cast<size_t>(std::lround(tt / dt));
        const double xr = sBase[std::min(idx, sBase.size()-1)].second;
        const double xa = analyticX(tt, base);
        std::printf("%8.2f %16.4f %16.4f %14.2e\n", tt, xr, xa, std::fabs(xr - xa));
    }

    printTable("Mass x2", sBase, sMass, T, 2.0);
    printTable("Initial velocity (v0 = 1 m/s instead of 0)", sBase, sSpeed, T, 2.0);
    printTable("Coefficient of friction +50%", sBase, sFric, T, 2.0);

    int mode = 1;
    if (argc > 1) mode = std::atoi(argv[1]);
    switch (mode) {
        case 2: animate(pMass, sMass, "Option 16 — mass x2"); break;
        case 3: animate(pSpeed, sSpeed, "Option 16 - v0 increased"); break;
        case 4: animate(pFric, sFric, "Option 16 — friction +50%"); break;
        default: animate(base, sBase, "Option 16 - basic (m=6, f=0.4, a=45°)"); break;
    }
    return 0;
}