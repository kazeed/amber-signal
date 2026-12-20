#ifndef AMBER_SIGNAL_NV_SCHUR_HPP
#define AMBER_SIGNAL_NV_SCHUR_HPP

// Selectable research reduction; never the default. See doc/18-schur-feasibility.md.
#include "nv_circuit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

namespace amber_signal::dsp::nv_detail::schur_research {

template <std::size_t N> using Vec = std::array<double, N>;
template <std::size_t N> using Mat = std::array<Vec<N>, N>;

// Row/column equilibrated LU; pivot search spans all remaining rows of this block.
// This does not claim equivalence to unrestricted 18-row pivot selection.
template <std::size_t N> struct Lu {
    Mat<N> factor{};
    Vec<N> rows{}, columns{};
    std::array<std::size_t, N> pivots{};
    double minimum{1}, growth{1};

    bool prepare(Mat<N> matrix) noexcept {
        rows = {};
        columns = {};
        minimum = growth = 1;
        for (std::size_t r = 0; r < N; ++r) {
            for (double x : matrix[r]) {
                if (!std::isfinite(x)) {
                    return false;
                }
                rows[r] = std::max(rows[r], std::abs(x));
            }
            if (!(rows[r] > 0)) {
                return false;
            }
            for (std::size_t c = 0; c < N; ++c) {
                matrix[r][c] /= rows[r];
                columns[c] = std::max(columns[c], std::abs(matrix[r][c]));
            }
        }
        for (double x : columns) {
            if (!(x > 0)) {
                return false;
            }
        }
        for (auto& row : matrix) {
            for (std::size_t c = 0; c < N; ++c) {
                row[c] /= columns[c];
            }
        }
        Vec<N> column_growth{};
        for (std::size_t k = 0; k < N; ++k) {
            std::size_t p = k;
            for (std::size_t r = k + 1; r < N; ++r) {
                if (std::abs(matrix[r][k]) > std::abs(matrix[p][k])) {
                    p = r;
                }
            }
            pivots[k] = p;
            const double diagonal = matrix[p][k];
            minimum = std::min(minimum, std::abs(diagonal));
            if (!(std::abs(diagonal) > 18 * std::numeric_limits<double>::epsilon()) ||
                !std::isfinite(diagonal)) {
                return false;
            }
            std::swap(matrix[k], matrix[p]);
            for (std::size_t r = k + 1; r < N; ++r) {
                matrix[r][k] /= diagonal;
                for (std::size_t c = k + 1; c < N; ++c) {
                    matrix[r][c] -= matrix[r][k] * matrix[k][c];
                    column_growth[c] = std::max(column_growth[c], std::abs(matrix[r][c]));
                }
            }
        }
        for (double value : column_growth) {
            growth = std::max(growth, value);
        }
        factor = matrix;
        return true;
    }

    // Componentwise positive bound for |A^-1 b| given |b| <= weights.
    // Same permutations/scales as solve; no cancellation is assumed.
    Vec<N> bound(Vec<N> weights) const noexcept {
        for (std::size_t r = 0; r < N; ++r) {
            weights[r] /= rows[r];
        }
        for (std::size_t k = 0; k < N; ++k) {
            std::swap(weights[k], weights[pivots[k]]);
        }
        for (std::size_t r = 0; r < N; ++r) {
            for (std::size_t c = 0; c < r; ++c) {
                weights[r] += std::abs(factor[r][c]) * weights[c];
            }
        }
        Vec<N> result{};
        for (std::size_t r = N; r-- > 0;) {
            for (std::size_t c = r + 1; c < N; ++c) {
                weights[r] += std::abs(factor[r][c]) * result[c];
            }
            result[r] = weights[r] / std::abs(factor[r][r]);
        }
        for (std::size_t r = 0; r < N; ++r) {
            result[r] /= columns[r];
        }
        return result;
    }

    bool solve(Vec<N> rhs, Vec<N>& result) const noexcept {
        for (std::size_t r = 0; r < N; ++r) {
            rhs[r] /= rows[r];
        }
        // Stored L includes later row permutations; apply all swaps first.
        for (std::size_t k = 0; k < N; ++k) {
            std::swap(rhs[k], rhs[pivots[k]]);
        }
        for (std::size_t r = 0; r < N; ++r) {
            for (std::size_t c = 0; c < r; ++c) {
                rhs[r] -= factor[r][c] * rhs[c];
            }
        }
        Vec<N> y{};
        for (std::size_t r = N; r-- > 0;) {
            for (std::size_t c = r + 1; c < N; ++c) {
                rhs[r] -= factor[r][c] * y[c];
            }
            y[r] = rhs[r] / factor[r][r];
        }
        for (std::size_t r = 0; r < N; ++r) {
            result[r] = y[r] / columns[r];
            if (!std::isfinite(result[r])) {
                return false;
            }
        }
        return true;
    }
};

// Full original-system backward error using exactly the baseline equilibration.
inline double backward_error(Matrix matrix, Vector rhs, const Vector& correction,
                             Vector* row_scales = nullptr,
                             Vector* column_scales = nullptr) noexcept {
    Vector columns{}, y{};
    for (std::size_t r = 0; r < 18; ++r) {
        double scale{};
        for (double x : matrix[r]) {
            if (!std::isfinite(x)) {
                return std::numeric_limits<double>::infinity();
            }
            scale = std::max(scale, std::abs(x));
        }
        if (!(scale > 0) || !std::isfinite(scale)) {
            return std::numeric_limits<double>::infinity();
        }
        if (row_scales != nullptr) {
            (*row_scales)[r] = scale;
        }
        rhs[r] /= scale;
        if (!std::isfinite(rhs[r])) {
            return std::numeric_limits<double>::infinity();
        }
        for (std::size_t c = 0; c < 18; ++c) {
            matrix[r][c] /= scale;
            columns[c] = std::max(columns[c], std::abs(matrix[r][c]));
        }
    }
    if (column_scales != nullptr) {
        *column_scales = columns;
    }
    double residual{}, norm_a{}, norm_b{}, norm_y{};
    for (std::size_t c = 0; c < 18; ++c) {
        if (!(columns[c] > 0)) {
            return std::numeric_limits<double>::infinity();
        }
        y[c] = correction[c] * columns[c];
        if (!std::isfinite(y[c])) {
            return std::numeric_limits<double>::infinity();
        }
        norm_y = std::max(norm_y, std::abs(y[c]));
    }
    for (std::size_t r = 0; r < 18; ++r) {
        double product{}, sum{};
        for (std::size_t c = 0; c < 18; ++c) {
            matrix[r][c] /= columns[c];
            product += matrix[r][c] * y[c];
            sum += std::abs(matrix[r][c]);
        }
        if (!std::isfinite(product)) {
            return std::numeric_limits<double>::infinity();
        }
        residual = std::max(residual, std::abs(product - rhs[r]));
        norm_a = std::max(norm_a, sum);
        norm_b = std::max(norm_b, std::abs(rhs[r]));
    }
    const double denominator = norm_a * norm_y + norm_b;
    if (!std::isfinite(denominator)) {
        return std::numeric_limits<double>::infinity();
    }
    return denominator > 0 ? residual / denominator : residual;
}

template <std::size_t E> struct Reduction {
    static constexpr std::size_t R = 18 - E;
    std::array<std::size_t, E> passive;
    std::array<std::size_t, R> active{};
    Lu<E> a;
    std::array<Vec<R>, E> transfer{}; // A^-1 B, formed by solves, never an explicit inverse.
    Mat<R> subtraction{};
    bool ready{};

    explicit Reduction(std::array<std::size_t, E> indices) noexcept : passive(indices) {
        std::size_t next{};
        for (std::size_t i = 0; i < 18; ++i) {
            if (std::find(passive.begin(), passive.end(), i) == passive.end()) {
                active[next++] = i;
            }
        }
    }

    bool prepare(const Matrix& matrix) noexcept {
        ready = false;
        Mat<E> block{};
        for (std::size_t r = 0; r < E; ++r) {
            for (std::size_t c = 0; c < E; ++c) {
                block[r][c] = matrix[passive[r]][passive[c]];
            }
        }
        if (!a.prepare(block)) {
            return false;
        }
        for (std::size_t c = 0; c < R; ++c) {
            Vec<E> rhs{}, result{};
            for (std::size_t r = 0; r < E; ++r) {
                rhs[r] = matrix[passive[r]][active[c]];
            }
            if (!a.solve(rhs, result)) {
                return false;
            }
            for (std::size_t r = 0; r < E; ++r) {
                transfer[r][c] = result[r];
            }
        }
        subtraction = {};
        for (std::size_t r = 0; r < R; ++r) {
            for (std::size_t c = 0; c < R; ++c) {
                for (std::size_t k = 0; k < E; ++k) {
                    subtraction[r][c] += matrix[active[r]][passive[k]] * transfer[k][c];
                }
            }
        }
        ready = true;
        return true;
    }

    double condition_bound(const Matrix& matrix, const Vector& rows, const Vector& columns,
                           const Lu<R>& reduced) const noexcept {
        Vec<E> bp{};
        for (std::size_t r = 0; r < E; ++r) {
            bp[r] = rows[passive[r]];
        }
        const auto z = a.bound(bp);
        for (double value : z) {
            if (!std::isfinite(value)) {
                return std::numeric_limits<double>::infinity();
            }
        }
        Vec<R> rhs{};
        for (std::size_t r = 0; r < R; ++r) {
            rhs[r] = rows[active[r]];
            for (std::size_t k = 0; k < E; ++k) {
                rhs[r] += std::abs(matrix[active[r]][passive[k]]) * z[k];
            }
        }
        const auto w = reduced.bound(rhs);
        for (double value : w) {
            if (!std::isfinite(value)) {
                return std::numeric_limits<double>::infinity();
            }
        }
        double inverse_norm{};
        for (std::size_t r = 0; r < R; ++r) {
            inverse_norm = std::max(inverse_norm, columns[active[r]] * w[r]);
        }
        for (std::size_t r = 0; r < E; ++r) {
            double value = z[r];
            for (std::size_t c = 0; c < R; ++c) {
                value += std::abs(transfer[r][c]) * w[c];
            }
            if (!std::isfinite(value)) {
                return std::numeric_limits<double>::infinity();
            }
            inverse_norm = std::max(inverse_norm, columns[passive[r]] * value);
        }
        // ||equilibrated J||inf <= 18. Inflate for bounded positive-sum rounding.
        return 18 * inverse_norm * (1 + 512 * std::numeric_limits<double>::epsilon());
    }

    bool solve(const Matrix& matrix, const Vector& rhs, Vector& result, double& minimum,
               double& growth, double& cancellation, bool diagnose = true,
               Lu<R>* factors = nullptr) const noexcept {
        if (!ready) {
            return false;
        }
        Vec<E> bp{}, z{};
        for (std::size_t r = 0; r < E; ++r) {
            bp[r] = rhs[passive[r]];
        }
        if (!a.solve(bp, z)) {
            return false;
        }
        Mat<R> schur{};
        Vec<R> reduced_rhs{}, y{};
        for (std::size_t r = 0; r < R; ++r) {
            reduced_rhs[r] = rhs[active[r]];
            for (std::size_t k = 0; k < E; ++k) {
                reduced_rhs[r] -= matrix[active[r]][passive[k]] * z[k];
            }
            for (std::size_t c = 0; c < R; ++c) {
                const double d = matrix[active[r]][active[c]], h = subtraction[r][c];
                schur[r][c] = d - h;
                if (diagnose && schur[r][c] != 0) {
                    cancellation =
                        std::max(cancellation, (std::abs(d) + std::abs(h)) / std::abs(schur[r][c]));
                }
            }
        }
        Lu<R> local_reduced;
        auto& reduced = factors == nullptr ? local_reduced : *factors;
        if (!reduced.prepare(schur) || !reduced.solve(reduced_rhs, y)) {
            return false;
        }
        minimum = std::min(a.minimum, reduced.minimum);
        growth = std::max(a.growth, reduced.growth);
        for (std::size_t c = 0; c < R; ++c) {
            result[active[c]] = y[c];
        }
        for (std::size_t r = 0; r < E; ++r) {
            for (std::size_t c = 0; c < R; ++c) {
                z[r] -= transfer[r][c] * y[c];
            }
            result[passive[r]] = z[r];
        }
        return std::all_of(result.begin(), result.end(), [](double x) { return std::isfinite(x); });
    }
};

using Passive9 = Reduction<9>;
constexpr std::array<std::size_t, 9> passive9{u, p, s, t, b4, c4_b5, c5_b6, bias_node, nfilt};

inline bool solve_checked(Passive9& cache, const Matrix& matrix, const Vector& rhs, Vector& result,
                          NvStepReport& report) noexcept {
    if (!cache.ready && !cache.prepare(matrix)) {
        return false;
    }
    double minimum{1}, growth{1}, cancellation{};
    Lu<9> reduced;
    if (!cache.solve(matrix, rhs, result, minimum, growth, cancellation, false, &reduced)) {
        return false;
    }
    report.min_scaled_pivot = std::min(report.min_scaled_pivot, minimum);
    report.pivot_growth = std::max(report.pivot_growth, growth);
    Vector rows{}, columns{};
    const double error = backward_error(matrix, rhs, result, &rows, &columns);
    report.linear_backward_error = std::max(report.linear_backward_error, error);
    const double condition = cache.condition_bound(matrix, rows, columns, reduced);
    return std::isfinite(error) && error <= 18 * std::numeric_limits<double>::epsilon() &&
           std::isfinite(condition) &&
           condition < 1 / (18 * std::numeric_limits<double>::epsilon());
}

} // namespace amber_signal::dsp::nv_detail::schur_research

namespace amber_signal::dsp::nv_detail {
// Owned by one process call; shared by its channels, never global or synchronized.
struct SchurWorkspace {
    std::array<std::optional<schur_research::Passive9>, 6> caches{};
    double alpha_be{};
    Charges multipliers{};

    schur_research::Passive9& get(double rate, const ChargeSensitivity& sensitivity, NvGain gain,
                                  bool trapezoidal) noexcept {
        if (rate != alpha_be || multipliers != sensitivity.multiplier) {
            for (auto& cache : caches) {
                cache.reset();
            }
            alpha_be = rate;
            multipliers = sensitivity.multiplier;
        }
        auto& cache =
            caches[static_cast<std::size_t>(gain) * 2 + static_cast<std::size_t>(trapezoidal)];
        if (!cache) {
            cache.emplace(schur_research::passive9);
        }
        return *cache;
    }
};
} // namespace amber_signal::dsp::nv_detail
#endif
