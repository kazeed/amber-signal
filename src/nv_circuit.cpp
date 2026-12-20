#include "nv_circuit.hpp"

#include "nv_processing_detail.hpp"
#include "nv_schur.hpp"

#if defined(AMBER_NV_DIAGNOSTICS)
#include "nv_diagnostics.hpp"
#else
#define NV_DIAGNOSTIC(...)
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace amber_signal::dsp::nv_detail {
namespace {

constexpr std::size_t nodes = Vector{}.size();
constexpr double gmin = 1e-12;
constexpr double rail = 15.0;
constexpr std::array shunt{0.0, 1.0 / 330.0, 1.0 / 120.0};

struct Branch {
    Node a;
    Node b;
    double value;
};

// EX/10 283 through D and the EH10067 / AS-09 bench. See the traceability CSV.
constexpr std::array resistors{
    Branch{u, ground, 120e3}, // R9
    Branch{b4, bias_node, 68e3},
    Branch{supply, nfilt, 33e3},
    Branch{nfilt, c4_b5, 47e3},
    Branch{supply, c5_b6, 5.1e3},
    Branch{e5, bias_node, 470},
    Branch{bias_node, ground, 1.5e3},
    Branch{s, ground, 10e3},
    Branch{e6, e4, 2.2e3},
    Branch{e4, ground, 390},
    Branch{t, ground, 1.8e3},
    Branch{p, ground, 51e3}, // R20
    Branch{s, u, 18e3},
    Branch{u, generator, 1e3},
    Branch{p, ground, 100e3},
    Branch{c4_b5, tr4_c, 1},
    Branch{b4, tr4_b, 10},
    Branch{c5_b6, tr5_c, 1},
    Branch{c4_b5, tr5_b, 10},
    Branch{supply, tr6_c, 1},
    Branch{c5_b6, tr6_b, 10},
    Branch{tr4_c, ground, 1 / gmin},
    Branch{tr5_c, ground, 1 / gmin},
    Branch{tr6_c, ground, 1 / gmin},
};

constexpr std::array capacitors{
    Branch{b4, u, 10e-6}, // C8
    Branch{b4, c4_b5, 100e-12},   Branch{b4, e4, 1500e-12},          Branch{c4_b5, ground, 680e-12},
    Branch{nfilt, ground, 22e-6}, Branch{bias_node, ground, 125e-6}, Branch{e5, s, 22e-6},
    Branch{e6, p, 22e-6},         Branch{e6, ground, 1000e-12},      Branch{e4, t, 400e-6}, // C17
};

struct Device {
    Node collector;
    Node base;
    Node emitter;
};

constexpr std::array devices{Device{tr4_c, tr4_b, e4}, Device{tr5_c, tr5_b, e5},
                             Device{tr6_c, tr6_b, e6}};

constexpr double temperature = 298.15;
constexpr double nominal = 300.15;
constexpr double k_over_q = 1.38064852e-23 / 1.6021766208e-19;
constexpr double thermal_voltage = k_over_q * temperature;
constexpr double temperature_ratio = temperature / nominal;
constexpr double forward_knee = 66.78e-3;
constexpr double early_voltage = 74.03;
constexpr double emission = 1.259;
constexpr double activation = 1.11;
constexpr double saturation_nominal = 6.734e-15;
const double temperature_log =
    (temperature_ratio - 1) * activation / thermal_voltage + 3 * std::log(temperature_ratio);
const double beta_scale = std::pow(temperature_ratio, 1.5);
const double saturation = saturation_nominal * std::exp(temperature_log);
const double leakage = saturation_nominal * std::exp(temperature_log / emission) / beta_scale;
const double beta_forward = 416.4 * beta_scale;
const double beta_reverse = 0.7371 * beta_scale;

// Forward-mode derivatives in the two intrinsic junction voltages only.
// Incidence stamping lifts each local derivative into the assembled matrix.
struct Dual {
    double value{};
    double be{};
    double bc{};

    constexpr Dual(double v = 0, double du = 0, double dw = 0) noexcept
        : value(v), be(du), bc(dw) {}
};

constexpr Dual operator+(Dual a, Dual b) noexcept {
    return {a.value + b.value, a.be + b.be, a.bc + b.bc};
}
constexpr Dual operator-(Dual a, Dual b) noexcept {
    return {a.value - b.value, a.be - b.be, a.bc - b.bc};
}
constexpr Dual operator*(Dual a, Dual b) noexcept {
    return {a.value * b.value, a.be * b.value + a.value * b.be, a.bc * b.value + a.value * b.bc};
}
constexpr Dual operator/(Dual a, Dual b) noexcept {
    const double ratio = a.value / b.value;
    return {ratio, (a.be - ratio * b.be) / b.value, (a.bc - ratio * b.bc) / b.value};
}

Dual exp(Dual d) noexcept {
    const double value = std::exp(d.value);
    return {value, value * d.be, value * d.bc};
}
Dual sqrt(Dual d) noexcept {
    const double value = std::sqrt(d.value);
    return {value, d.be / (2 * value), d.bc / (2 * value)};
}

Dual diode(Dual voltage, double scale, double factor = 1) noexcept {
    const Dual normalized = voltage / (factor * thermal_voltage);
    if (normalized.value >= -3) {
        const double derivative = scale * std::exp(normalized.value);
        return {scale * std::expm1(normalized.value), derivative * normalized.be,
                derivative * normalized.bc};
    }
    const Dual r = (3 / std::numbers::e) / normalized;
    return -scale * (1 + r * r * r);
}

struct Depletion {
    double cap;
    double phi;
    double grading;
    double at_join;
    double cap_at_join;
    double slope_at_join;
};

double potential_shift(double temp) noexcept {
    const double gap = 1.16 - 7.02e-4 * temp * temp / (temp + 1108);
    return gap - temp * 1.1150877 / nominal - 3 * k_over_q * temp * std::log(temp / nominal);
}

Depletion depletion_at_temperature(double cap, double potential, double grading) noexcept {
    const double p0 = potential - potential_shift(nominal);
    const double phi = p0 * temperature_ratio + potential_shift(temperature);
    const double old = 1 - grading * (potential - p0) / p0;
    const double corrected = 1 + grading * (4e-4 * (temperature - nominal) - (phi - p0) / p0);
    cap *= corrected / old;
    const double join_cap = cap * std::pow(0.5, -grading);
    return {cap,      phi,
            grading,  cap * phi * (1 - std::pow(0.5, 1 - grading)) / (1 - grading),
            join_cap, grading * join_cap / (0.5 * phi)};
}

const Depletion depletion_be = depletion_at_temperature(4.493e-12, 0.75, 0.2593);
const Depletion depletion_bc = depletion_at_temperature(3.638e-12, 0.75, 0.3085);

Dual depletion_charge(Dual junction, const Depletion& parameters) noexcept {
    const double offset = junction.value - 0.5 * parameters.phi;
    if (offset >= 0) {
        const double cap = parameters.cap_at_join + offset * parameters.slope_at_join;
        return {parameters.at_join +
                    offset * (parameters.cap_at_join + 0.5 * offset * parameters.slope_at_join),
                cap * junction.be, cap * junction.bc};
    }
    const double log_ratio = std::log1p(-junction.value / parameters.phi);
    const double exponent = 1 - parameters.grading;
    const double cap = parameters.cap * std::exp(-parameters.grading * log_ratio);
    return {-parameters.cap * parameters.phi * std::expm1(exponent * log_ratio) / exponent,
            cap * junction.be, cap * junction.bc};
}

struct DeviceValues {
    Dual collector;
    Dual base;
    Dual qbe;
    Dual qbc;
};

DeviceValues junctions(double vbe, double vbc) noexcept {
    NV_DIAGNOSTIC(diagnostics::Timer timer{diagnostics::junctions};
                  diagnostics::record("junction", vbe, vbc);)
    if (!std::isfinite(vbe) || !std::isfinite(vbc) || vbc >= early_voltage) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return {nan, nan, nan, nan};
    }
    const Dual be{vbe, 1, 0};
    const Dual bc{vbc, 0, 1};
    const Dual jf = diode(be, saturation);
    const Dual jr = diode(bc, saturation);
    const Dual base_charge = (1 + sqrt(1 + 4 * jf / forward_knee)) / (2 * (1 - bc / early_voltage));
    const Dual transport = (jf - jr) / base_charge;
    const Dual ibe = jf / beta_forward + diode(be, leakage, emission) + gmin * be;
    const Dual ibc = jr / beta_reverse + gmin * bc;
    Dual forward = jf;
    if (vbe > 0) {
        const Dual ratio = jf / (jf + 0.4);
        forward = jf * (1 + 2 * exp(bc / (1.44 * 4)) * ratio * ratio) / base_charge;
    }
    return {transport - ibc, ibe + ibc, depletion_charge(be, depletion_be) + 301.2e-12 * forward,
            depletion_charge(bc, depletion_bc) + 239.5e-9 * jr};
}

void stamp_vector(Vector& vector, Node a, Node b, double value) noexcept {
    if (a < nodes) {
        vector[a] += value;
    }
    if (b < nodes) {
        vector[b] -= value;
    }
}

constexpr void stamp_matrix(Matrix& matrix, Node a, Node b, Node from, Node to,
                            double value) noexcept {
    if (from < nodes) {
        if (a < nodes) {
            matrix[a][from] += value;
        }
        if (b < nodes) {
            matrix[b][from] -= value;
        }
    }
    if (to < nodes) {
        if (a < nodes) {
            matrix[a][to] -= value;
        }
        if (b < nodes) {
            matrix[b][to] += value;
        }
    }
}

double at(const Vector& x, Node index, double supply_v, double drive) noexcept {
    if (index < nodes) {
        return x[index];
    }
    return index == supply ? supply_v : (index == generator ? drive : 0.0);
}

// These stamps precede the shunt and every device/charge stamp in each Jacobian.
constexpr auto resistor_jacobian = [] {
    Matrix result{};
    for (const auto& branch : resistors) {
        stamp_matrix(result, branch.a, branch.b, branch.a, branch.b, 1 / branch.value);
    }
    return result;
}();

struct Problem {
    const NvBias& bias;
    const NvState* previous{};
    const ChargeSensitivity* sensitivity{};
    double alpha{};
    double drive{};
    double supply_v{rail};
    NvGain gain{};
    bool trapezoidal{};
};

struct Evaluation {
    Vector residual{};
    Vector current_sum{};
    std::array<DeviceValues, devices.size()> device{};
    Charges charge{};
    Charges charge_current{};
};

// The two charge-free directions never get independent history entries.
// Charge currents are oriented on branches and stamped in equal/opposite pairs.
Evaluation evaluate(const Problem& problem, const Vector& x,
                    NvEquations* equations = nullptr) noexcept {
    NV_DIAGNOSTIC(diagnostics::Timer timer{diagnostics::evaluation};)
    Evaluation result;
    const auto voltage = [&x, &problem](Node a, Node b) {
        return at(x, a, problem.supply_v, problem.drive) -
               at(x, b, problem.supply_v, problem.drive);
    };
    const auto conduction = [&result](Node a, Node b, double current) {
        stamp_vector(result.residual, a, b, current);
        stamp_vector(result.current_sum, a, ground, std::abs(current));
        stamp_vector(result.current_sum, b, ground, std::abs(current));
    };
    const auto charge = [&result, &problem, equations](std::size_t index, Node a, Node b,
                                                       double value) {
        const auto scale =
            problem.sensitivity == nullptr ? 1.0 : problem.sensitivity->multiplier[index];
        result.charge[index] = scale * value;
        if (equations != nullptr) {
            stamp_vector(equations->charge, a, b, result.charge[index]);
        }
        if (problem.previous != nullptr) {
            const double last = problem.trapezoidal ? problem.previous->charge_current[index] : 0.0;
            const double current =
                problem.alpha * (result.charge[index] - problem.previous->charge[index]) - last;
            result.charge_current[index] = current;
            stamp_vector(result.residual, a, b, current);
            stamp_vector(result.current_sum, a, ground, std::abs(current));
            stamp_vector(result.current_sum, b, ground, std::abs(current));
        }
    };
    for (const auto& branch : resistors) {
        conduction(branch.a, branch.b, voltage(branch.a, branch.b) / branch.value);
    }
    const double shunt_g = shunt[gain_index(problem.gain)];
    conduction(t, ground, x[t] * shunt_g);

    for (std::size_t i = 0; i < devices.size(); ++i) {
        const auto& d = devices[i];
        const auto& base = problem.bias[i];
        auto& values = result.device[i];
        values =
            junctions(base.be + voltage(d.base, d.emitter), base.bc + voltage(d.base, d.collector));
        conduction(d.collector, d.emitter, values.collector.value - base.collector);
        conduction(d.base, d.emitter, values.base.value - base.base);
        const auto be_index = capacitors.size() + 2 * i;
        charge(be_index, d.base, d.emitter, values.qbe.value - base.qbe);
        charge(be_index + 1, d.base, d.collector, values.qbc.value - base.qbc);
    }
    for (std::size_t i = 0; i < capacitors.size(); ++i) {
        const auto& c = capacitors[i];
        charge(i, c.a, c.b, c.value * voltage(c.a, c.b));
    }
    return result;
}

Matrix jacobian(const Problem& problem, const Evaluation& evaluation,
                Matrix* capacitance = nullptr) noexcept {
    NV_DIAGNOSTIC(diagnostics::Timer timer{diagnostics::jacobian};)
    // The trial already holds the derivatives at these voltages. Rejected trials
    // and exact-zero residuals never need to materialize the dense matrix.
    Matrix result = resistor_jacobian;
    stamp_matrix(result, t, ground, t, ground, shunt[gain_index(problem.gain)]);
    const auto alpha = [&problem](std::size_t index) {
        const auto scale =
            problem.sensitivity == nullptr ? 1.0 : problem.sensitivity->multiplier[index];
        return scale * problem.alpha;
    };
    for (std::size_t i = 0; i < devices.size(); ++i) {
        const auto& d = devices[i];
        const auto& values = evaluation.device[i];
        const auto derivative = [&d](Matrix& matrix, Node a, Node b, Dual value, double scale) {
            stamp_matrix(matrix, a, b, d.base, d.emitter, scale * value.be);
            stamp_matrix(matrix, a, b, d.base, d.collector, scale * value.bc);
        };
        derivative(result, d.collector, d.emitter, values.collector, 1);
        derivative(result, d.base, d.emitter, values.base, 1);
        const auto be_index = capacitors.size() + 2 * i;
        derivative(result, d.base, d.emitter, values.qbe, alpha(be_index));
        derivative(result, d.base, d.collector, values.qbc, alpha(be_index + 1));
        if (capacitance != nullptr) {
            derivative(*capacitance, d.base, d.emitter, values.qbe, 1);
            derivative(*capacitance, d.base, d.collector, values.qbc, 1);
        }
    }
    for (std::size_t i = 0; i < capacitors.size(); ++i) {
        const auto& c = capacitors[i];
        stamp_matrix(result, c.a, c.b, c.a, c.b, alpha(i) * c.value);
        if (capacitance != nullptr) {
            stamp_matrix(*capacitance, c.a, c.b, c.a, c.b, c.value);
        }
    }
    return result;
}

double norm(const Vector& x) noexcept {
    double result{};
    for (const double value : x) {
        result = std::max(result, std::abs(value));
    }
    return result;
}

bool solve_linear(Matrix matrix, Vector rhs, Vector& solution, NvStepReport& report,
                  NvLinearSolve method = NvLinearSolve::dense) noexcept {
    NV_DIAGNOSTIC(diagnostics::Timer linear_timer{diagnostics::linear};)
    NV_DIAGNOSTIC(diagnostics::structure(matrix, false, true);)
    Vector column_scale{};
    {
        NV_DIAGNOSTIC(diagnostics::Timer phase{diagnostics::equilibration};)
        for (std::size_t row = 0; row < nodes; ++row) {
            const double scale = norm(matrix[row]);
            if (!(scale > 0) || !std::isfinite(scale)) {
                return false;
            }
            for (std::size_t column = 0; column < nodes; ++column) {
                auto& value = matrix[row][column];
                value /= scale;
                column_scale[column] = std::max(column_scale[column], std::abs(value));
            }
            rhs[row] /= scale;
        }
        if (std::any_of(column_scale.begin(), column_scale.end(),
                        [](double scale) { return !(scale > 0); })) {
            return false;
        }
        for (auto& row : matrix) {
            for (std::size_t column = 0; column < nodes; ++column) {
                row[column] /= column_scale[column];
            }
        }
    }

    NV_DIAGNOSTIC(diagnostics::structure(matrix, false);)
    const Matrix original = matrix;
    const Vector original_rhs = rhs;
    {
        NV_DIAGNOSTIC(diagnostics::Timer phase{diagnostics::elimination};)
        // Independent maxima keep the inner update free of a serial max chain.
        Vector column_growth{};
        for (std::size_t k = 0; k < nodes; ++k) {
            std::size_t pivot = k;
            {
                NV_DIAGNOSTIC(diagnostics::Timer pivot_timer{diagnostics::pivot_selection};)
                for (std::size_t row = k + 1; row < nodes; ++row) {
                    if (std::abs(matrix[row][k]) > std::abs(matrix[pivot][k])) {
                        pivot = row;
                    }
                }
            }
            NV_DIAGNOSTIC(diagnostics::pivot(k, pivot);)
            const double diagonal = matrix[pivot][k];
            report.min_scaled_pivot = std::min(report.min_scaled_pivot, std::abs(diagonal));
            if (!(std::abs(diagonal) > nodes * std::numeric_limits<double>::epsilon()) ||
                !std::isfinite(diagonal)) {
                report.pivot_growth = std::max(report.pivot_growth, norm(column_growth));
                return false;
            }
            std::swap(matrix[k], matrix[pivot]);
            std::swap(rhs[k], rhs[pivot]);
            NV_DIAGNOSTIC(diagnostics::Timer factor_timer{diagnostics::factorization};)
            for (std::size_t row = k + 1; row < nodes; ++row) {
                // No threshold: preserve every nonzero coupling and full pivot search.
                // An unchanged entry was either <= 1 after scaling or already
                // recorded by an earlier update, so growth maxima remain valid.
                if (method == NvLinearSolve::exact_zero && matrix[row][k] == 0.0) {
                    continue;
                }
                const double factor = matrix[row][k] / diagonal;
                for (std::size_t column = k + 1; column < nodes; ++column) {
                    matrix[row][column] -= factor * matrix[k][column];
                    column_growth[column] =
                        std::max(column_growth[column], std::abs(matrix[row][column]));
                }
                rhs[row] -= factor * rhs[k];
            }
        }
        report.pivot_growth = std::max(report.pivot_growth, norm(column_growth));
        NV_DIAGNOSTIC(diagnostics::structure(matrix, true);)
    }
    {
        NV_DIAGNOSTIC(diagnostics::Timer phase{diagnostics::substitution};)
        for (std::size_t row = nodes; row-- > 0;) {
            for (std::size_t column = row + 1; column < nodes; ++column) {
                rhs[row] -= matrix[row][column] * solution[column];
            }
            solution[row] = rhs[row] / matrix[row][row];
            if (!std::isfinite(solution[row])) {
                return false;
            }
        }
    }
    NV_DIAGNOSTIC(diagnostics::Timer verification_timer{diagnostics::verification};)
    double residual{};
    double operator_norm{};
    for (std::size_t row = 0; row < nodes; ++row) {
        double product{};
        double row_sum{};
        for (std::size_t column = 0; column < nodes; ++column) {
            product += original[row][column] * solution[column];
            row_sum += std::abs(original[row][column]);
        }
        residual = std::max(residual, std::abs(product - original_rhs[row]));
        operator_norm = std::max(operator_norm, row_sum);
    }
    const double denominator = operator_norm * norm(solution) + norm(original_rhs);
    if (denominator > 0) {
        report.linear_backward_error =
            std::max(report.linear_backward_error, residual / denominator);
    }
    for (std::size_t i = 0; i < nodes; ++i) {
        solution[i] /= column_scale[i];
    }
    return std::all_of(solution.begin(), solution.end(),
                       [](double value) { return std::isfinite(value); });
}

double merit(const Evaluation& evaluation, const Vector& current_scale,
             const NvSolverOptions& options) noexcept {
    double maximum{};
    for (std::size_t row = 0; row < nodes; ++row) {
        const double current = evaluation.residual[row];
        if (!std::isfinite(current) || !std::isfinite(evaluation.current_sum[row])) {
            return std::numeric_limits<double>::infinity();
        }
        maximum =
            std::max(maximum, std::abs(current) / (options.current_absolute +
                                                   options.current_relative * current_scale[row]));
    }
    return maximum;
}

// Fix the weights for one line search. A common residual scale bounds the
// starting energy and avoids squaring currents in amperes near underflow.
struct EnergySearch {
    Vector weights{};
    double scale{};

    explicit EnergySearch(const Evaluation& trial, NvSearch search) noexcept
        : scale(norm(trial.residual)) {
        weights.fill(1);
        if (search == NvSearch::balanced_armijo) {
            // Cap the weight ratio across rows at 8. The acceptance norm still
            // uses the original uncapped absolute and relative tolerances.
            const double max_current = norm(trial.current_sum);
            if (max_current > 0) {
                for (std::size_t row = 0; row < nodes; ++row) {
                    weights[row] = 1 / std::max(0.125, trial.current_sum[row] / max_current);
                }
            }
        }
    }

    [[nodiscard]] double score(const Evaluation& evaluation) const noexcept {
        double energy{};
        for (std::size_t row = 0; row < nodes; ++row) {
            if (!std::isfinite(evaluation.residual[row]) ||
                !std::isfinite(evaluation.current_sum[row])) {
                return std::numeric_limits<double>::infinity();
            }
            const double ratio = (evaluation.residual[row] / scale) * weights[row];
            energy += ratio * ratio;
        }
        return energy;
    }
};

NvStepReport solve(const Problem& problem, Vector& x, Evaluation& accepted,
                   const NvSolverOptions& options, SchurWorkspace* workspace = nullptr) noexcept {
    std::optional<schur_research::Passive9> local_cache;
    NvStepReport report;
    NV_DIAGNOSTIC(diagnostics::Timer timer{diagnostics::newton};)
    auto trial = evaluate(problem, x);
    double scaled_residual = merit(trial, trial.current_sum, options);
    for (unsigned iteration = 0; iteration < options.max_iterations; ++iteration) {
        report.scaled_residual = scaled_residual;
        report.max_residual_a = norm(trial.residual);
        NV_DIAGNOSTIC(
            diagnostics::record("iterate", iteration, report.max_residual_a, scaled_residual);
            diagnostics::vector("voltage", x); diagnostics::vector("residual", trial.residual);
            diagnostics::vector("scale", trial.current_sum);)
        if (!std::isfinite(scaled_residual)) {
            report.status = NvStepStatus::model_domain;
            return report;
        }
        if (report.max_residual_a == 0) {
            accepted = trial;
            return report;
        }
        Vector rhs{};
        for (std::size_t i = 0; i < nodes; ++i) {
            rhs[i] = -trial.residual[i];
        }
        Vector correction{};
        ++report.solves;
        const auto matrix = jacobian(problem, trial);
        const bool linear_ok = [&] {
            if (options.linear_solve != NvLinearSolve::passive_schur) {
                return solve_linear(matrix, rhs, correction, report, options.linear_solve);
            }
            if (workspace != nullptr) {
                auto& cache =
                    workspace->get(problem.alpha / (problem.trapezoidal ? 2 : 1),
                                   *problem.sensitivity, problem.gain, problem.trapezoidal);
                return schur_research::solve_checked(cache, matrix, rhs, correction, report);
            }
            if (!local_cache) {
                local_cache.emplace(schur_research::passive9);
            }
            return schur_research::solve_checked(*local_cache, matrix, rhs, correction, report);
        }();
        if (!linear_ok) {
            report.status = NvStepStatus::singular;
            return report;
        }
        bool small_update = true;
        for (std::size_t i = 0; i < nodes; ++i) {
            small_update &= std::abs(correction[i]) <=
                            options.voltage_absolute + options.voltage_relative * std::abs(x[i]);
        }
        NV_DIAGNOSTIC(diagnostics::record("linear", norm(correction), small_update,
                                          report.min_scaled_pivot, report.pivot_growth,
                                          report.linear_backward_error);
                      diagnostics::vector("correction", correction);)
        if (scaled_residual <= 1 && small_update) {
            accepted = trial;
            return report;
        }
        std::optional<EnergySearch> energy;
        if (options.search != NvSearch::weighted_max) {
            energy.emplace(trial, options.search);
        }
        const double initial_score = energy ? energy->score(trial) : scaled_residual;
        // For a Newton direction, d(||W F||²)/dλ at zero is -2||W F||².
        const double armijo = options.search == NvSearch::balanced_armijo ? 2e-4 : 0;
        double damping = 1;
        bool improved = false;
        NV_DIAGNOSTIC(diagnostics::Timer search_timer{diagnostics::backtracking};)
        for (unsigned backtrack = 0; backtrack <= options.max_backtracks; ++backtrack) {
            Vector candidate = x;
            for (std::size_t i = 0; i < nodes; ++i) {
                candidate[i] += damping * correction[i];
            }
            auto next = evaluate(problem, candidate);
            const double score =
                energy ? energy->score(next) : merit(next, trial.current_sum, options);
            const bool descends = score < initial_score * (1 - armijo * damping);
            NV_DIAGNOSTIC(diagnostics::record("candidate", damping, score, norm(next.residual),
                                              descends, initial_score);
                          diagnostics::vector("candidate_residual", next.residual);
                          diagnostics::vector("candidate_voltage", candidate);
                          diagnostics::vector("candidate_charge", next.charge);
                          diagnostics::vector("candidate_current", next.charge_current);)
            if (descends) {
                x = candidate;
                trial = next;
                scaled_residual = merit(trial, trial.current_sum, options);
                improved = true;
                break;
            }
            if (backtrack != options.max_backtracks) {
                ++report.backtracks;
            }
            damping *= 0.5;
        }
        if (!improved) {
            report.status = NvStepStatus::no_descent;
            return report;
        }
    }
    report.scaled_residual = scaled_residual;
    report.max_residual_a = norm(trial.residual);
    report.status = NvStepStatus::iteration_limit;
    return report;
}

Problem step_problem(const NvState& state, const NvBias& bias, double drive, NvGain gain,
                     double rate, const NvSolverOptions& options,
                     const ChargeSensitivity& sensitivity) noexcept {
    Problem problem{bias};
    problem.previous = &state;
    problem.sensitivity = &sensitivity;
    problem.trapezoidal = options.integration == NvIntegration::trapezoidal &&
                          state.accepted_gain == gain && !state.restart;
    problem.alpha = (problem.trapezoidal ? 2 : 1) * rate;
    problem.supply_v = 0;
    problem.drive = drive;
    problem.gain = gain;
    return problem;
}

} // namespace

bool solve_linear_system(Matrix matrix, Vector rhs, Vector& solution, NvStepReport& report,
                         NvLinearSolve method) noexcept {
    if (method == NvLinearSolve::passive_schur) {
        schur_research::Passive9 cache{schur_research::passive9};
        return schur_research::solve_checked(cache, matrix, rhs, solution, report);
    }
    return solve_linear(matrix, rhs, solution, report, method);
}

bool valid_options(const NvSolverOptions& options) noexcept {
    if (options.linear_solve != NvLinearSolve::dense &&
        options.linear_solve != NvLinearSolve::exact_zero &&
        options.linear_solve != NvLinearSolve::passive_schur) {
        return false;
    }
    const auto positive = [](double value) { return value > 0 && value <= 1; };
    return (options.search == NvSearch::weighted_max ||
            options.search == NvSearch::absolute_energy ||
            options.search == NvSearch::balanced_armijo) &&
           options.max_iterations > 0 && options.max_iterations <= 32 &&
           options.max_backtracks <= 12 && positive(options.current_absolute) &&
           positive(options.current_relative) && positive(options.voltage_absolute) &&
           positive(options.voltage_relative) &&
           (options.integration == NvIntegration::backward_euler ||
            options.integration == NvIntegration::trapezoidal);
}

NvStepReport solve_bias(Vector& voltage) noexcept {
    // Rounded AS-09 pad/intrinsic operating point, used only to seed Newton.
    Vector candidate{0,    0,    0,     0,    1.83, 3.20, 1.21, 8.42, 2.52,
                     7.72, 1.92, 10.13, 3.20, 1.83, 8.42, 3.20, 15.0, 8.42};
    Evaluation accepted;
    const NvBias zero{};
    const auto report = solve(Problem{zero}, candidate, accepted, NvSolverOptions{});
    if (report.status == NvStepStatus::converged) {
        voltage = candidate;
    }
    return report;
}

double supply_current(const Vector& voltage) noexcept {
    double current{};
    for (const auto& branch : resistors) {
        if (branch.a == supply || branch.b == supply) {
            const auto other = branch.a == supply ? branch.b : branch.a;
            current += (rail - at(voltage, other, rail, 0)) / branch.value;
        }
    }
    return current;
}

NvEquations linearize(const Vector& voltage, NvGain gain, double drive) noexcept {
    const NvBias zero{};
    Problem problem{zero};
    problem.gain = gain;
    problem.drive = drive;
    NvEquations equations;
    const auto assembled = evaluate(problem, voltage, &equations);
    equations.conduction = assembled.residual;
    equations.conductance = jacobian(problem, assembled, &equations.capacitance);
    return equations;
}

NvBias device_bias(const Vector& operating_point) noexcept {
    NvBias result{};
    for (std::size_t i = 0; i < devices.size(); ++i) {
        const auto& d = devices[i];
        const double be = operating_point[d.base] - operating_point[d.emitter];
        const double bc = operating_point[d.base] - operating_point[d.collector];
        const auto values = junctions(be, bc);
        result[i] = {
            be, bc, values.collector.value, values.base.value, values.qbe.value, values.qbc.value};
    }
    return result;
}

NvStepReport advance(NvState& state, const NvBias& bias, double drive, NvGain gain, double rate,
                     const NvSolverOptions& options,
                     const ChargeSensitivity& sensitivity) noexcept {
    return advance_with_workspace(state, bias, drive, gain, rate, options, sensitivity, nullptr);
}

NvStepReport advance_with_workspace(NvState& state, const NvBias& bias, double drive, NvGain gain,
                                    double rate, const NvSolverOptions& options,
                                    const ChargeSensitivity& sensitivity,
                                    SchurWorkspace* workspace) noexcept {
    NV_DIAGNOSTIC(auto& log = diagnostics::recorder; log.trace = log.frame++ == log.target;
                  diagnostics::Timer timer{diagnostics::advance};
                  diagnostics::record("frame", log.frame - 1, rate, drive, state.restart);
                  diagnostics::vector("accepted_voltage", state.voltage);
                  diagnostics::vector("accepted_charge", state.charge);
                  diagnostics::vector("accepted_current", state.charge_current);
                  for (const auto& device
                       : bias) {
                      diagnostics::record("bias", device.be, device.bc, device.collector,
                                          device.base, device.qbe, device.qbc);
                  })
    const auto problem = step_problem(state, bias, drive, gain, rate, options, sensitivity);
    Vector candidate = state.voltage;
    Evaluation accepted;
    const auto report = solve(problem, candidate, accepted, options, workspace);
#if defined(AMBER_NV_DIAGNOSTICS)
    diagnostics::record("result", static_cast<int>(report.status), report.solves, report.backtracks,
                        report.scaled_residual, report.max_residual_a);
    if (log.trace && log.retry && report.status != NvStepStatus::converged) {
        // Solve only this rejected step again from precisely the same history.
        // Leave the default render, output and history from this step intact.
        Vector seed = state.voltage;
        Evaluation retried;
        auto retry_options = options;
        retry_options.search = NvSearch::absolute_energy;
        diagnostics::record("retry");
        const auto retry = solve(problem, seed, retried, retry_options);
        diagnostics::record("retry_result", static_cast<int>(retry.status), retry.solves,
                            retry.backtracks, retry.scaled_residual, retry.max_residual_a);
        diagnostics::vector("retry_voltage", seed);
    }
    log.trace = false;
#endif
    if (report.status == NvStepStatus::converged) {
        state.voltage = candidate;
        state.charge = accepted.charge;
        state.charge_current = accepted.charge_current;
        state.accepted_gain = gain;
        state.restart = false;
    } else {
        state.restart = true;
    }
    state.report = report;
    return report;
}

NvLinearSystem linear_system(const NvState& prior, const Vector& trial, const NvBias& bias,
                             double drive, NvGain gain, double rate,
                             const NvSolverOptions& options) noexcept {
    const ChargeSensitivity sensitivity;
    const auto problem = step_problem(prior, bias, drive, gain, rate, options, sensitivity);
    const auto values = evaluate(problem, trial);
    NvLinearSystem result{jacobian(problem, values), {}};
    for (std::size_t row = 0; row < nodes; ++row) {
        result.rhs[row] = -values.residual[row];
    }
    return result;
}

NvStepAudit audit_step(const NvState& prior, const NvState& accepted, const NvBias& bias,
                       double drive, NvGain gain, double rate, const NvSolverOptions& options,
                       const ChargeSensitivity& sensitivity) noexcept {
    const auto problem = step_problem(prior, bias, drive, gain, rate, options, sensitivity);
    const auto result = evaluate(problem, accepted.voltage);
    NvStepAudit audit{merit(result, result.current_sum, options), 0,
                      accepted.charge == result.charge &&
                          accepted.charge_current == result.charge_current &&
                          accepted.accepted_gain == gain && !accepted.restart};
    if (norm(result.residual) == 0) {
        return audit;
    }
    Vector rhs{};
    for (std::size_t row = 0; row < nodes; ++row) {
        rhs[row] = -result.residual[row];
    }
    NvStepReport diagnostics;
    Vector correction{};
    if (!solve_linear_system(jacobian(problem, result), rhs, correction, diagnostics,
                             options.linear_solve)) {
        audit.scaled_correction = std::numeric_limits<double>::infinity();
        return audit;
    }
    for (std::size_t row = 0; row < nodes; ++row) {
        const double bound =
            options.voltage_absolute + options.voltage_relative * std::abs(accepted.voltage[row]);
        audit.scaled_correction =
            std::max(audit.scaled_correction, std::abs(correction[row]) / bound);
    }
    return audit;
}

} // namespace amber_signal::dsp::nv_detail
